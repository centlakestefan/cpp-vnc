#include <iostream>
#include <string>
#include <iomanip>
#include <thread>
#include <chrono>
#include <vector>
#include <algorithm>
#include "rfb_client.hpp"
#include "rfb_types.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// Forward declaration to avoid Rectangle name conflict between
// rfb_framebuffer.hpp and rfb_server_messages.hpp
namespace rfb {
    class EncodingManager {
    public:
        static EncodingManager& instance();
        bool is_supported(EncodingType type) const;
        const char* get_encoding_name(EncodingType type) const;
        std::vector<EncodingType> get_supported_encodings() const;
        std::vector<EncodingType> get_supported_pseudo_encodings() const;
    };
}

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

// Helper to convert encoding name to lowercase
std::string to_lower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

// Parse encoding names and build encoding list using EncodingManager
std::vector<rfb::S32> parse_encodings(const std::string& encodings_str) {
    rfb::EncodingManager& manager = rfb::EncodingManager::instance();
    std::vector<rfb::S32> encodings;

    // Handle special keywords
    if (encodings_str.empty() || encodings_str == "default") {
        // Default: safe encodings only (in priority order)
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CopyRect));    // Efficient for repeated content
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::Raw));         // Fallback, always works
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::CursorPseudo));
        encodings.push_back(static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo));
        return encodings;
    }

    if (encodings_str == "all") {
        // All supported encodings in priority order (most efficient first)
        // Only add encodings that are actually supported by EncodingManager
        rfb::EncodingType priority_order[] = {
            rfb::EncodingType::ZRLE,        // Most efficient, best compression
            rfb::EncodingType::TRLE,        // Good compression
            rfb::EncodingType::Hextile,     // Tile-based, decent performance
            rfb::EncodingType::RRE,         // Simple compression
            rfb::EncodingType::CopyRect,    // For repeated content
            rfb::EncodingType::Raw,         // Fallback, always supported
            rfb::EncodingType::CursorPseudo,
            rfb::EncodingType::DesktopSizePseudo
        };

        for (auto type : priority_order) {
            if (manager.is_supported(type)) {
                encodings.push_back(static_cast<rfb::S32>(type));
            }
        }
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

        if (!token.empty()) {
            // Try to match against supported encodings
            bool found = false;
            std::string token_lower = to_lower(token);

            // Check regular encodings
            auto supported = manager.get_supported_encodings();
            for (auto type : supported) {
                std::string name_lower = to_lower(manager.get_encoding_name(type));
                if (name_lower == token_lower) {
                    encodings.push_back(static_cast<rfb::S32>(type));
                    found = true;
                    break;
                }
            }

            // Check pseudo-encodings
            if (!found) {
                auto pseudo = manager.get_supported_pseudo_encodings();
                for (auto type : pseudo) {
                    std::string name_lower = to_lower(manager.get_encoding_name(type));
                    if (name_lower == token_lower) {
                        encodings.push_back(static_cast<rfb::S32>(type));
                        found = true;
                        break;
                    }
                }
            }

            if (!found) {
                std::cerr << "WARNING: Unknown or unsupported encoding '" << token << "', ignoring\n";
            }
        }

        if (pos == std::string::npos) break;
        current = current.substr(pos + 1);
    }

    return encodings;
}

// Get human-readable encoding names using EncodingManager
std::string get_encoding_names(const std::vector<rfb::S32>& encodings) {
    rfb::EncodingManager& manager = rfb::EncodingManager::instance();
    std::string result;

    for (size_t i = 0; i < encodings.size(); ++i) {
        if (i > 0) result += ", ";

        rfb::EncodingType type = static_cast<rfb::EncodingType>(encodings[i]);
        if (manager.is_supported(type)) {
            result += manager.get_encoding_name(type);
        } else {
            result += "Unknown(" + std::to_string(encodings[i]) + ")";
        }
    }
    return result;
}

