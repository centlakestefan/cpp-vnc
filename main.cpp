#include <iostream>
#include <string>
#include <iomanip>
#include <thread>
#include <chrono>
#include <vector>
#include "rfb_client.hpp"
#include "rfb_types.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// Simple VNC client example demonstrating the library usage

void print_pixel_format(const rfb::PixelFormat& pf) {
    std::cout << "  Bits per pixel: " << static_cast<int>(pf.bits_per_pixel) << "\n";
    std::cout << "  Depth: " << static_cast<int>(pf.depth) << "\n";
    std::cout << "  Big endian: " << (pf.big_endian_flag ? "yes" : "no") << "\n";
    std::cout << "  True color: " << (pf.true_color_flag ? "yes" : "no") << "\n";
    std::cout << "  Red max: " << pf.red_max << ", shift: " << static_cast<int>(pf.red_shift) << "\n";
    std::cout << "  Green max: " << pf.green_max << ", shift: " << static_cast<int>(pf.green_shift) << "\n";
    std::cout << "  Blue max: " << pf.blue_max << ", shift: " << static_cast<int>(pf.blue_shift) << "\n";
}

// Parse encoding names and build encoding list
std::vector<rfb::S32> parse_encodings(const std::string& encodings_str) {
    std::vector<rfb::S32> encodings;

    // Handle special keywords
    if (encodings_str.empty() || encodings_str == "default") {
        // Default: safe encodings only
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CopyRect));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Raw));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CursorPseudo));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo));
        return encodings;
    }

    if (encodings_str == "all") {
        // All encodings (for testing)
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::ZRLE));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::TRLE));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Hextile));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::RRE));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CopyRect));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Raw));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CursorPseudo));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo));
        return encodings;
    }

    // Parse comma-separated list
    std::string current = encodings_str;
    size_t pos = 0;
    while ((pos = current.find(',')) != std::string::npos || !current.empty()) {
        std::string token = (pos != std::string::npos) ? current.substr(0, pos) : current;

        // Trim whitespace
        size_t start = token.find_first_not_of(" \t");
        size_t end = token.find_last_not_of(" \t");
        if (start != std::string::npos) {
            token = token.substr(start, end - start + 1);
        }

        // Map encoding name to type
        if (token == "zrle") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::ZRLE));
        } else if (token == "trle") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::TRLE));
        } else if (token == "hextile") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Hextile));
        } else if (token == "rre") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::RRE));
        } else if (token == "copyrect") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CopyRect));
        } else if (token == "raw") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Raw));
        } else if (token == "cursor") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CursorPseudo));
        } else if (token == "desktop") {
            encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo));
        } else if (!token.empty()) {
            std::cerr << "WARNING: Unknown encoding '" << token << "', ignoring\n";
        }

        if (pos == std::string::npos) break;
        current = current.substr(pos + 1);
    }

    return encodings;
}

// Get human-readable encoding names
std::string get_encoding_names(const std::vector<rfb::S32>& encodings) {
    std::string result;
    for (size_t i = 0; i < encodings.size(); ++i) {
        if (i > 0) result += ", ";

        switch (static_cast<rfb::EncodingType>(encodings[i])) {
            case rfb::EncodingType::Raw: result += "Raw"; break;
            case rfb::EncodingType::CopyRect: result += "CopyRect"; break;
            case rfb::EncodingType::RRE: result += "RRE"; break;
            case rfb::EncodingType::Hextile: result += "Hextile"; break;
            case rfb::EncodingType::TRLE: result += "TRLE"; break;
            case rfb::EncodingType::ZRLE: result += "ZRLE"; break;
            case rfb::EncodingType::CursorPseudo: result += "Cursor"; break;
            case rfb::EncodingType::DesktopSizePseudo: result += "DesktopSize"; break;
            default: result += "Unknown(" + std::to_string(encodings[i]) + ")"; break;
        }
    }
    return result;
}

