#include <iostream>
#include <string>
#include <iomanip>
#include <thread>
#include <chrono>
#include <vector>
#include <algorithm>
#include "rfb_client.hpp"
#include "rfb_encoding_manager.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_types.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// Simple VNC client example demonstrating the library usage

void print_pixel_format(const rfb::PixelFormat& pf) {
    std::cout << "  Bits per pixel: " << static_cast<int>(pf.bitsPerPixel) << "\n";
    std::cout << "  Depth: " << static_cast<int>(pf.depth) << "\n";
    std::cout << "  Big endian: " << (pf.bigEndianFlag ? "yes" : "no") << "\n";
    std::cout << "  True color: " << (pf.trueColorFlag ? "yes" : "no") << "\n";
    std::cout << "  Red max: " << pf.redMax << ", shift: " << static_cast<int>(pf.redShift) << "\n";
    std::cout << "  Green max: " << pf.greenMax << ", shift: " << static_cast<int>(pf.greenShift) << "\n";
    std::cout << "  Blue max: " << pf.blueMax << ", shift: " << static_cast<int>(pf.blueShift) << "\n";
}

// Helper to convert encoding name to lowercase
std::string to_lower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

// Parse encoding names and build encoding list using EncodingManager
std::vector<rfb::S32> parseEncodings(const std::string& encodings_str) {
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
            if (manager.isSupported(type)) {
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
            auto supported = manager.getSupportedEncodings();
            for (auto type : supported) {
                std::string name_lower = to_lower(manager.getEncodingName(type));
                if (name_lower == token_lower) {
                    encodings.push_back(static_cast<rfb::S32>(type));
                    found = true;
                    break;
                }
            }

            // Check pseudo-encodings
            if (!found) {
                auto pseudo = manager.getSupportedPseudoEncodings();
                for (auto type : pseudo) {
                    std::string name_lower = to_lower(manager.getEncodingName(type));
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
        if (manager.isSupported(type)) {
            result += manager.getEncodingName(type);
        } else {
            result += "Unknown(" + std::to_string(encodings[i]) + ")";
        }
    }
    return result;
}

// Saves the client's composite framebuffer as a PNG.
//
// rfb::Client keeps the whole screen up to date itself — every decoded
// rectangle, CopyRect and DesktopSize is applied to Client::framebuffer()
// before onFramebufferUpdate fires — so an application only has to convert
// pixels from the negotiated format when it wants to render.
static void saveAsPng(const rfb::Framebuffer& fb, const std::string& filename) {
    const rfb::PixelFormat& fmt = fb.pixelFormat();
    const std::vector<rfb::U32>& pixels = fb.pixels();
    std::vector<rfb::U8> rgb(pixels.size() * 3);
    auto scale = [](rfb::U16 value, rfb::U16 max) -> rfb::U8 {
        return max == 0 ? 0 : static_cast<rfb::U8>((static_cast<unsigned>(value) * 255 + max / 2) / max);
    };
    for (size_t i = 0; i < pixels.size(); ++i) {
        rgb[i * 3 + 0] = scale(rfb::extractRed(pixels[i], fmt), fmt.redMax);
        rgb[i * 3 + 1] = scale(rfb::extractGreen(pixels[i], fmt), fmt.greenMax);
        rgb[i * 3 + 2] = scale(rfb::extractBlue(pixels[i], fmt), fmt.blueMax);
    }
    if (stbi_write_png(filename.c_str(), fb.width(), fb.height(), 3, rgb.data(), fb.width() * 3)) {
        std::cout << "Saved framebuffer to " << filename << " (" << fb.width() << "x"  << fb.height() << ")" << std::endl;
    } else {
        std::cerr << "Failed to save PNG file: " << filename << std::endl;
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

    // Setup callbacks
    rfb::ClientCallbacks callbacks;

    callbacks.onConnected = [](const rfb::ServerInit& server_info) {
        std::cout << "\n=== Connected to server ===\n";
        std::cout << "Server name: " << server_info.name << "\n";
        std::cout << "Framebuffer size: " << server_info.framebufferWidth
                  << "x" << server_info.framebufferHeight << "\n";
        std::cout << "Pixel format:\n";
        print_pixel_format(server_info.pixelFormat);

    };

    bool got_pixels = false;
    int screenshot_count = 0;

    callbacks.onFramebufferUpdate = [&](const rfb::FramebufferUpdateMsg& update) {
        std::cout << "\n--- Framebuffer Update ---\n";
        std::cout << "Rectangles: " << update.rectangles.size() << "\n";

        for (size_t i = 0; i < update.rectangles.size(); ++i) {
            const auto& rect = update.rectangles[i];
            std::cout << "  Rectangle " << i << ": "
                      << "pos=(" << rect.xPosition << "," << rect.yPosition << ") "
                      << "size=" << rect.width << "x" << rect.height << " "
                      << "encoding=" << rect.encodingType;

            if (rect.encodingType == static_cast<rfb::S32>(rfb::EncodingType::CopyRect)) {
                std::cout << " (CopyRect)";
            } else if (!rect.decodedPixels.empty()) {
                std::cout << " decoded=" << rect.decodedPixels.size() << " pixels";
            }
            std::cout << "\n";

            // The rectangle has already been applied to client.framebuffer().
            {
                // Track if we've received actual pixel data
                if (!rect.decodedPixels.empty() ||
                    rect.encodingType == static_cast<rfb::S32>(rfb::EncodingType::CopyRect)) {
                    got_pixels = true;
                }
            }
        }
    };
    
    callbacks.onColorMapEntries = [](const rfb::SetColorMapEntriesMsg& msg) {
        std::cout << "\n--- Color Map Update ---\n";
        std::cout << "First color: " << msg.firstColor << "\n";
        std::cout << "Number of colors: " << msg.colors.size() << "\n";
    };
    
    callbacks.onBell = []() {
        std::cout << "\n--- Bell ---\n";
        std::cout << "Server sent bell signal\n";
    };
    
    callbacks.onServerCutText = [](const std::string& text) {
        std::cout << "\n--- Server Cut Text ---\n";
        std::cout << "Text (" << text.length() << " bytes): " << text << "\n";
    };
    
    callbacks.onDisconnected = []() {
        std::cout << "\n=== Disconnected from server ===\n";
    };
    
    callbacks.onError = [](const std::string& error) {
        std::cerr << "\nERROR: " << error << "\n";
    };
    
    client.setCallbacks(callbacks);
    
    // Connect to server
    try {
        client.connect(host, display, password);
        
        // Set preferred encodings
        // Parse from command line or use defaults
        // All encodings (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE) are fully implemented!
        std::vector<rfb::S32> encodings = parseEncodings(encodings_arg);

        if (encodings.empty()) {
            std::cerr << "ERROR: No valid encodings specified\n";
            return 1;
        }

        client.setEncodings(encodings);
        std::cout << "\nSet encodings: " << get_encoding_names(encodings) << "\n";
        
        // Request full framebuffer update
        const auto& server_info = client.serverInfo();
        client.requestFramebufferUpdate(0, 0, 
                                         server_info.framebufferWidth,
                                         server_info.framebufferHeight,
                                         false);
        
        std::cout << "Requested initial framebuffer update\n";
        std::cout << "\nProcessing messages (will process 10 messages then exit)...\n";
        
        // Process messages in a loop
        int message_count = 0;
        const int max_messages = 10;
        int idle_iterations = 0;
        const int max_idle_iterations = 30;  // Exit after ~3 seconds of no messages

        while (message_count < max_messages && client.isConnected() && idle_iterations < max_idle_iterations) {
            if (client.processMessage()) {
                message_count++;
                idle_iterations = 0;  // Reset idle counter when we get a message

                // If we haven't gotten pixel data yet, request another non-incremental update
                if (!got_pixels) {
                    std::cout << "No pixel data yet, requesting another update...\n";
                    client.requestFramebufferUpdate(0, 0,
                                                     server_info.framebufferWidth,
                                                     server_info.framebufferHeight,
                                                     false);
                }
                // Once we have pixels, request incremental updates
                else if (message_count % 3 == 0) {
                    client.requestFramebufferUpdate(0, 0,
                                                     server_info.framebufferWidth,
                                                     server_info.framebufferHeight,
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
            {
                std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
                saveAsPng(client.framebuffer(), filename);
            }
        } else {
            std::cout << "WARNING: No pixel data received from server\n";
        }
        
        // Send some example events
        std::cout << "\nSending Ctrl-Alt-Delete...\n";
        client.sendCtrlAltDelete();

        // Wait for the screen to start updating
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        // Request incremental updates to capture all animation frames
        std::cout << "Requesting framebuffer updates after Ctrl-Alt-Delete...\n";
        client.requestFramebufferUpdate(0, 0,
                                         server_info.framebufferWidth,
                                         server_info.framebufferHeight,
                                         false);

        // Process messages for a longer period to capture the animation
        int updates_received = 0;
        int idle_count = 0;
        const int max_idle = 20;  // 2 seconds with no updates = animation done

        std::cout << "Waiting for animation to complete...\n";
        while (idle_count < max_idle && client.isConnected()) {
            if (client.processMessage()) {
                updates_received++;
                idle_count = 0;  // Reset idle counter
                std::cout << "  Update " << updates_received << " received\n";

                // Request another incremental update
                client.requestFramebufferUpdate(0, 0,
                                                 server_info.framebufferWidth,
                                                 server_info.framebufferHeight,
                                                 true);
            } else {
                idle_count++;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }

        // Now save the final screenshot from the complete framebuffer
        {
            std::string filename = "screenshot_" + std::to_string(screenshot_count++) + ".png";
            saveAsPng(client.framebuffer(), filename);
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