// Virtual framebuffer for accumulating VNC updates
//
// This class demonstrates the proper architecture for a VNC client:
// 1. Maintains a complete pixel buffer (width x height) of the remote screen
// 2. Applies each rectangle update to the buffer (handles all encodings)
// 3. Handles CopyRect by copying from source to destination within the buffer
// 4. Can save the complete screen state as PNG at any time
//
// In a real application, you would:
// - Call apply_rectangle() for each received rectangle update
// - Use the pixels_ buffer to blit/render to your display surface
// - Handle CopyRect efficiently (already implemented)
// - Support incremental updates (partial screen changes)
//
class VirtualFramebuffer {
private:
    rfb::U16 width_;
    rfb::U16 height_;
    std::vector<rfb::U32> pixels_;  // Format: 0xAARRGGBB

public:
    VirtualFramebuffer(rfb::U16 width, rfb::U16 height)
        : width_(width), height_(height), pixels_(width * height, 0xFF000000) {
        // Initialize to black (0xFF000000 = opaque black)
    }

    // Apply a rectangle update to the framebuffer
    void apply_rectangle(const rfb::Rectangle& rect) {
        if (rect.encoding_type == static_cast<rfb::S32>(rfb::EncodingType::CopyRect)) {
            // CopyRect: copy from source coordinates to destination
            if (rect.pixel_data.size() >= 4) {
                rfb::U16 src_x = (rect.pixel_data[0] << 8) | rect.pixel_data[1];
                rfb::U16 src_y = (rect.pixel_data[2] << 8) | rect.pixel_data[3];

                // Copy pixels from (src_x, src_y) to (rect.x_position, rect.y_position)
                for (rfb::U16 y = 0; y < rect.height; ++y) {
                    for (rfb::U16 x = 0; x < rect.width; ++x) {
                        rfb::U16 src_px = src_x + x;
                        rfb::U16 src_py = src_y + y;
                        rfb::U16 dst_px = rect.x_position + x;
                        rfb::U16 dst_py = rect.y_position + y;

                        // Bounds check
                        if (src_px < width_ && src_py < height_ &&
                            dst_px < width_ && dst_py < height_) {
                            size_t src_offset = src_py * width_ + src_px;
                            size_t dst_offset = dst_py * width_ + dst_px;
                            pixels_[dst_offset] = pixels_[src_offset];
                        }
                    }
                }
            }
        } else if (!rect.decoded_pixels.empty()) {
            // Normal encoding: write decoded pixels to framebuffer
            for (rfb::U16 y = 0; y < rect.height; ++y) {
                for (rfb::U16 x = 0; x < rect.width; ++x) {
                    rfb::U16 fb_x = rect.x_position + x;
                    rfb::U16 fb_y = rect.y_position + y;

                    // Bounds check
                    if (fb_x < width_ && fb_y < height_) {
                        size_t src_offset = y * rect.width + x;
                        size_t dst_offset = fb_y * width_ + fb_x;
                        pixels_[dst_offset] = rect.decoded_pixels[src_offset];
                    }
                }
            }
        }
    }