// Save framebuffer to PNG file
void save_framebuffer_as_png(const std::string& filename,
                              rfb::U16 width, rfb::U16 height,
                              const std::vector<rfb::U8>& pixel_data,
                              const rfb::PixelFormat& pf) {
    // Convert pixel data to RGB format for PNG
    // Assuming 32-bit BGRA format (typical for VNC)
    std::vector<rfb::U8> rgb_data(width * height * 3);

    size_t bytes_per_pixel = pf.bits_per_pixel / 8;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            size_t src_offset = (y * width + x) * bytes_per_pixel;
            size_t dst_offset = (y * width + x) * 3;

            // Extract RGB values based on pixel format shifts
            // The data is in network format with shifts telling us where each color is
            rfb::U32 pixel_value;
            if (bytes_per_pixel == 4) {
                pixel_value = *reinterpret_cast<const rfb::U32*>(&pixel_data[src_offset]);
            } else if (bytes_per_pixel == 2) {
                pixel_value = *reinterpret_cast<const rfb::U16*>(&pixel_data[src_offset]);
            } else {
                pixel_value = pixel_data[src_offset];
            }

            // Extract color components using shifts
            rfb::U8 red = (pixel_value >> pf.red_shift) & pf.red_max;
            rfb::U8 green = (pixel_value >> pf.green_shift) & pf.green_max;
            rfb::U8 blue = (pixel_value >> pf.blue_shift) & pf.blue_max;

            // Scale to 8-bit if necessary
            if (pf.red_max != 255) red = (red * 255) / pf.red_max;
            if (pf.green_max != 255) green = (green * 255) / pf.green_max;
            if (pf.blue_max != 255) blue = (blue * 255) / pf.blue_max;

            rgb_data[dst_offset + 0] = red;
            rgb_data[dst_offset + 1] = green;
            rgb_data[dst_offset + 2] = blue;
        }
    }

    // Write PNG file
    if (stbi_write_png(filename.c_str(), width, height, 3, rgb_data.data(), width * 3)) {
        std::cout << "Saved framebuffer to " << filename << " (" << width << "x" << height << ")\n";
    } else {
        std::cerr << "Failed to save PNG file: " << filename << "\n";
    }
}

