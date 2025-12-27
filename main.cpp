#include <iostream>
#include <string>
#include <iomanip>
#include "rfb_client.hpp"
#include "rfb_types.hpp"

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

int main(int argc, char* argv[]) {
    // Parse command line arguments
    std::string host = "localhost";
    rfb::U16 display = 0;
    std::string password = "";
    
    // Show usage if requested
    if (argc > 1 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
        std::cout << "VNC Client Example\n";
        std::cout << "==================\n\n";
        std::cout << "Usage: " << argv[0] << " [host] [display] [password]\n\n";
        std::cout << "Arguments:\n";
        std::cout << "  host     - VNC server hostname or IP (default: localhost)\n";
        std::cout << "  display  - VNC display number (default: 0, connects to port 5900)\n";
        std::cout << "  password - VNC password (default: empty, for no authentication)\n\n";
        std::cout << "Example:\n";
        std::cout << "  " << argv[0] << " 192.168.1.100 1 mypassword\n";
        std::cout << "  Connects to 192.168.1.100:5901 with password 'mypassword'\n\n";
        return 0;
    }
    
    if (argc > 1) {
        host = argv[1];
    }
    if (argc > 2) {
        display = static_cast<rfb::U16>(std::stoi(argv[2]));
    }
    if (argc > 3) {
        password = argv[3];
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
    
    callbacks.on_framebuffer_update = [](const rfb::FramebufferUpdateMsg& update) {
        std::cout << "\n--- Framebuffer Update ---\n";
        std::cout << "Rectangles: " << update.rectangles.size() << "\n";
        for (size_t i = 0; i < update.rectangles.size(); ++i) {
            const auto& rect = update.rectangles[i];
            std::cout << "  Rectangle " << i << ": "
                      << "pos=(" << rect.x_position << "," << rect.y_position << ") "
                      << "size=" << rect.width << "x" << rect.height << " "
                      << "encoding=" << rect.encoding_type << " "
                      << "data=" << rect.pixel_data.size() << " bytes\n";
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
        
        // Set preferred encodings (from most preferred to least)
        std::vector<rfb::S32> encodings = {
            static_cast<rfb::S32>(rfb::EncodingType::ZRLE),
            static_cast<rfb::S32>(rfb::EncodingType::TRLE),
            static_cast<rfb::S32>(rfb::EncodingType::Hextile),
            static_cast<rfb::S32>(rfb::EncodingType::RRE),
            static_cast<rfb::S32>(rfb::EncodingType::CopyRect),
            static_cast<rfb::S32>(rfb::EncodingType::Raw),
            static_cast<rfb::S32>(rfb::EncodingType::CursorPseudo),
            static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo)
        };
        client.set_encodings(encodings);
        
        std::cout << "\nSet encodings: ZRLE, TRLE, Hextile, RRE, CopyRect, Raw, Cursor, DesktopSize\n";
        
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
        
        while (message_count < max_messages && client.is_connected()) {
            if (client.process_message()) {
                message_count++;
                
                // Request incremental update after each received update
                if (message_count % 3 == 0) {
                    client.request_framebuffer_update(0, 0,
                                                     server_info.framebuffer_width,
                                                     server_info.framebuffer_height,
                                                     true);
                    std::cout << "Requested incremental update\n";
                }
            }
        }
        
        std::cout << "\nProcessed " << message_count << " messages\n";
        
        // Send some example events
        std::cout << "\nSending example key event (Enter key press/release)...\n";
        client.send_key_event(0xFF0D, true);  // Enter key down
        client.send_key_event(0xFF0D, false); // Enter key up
        
        std::cout << "Sending example pointer event (move to center of screen)...\n";
        client.send_pointer_event(0, 
                                 server_info.framebuffer_width / 2,
                                 server_info.framebuffer_height / 2);
        
        std::cout << "Sending example cut text...\n";
        client.send_cut_text("Hello from VNC client example!");
        
        // Disconnect
        client.disconnect();
        
        std::cout << "\n=== Example completed successfully ===\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
        return 1;
    }
}