    // Save framebuffer to PNG file
    void save_as_png(const std::string& filename) const {
        std::vector<rfb::U8> rgb_data(width_ * height_ * 3);

        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                size_t src_offset = y * width_ + x;
                size_t dst_offset = (y * width_ + x) * 3;

                // Extract RGB from U32 pixel (format: 0xAARRGGBB)
                rfb::U32 pixel = pixels_[src_offset];
                rfb::U8 red = (pixel >> 16) & 0xFF;
                rfb::U8 green = (pixel >> 8) & 0xFF;
                rfb::U8 blue = pixel & 0xFF;

                rgb_data[dst_offset + 0] = red;
                rgb_data[dst_offset + 1] = green;
                rgb_data[dst_offset + 2] = blue;
            }
        }

        if (stbi_write_png(filename.c_str(), width_, height_, 3, rgb_data.data(), width_ * 3)) {
            std::cout << "Saved framebuffer to " << filename << " (" << width_ << "x" << height_ << ")\n";
        } else {
            std::cerr << "Failed to save PNG file: " << filename << "\n";
        }
    }

    rfb::U16 width() const { return width_; }
    rfb::U16 height() const { return height_; }
};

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
        std::cout << "  zrle     - ZRLE encoding (most efficient, compressed)\n";
        std::cout << "  trle     - TRLE encoding (good compression)\n";
        std::cout << "  hextile  - Hextile encoding (tile-based)\n";
        std::cout << "  rre      - RRE encoding (simple compression)\n";
        std::cout << "  copyrect - CopyRect encoding (for repeated content)\n";
        std::cout << "  raw      - Raw encoding (uncompressed, always supported)\n";
        std::cout << "  cursor   - Cursor pseudo-encoding\n";
        std::cout << "  desktop  - DesktopSize pseudo-encoding\n";
        std::cout << "  all      - All encodings\n";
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

    // Virtual framebuffer will be created after connection
    std::unique_ptr<VirtualFramebuffer> framebuffer;

    // Setup callbacks
    rfb::ClientCallbacks callbacks;

    callbacks.on_connected = [&framebuffer](const rfb::ServerInit& server_info) {
        std::cout << "\n=== Connected to server ===\n";
        std::cout << "Server name: " << server_info.name << "\n";
        std::cout << "Framebuffer size: " << server_info.framebuffer_width
                  << "x" << server_info.framebuffer_height << "\n";
        std::cout << "Pixel format:\n";
        print_pixel_format(server_info.pixel_format);

        // Create virtual framebuffer to accumulate updates
        framebuffer = std::make_unique<VirtualFramebuffer>(
            server_info.framebuffer_width,
            server_info.framebuffer_height
        );
        std::cout << "\nInitialized virtual framebuffer ("
                  << server_info.framebuffer_width << "x"
                  << server_info.framebuffer_height << " pixels)\n";
    };

    bool got_pixels = false;
    int screenshot_count = 0;

    callbacks.on_framebuffer_update = [&](const rfb::FramebufferUpdateMsg& update) {
        std::cout << "\n--- Framebuffer Update ---\n";
        std::cout << "Rectangles: " << update.rectangles.size() << "\n";

        for (size_t i = 0; i < update.rectangles.size(); ++i) {
            const auto& rect = update.rectangles[i];
            std::cout << "  Rectangle " << i << ": "
                      << "pos=(" << rect.x_position << "," << rect.y_position << ") "
                      << "size=" << rect.width << "x" << rect.height << " "
                      << "encoding=" << rect.encoding_type;

            if (rect.encoding_type == static_cast<rfb::S32>(rfb::EncodingType::CopyRect)) {
                std::cout << " (CopyRect)";
            } else if (!rect.decoded_pixels.empty()) {
                std::cout << " decoded=" << rect.decoded_pixels.size() << " pixels";
            }
            std::cout << "\n";

            // Apply rectangle to virtual framebuffer
            if (framebuffer) {
                framebuffer->apply_rectangle(rect);

                // Track if we've received actual pixel data
                if (!rect.decoded_pixels.empty() ||
                    rect.encoding_type == static_cast<rfb::S32>(rfb::EncodingType::CopyRect)) {
                    got_pixels = true;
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
        // All encodings (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE) are fully implemented!
        std::vector<rfb::S32> encodings = parse_encodings(encodings_arg);

        if (encodings.empty()) {
            std::cerr << "ERROR: No valid encodings specified\n";
            return 1;
        }

        client.set_encodings(encodings);
        std::cout << "\nSet encodings: " << get_encoding_names(encodings) << "\n";
        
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

            // Save first screenshot now that we have the complete initial framebuffer
            if (framebuffer) {
                std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
                framebuffer->save_as_png(filename);
            }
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

        // Now save the final screenshot from the complete framebuffer
        if (framebuffer) {
            std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
            framebuffer->save_as_png(filename);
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