int main(int argc, char* argv[]) {
    // Parse command line arguments
    std::string host = "localhost";
    rfb::U16 display = 0;
    std::string password = "";
    std::string encodings_arg = "";

    // Show usage if requested
    if (argc > 1 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
        std::cout << "VNC Client Example\n";
        std::cout << "==================\n\n";
        std::cout << "Usage: " << argv[0] << " [host] [display] [password] [--encodings=LIST]\n\n";
        std::cout << "Arguments:\n";
        std::cout << "  host        - VNC server hostname or IP (default: localhost)\n";
        std::cout << "  display     - VNC display number (default: 0, connects to port 5900)\n";
        std::cout << "  password    - VNC password (default: empty, for no authentication)\n";
        std::cout << "  --encodings - Comma-separated list of encodings to advertise\n\n";
        std::cout << "Available encodings:\n";
        std::cout << "  zrle     - ZRLE encoding (most efficient, TODO: not yet implemented)\n";
        std::cout << "  trle     - TRLE encoding (TODO: not yet implemented)\n";
        std::cout << "  hextile  - Hextile encoding (TODO: not yet implemented)\n";
        std::cout << "  rre      - RRE encoding (TODO: not yet implemented)\n";
        std::cout << "  copyrect - CopyRect encoding (implemented)\n";
        std::cout << "  raw      - Raw encoding (implemented)\n";
        std::cout << "  cursor   - Cursor pseudo-encoding (implemented)\n";
        std::cout << "  desktop  - DesktopSize pseudo-encoding (implemented)\n";
        std::cout << "  all      - All encodings (for testing)\n";
        std::cout << "  default  - Safe encodings only (copyrect,raw,cursor,desktop)\n\n";
        std::cout << "Examples:\n";
        std::cout << "  " << argv[0] << " 192.168.1.100 1 mypassword\n";
        std::cout << "  Connects to 192.168.1.100:5901 with default encodings\n\n";
        std::cout << "  " << argv[0] << " localhost 0 \"\" --encodings=raw,cursor\n";
        std::cout << "  Connects with only Raw and Cursor encodings\n\n";
        std::cout << "  " << argv[0] << " localhost 0 \"\" --encodings=all\n";
        std::cout << "  Connects with all encodings (for integration testing)\n\n";
        return 0;
    }

    // Parse positional and optional arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--encodings=", 0) == 0) {
            encodings_arg = arg.substr(12);  // Skip "--encodings="
        } else if (i == 1) {
            host = arg;
        } else if (i == 2) {
            display = static_cast<rfb::U16>(std::stoi(arg));
        } else if (i == 3) {
            password = arg;
        }
    }
    
    std::cout << "VNC Client Example\n";
    std::cout << "==================\n";
    std::cout << "Connecting to " << host << ":" << (5900 + display) << "\n";
    
    // Create client
    rfb::Client client;
    
    // Setup callbacks
    rfb::ClientCallbacks callbacks;
    
    callbacks.on_connected = [](const rfb::ServerInit& server_info) {
        std::cout << "\n=== Connected to server ===\n";
        std::cout << "Server name: " << server_info.name << "\n";
        std::cout << "Framebuffer size: " << server_info.framebuffer_width 
                  << "x" << server_info.framebuffer_height << "\n";
        std::cout << "Pixel format:\n";
        print_pixel_format(server_info.pixel_format);
    };
    
    bool got_pixels = false;
    int screenshot_count = 0;
    bool save_next_screenshot = false;
    std::vector<rfb::U8> latest_framebuffer;
    rfb::U16 latest_fb_width = 0;
    rfb::U16 latest_fb_height = 0;

    callbacks.on_framebuffer_update = [&](const rfb::FramebufferUpdateMsg& update) {
        std::cout << "\n--- Framebuffer Update ---\n";
        std::cout << "Rectangles: " << update.rectangles.size() << "\n";
        for (size_t i = 0; i < update.rectangles.size(); ++i) {
            const auto& rect = update.rectangles[i];
            std::cout << "  Rectangle " << i << ": "
                      << "pos=(" << rect.x_position << "," << rect.y_position << ") "
                      << "size=" << rect.width << "x" << rect.height << " "
                      << "encoding=" << rect.encoding_type << " "
                      << "data=" << rect.pixel_data.size() << " bytes\n";

            // Check if we got actual pixel data (not a pseudo-encoding)
            if (rect.pixel_data.size() > 0 && rect.encoding_type >= 0) {
                got_pixels = true;

                // Store full-screen Raw encoded rectangles for later saving
                if (rect.encoding_type == static_cast<rfb::S32>(rfb::EncodingType::Raw) &&
                    rect.width > 100 && rect.height > 100) {
                    latest_framebuffer = rect.pixel_data;
                    latest_fb_width = rect.width;
                    latest_fb_height = rect.height;

                    // Only save immediately on the first screenshot
                    if (screenshot_count == 0) {
                        std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
                        const auto& server_info = client.server_info();
                        save_framebuffer_as_png(filename, rect.width, rect.height,
                                              rect.pixel_data, server_info.pixel_format);
                    }
                }
            }
        }
    };
    
    callbacks.on_color_map_entries = [](const rfb::SetColorMapEntriesMsg& msg) {
        std::cout << "\n--- Color Map Update ---\n";
        std::cout << "First color: " << msg.first_color << "\n";
        std::cout << "Number of colors: " << msg.colors.size() << "\n";
    };
    
    callbacks.on_bell = []() {
        std::cout << "\n--- Bell ---\n";
        std::cout << "Server sent bell signal\n";
    };
    
    callbacks.on_server_cut_text = [](const std::string& text) {
        std::cout << "\n--- Server Cut Text ---\n";
        std::cout << "Text (" << text.length() << " bytes): " << text << "\n";
    };
    
    callbacks.on_disconnected = []() {
        std::cout << "\n=== Disconnected from server ===\n";
    };
    
    callbacks.on_error = [](const std::string& error) {
        std::cerr << "\nERROR: " << error << "\n";
    };
    
    client.set_callbacks(callbacks);
    
    // Connect to server
    try {
        client.connect(host, display, password);
        
        // Set preferred encodings
        // Parse from command line or use defaults
        // TODO: Compressed encodings (ZRLE, TRLE, Hextile, RRE) are not yet fully
        //       integrated in the client's parse_framebuffer_update(). See rfb_client.cpp
        //       for implementation TODOs. Use --encodings=all to test when implemented.
        std::vector<rfb::S32> encodings = parse_encodings(encodings_arg);

        if (encodings.empty()) {
            std::cerr << "ERROR: No valid encodings specified\n";
            return 1;
        }

        client.set_encodings(encodings);
        std::cout << "\nSet encodings: " << get_encoding_names(encodings) << "\n";

        // Warn about unimplemented encodings
        bool has_unimplemented = false;
        for (rfb::S32 enc : encodings) {
            if (enc == static_cast<rfb::S32>(rfb::EncodingType::ZRLE) ||
                enc == static_cast<rfb::S32>(rfb::EncodingType::TRLE) ||
                enc == static_cast<rfb::S32>(rfb::EncodingType::Hextile) ||
                enc == static_cast<rfb::S32>(rfb::EncodingType::RRE)) {
                has_unimplemented = true;
                break;
            }
        }
        if (has_unimplemented) {
            std::cout << "WARNING: Some advertised encodings are not yet implemented in the client!\n";
            std::cout << "         If the server uses them, protocol errors will occur.\n";
            std::cout << "         See rfb_client.cpp parse_framebuffer_update() for TODOs.\n";
        }
        
        // Request full framebuffer update
        const auto& server_info = client.server_info();
        client.request_framebuffer_update(0, 0, 
                                         server_info.framebuffer_width,
                                         server_info.framebuffer_height,
                                         false);
        
        std::cout << "Requested initial framebuffer update\n";
        std::cout << "\nProcessing messages (will process 10 messages then exit)...\n";
        
        // Process messages in a loop
        int message_count = 0;
        const int max_messages = 10;
        int idle_iterations = 0;
        const int max_idle_iterations = 30;  // Exit after ~3 seconds of no messages

        while (message_count < max_messages && client.is_connected() && idle_iterations < max_idle_iterations) {
            if (client.process_message()) {
                message_count++;
                idle_iterations = 0;  // Reset idle counter when we get a message

                // If we haven't gotten pixel data yet, request another non-incremental update
                if (!got_pixels) {
                    std::cout << "No pixel data yet, requesting another update...\n";
                    client.request_framebuffer_update(0, 0,
                                                     server_info.framebuffer_width,
                                                     server_info.framebuffer_height,
                                                     false);
                }
                // Once we have pixels, request incremental updates
                else if (message_count % 3 == 0) {
                    client.request_framebuffer_update(0, 0,
                                                     server_info.framebuffer_width,
                                                     server_info.framebuffer_height,
                                                     true);
                    std::cout << "Requested incremental update\n";
                }
            } else {
                // No message available, sleep a bit to avoid busy-waiting
                idle_iterations++;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        
        std::cout << "\nProcessed " << message_count << " messages\n";
        if (got_pixels) {
            std::cout << "Successfully received framebuffer pixel data!\n";
        } else {
            std::cout << "WARNING: No pixel data received from server\n";
        }
        
        // Send some example events
        std::cout << "\nSending Ctrl-Alt-Delete...\n";
        client.send_ctrl_alt_delete();

        // Wait for the screen to start updating
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        // Request incremental updates to capture all animation frames
        std::cout << "Requesting framebuffer updates after Ctrl-Alt-Delete...\n";
        client.request_framebuffer_update(0, 0,
                                         server_info.framebuffer_width,
                                         server_info.framebuffer_height,
                                         false);

        // Process messages for a longer period to capture the animation
        int updates_received = 0;
        int idle_count = 0;
        const int max_idle = 20;  // 2 seconds with no updates = animation done

        std::cout << "Waiting for animation to complete...\n";
        while (idle_count < max_idle && client.is_connected()) {
            if (client.process_message()) {
                updates_received++;
                idle_count = 0;  // Reset idle counter
                std::cout << "  Update " << updates_received << " received\n";

                // Request another incremental update
                client.request_framebuffer_update(0, 0,
                                                 server_info.framebuffer_width,
                                                 server_info.framebuffer_height,
                                                 true);
            } else {
                idle_count++;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        // Now save the final screenshot
        if (!latest_framebuffer.empty()) {
            std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
            save_framebuffer_as_png(filename, latest_fb_width, latest_fb_height,
                                  latest_framebuffer, server_info.pixel_format);
            std::cout << "Saved final screenshot after animation completed\n";
        }
        
        // Disconnect
        client.disconnect();
        
        std::cout << "\n=== Example completed successfully ===\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
        return 1;
    }
}
