#include <iostream>
#include <string>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <thread>
#include <chrono>
#include "rfb_server.hpp"
#include "rfb_framebuffer.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_types.hpp"

// Simple VNC server example demonstrating the library usage

// Type aliases for convenience
using rfb::U8;
using rfb::U16;
using rfb::U32;
using rfb::S32;

// Global framebuffer
rfb::Framebuffer framebuffer;

// Animation state
int animation_frame = 0;

// Create a simple test pattern in the framebuffer
void draw_test_pattern() {
    const U16 width = framebuffer.width();
    const U16 height = framebuffer.height();
    
    // Draw a gradient background
    for (U16 y = 0; y < height; ++y) {
        for (U16 x = 0; x < width; ++x) {
            U8 r = static_cast<U8>((x * 255) / width);
            U8 g = static_cast<U8>((y * 255) / height);
            U8 b = 128;
            rfb::U32 pixel = (r << 16) | (g << 8) | b;
            framebuffer.set_pixel(x, y, pixel);
        }
    }
    
    framebuffer.mark_all_dirty();
}

// Animate the framebuffer
void animate_framebuffer() {
    const U16 width = framebuffer.width();
    const U16 height = framebuffer.height();
    
    // Draw a moving rectangle
    const U16 rect_size = 50;
    U16 x = (animation_frame * 2) % (width - rect_size);
    U16 y = (animation_frame) % (height - rect_size);
    
    // Calculate color based on animation frame
    U8 r = static_cast<U8>((animation_frame * 3) % 256);
    U8 g = static_cast<U8>((animation_frame * 5) % 256);
    U8 b = static_cast<U8>((animation_frame * 7) % 256);
    rfb::U32 color = (r << 16) | (g << 8) | b;
    
    // Draw the rectangle
    framebuffer.fill_rectangle(x, y, rect_size, rect_size, color);
    framebuffer.mark_dirty(x, y, rect_size, rect_size);
    
    animation_frame++;
}

// Send framebuffer update to a specific session
void send_update_to_session(rfb::ServerSession* session) {
    if (!session->is_ready()) {
        return;
    }
    
    const auto& dirty_regions = framebuffer.get_dirty_regions();
    if (dirty_regions.empty()) {
        return;
    }
    
    // Create framebuffer update message
    rfb::FramebufferUpdateMsg update_msg;
    
    // Get client pixel format for conversion
    const rfb::PixelFormat& client_pf = session->client_pixel_format();
    const rfb::PixelFormat& server_pf = framebuffer.pixel_format();
    
    // Convert dirty regions to rectangles
    for (const auto& rect : dirty_regions) {
        rfb::RectangleHeader rect_header;
        rect_header.x_position = rect.x;
        rect_header.y_position = rect.y;
        rect_header.width = rect.width;
        rect_header.height = rect.height;
        rect_header.encoding_type = static_cast<rfb::S32>(rfb::EncodingType::Raw);
        
        // Get pixel data for this rectangle
        std::vector<rfb::U32> pixels = framebuffer.get_rectangle(
            rect.x, rect.y, rect.width, rect.height);
        
        // Convert pixels and write to buffer
        const U8 bytes_per_pixel = client_pf.bits_per_pixel / 8;
        rect_header.pixel_data.reserve(pixels.size() * bytes_per_pixel);
        
        for (rfb::U32 pixel : pixels) {
            // Convert pixel from server format to client format
            rfb::U32 converted = rfb::convert_pixel(pixel, server_pf, client_pf);
            
            // Write pixel bytes
            for (U8 i = 0; i < bytes_per_pixel; ++i) {
                rect_header.pixel_data.push_back((converted >> (i * 8)) & 0xFF);
            }
        }
        
        update_msg.rectangles.push_back(rect_header);
    }
    
    // Send update to session
    session->send_framebuffer_update(update_msg);
}

int main(int argc, char* argv[]) {
    // Parse command line arguments
    rfb::U16 display = 0;
    std::string password = "";
    
    if (argc > 1 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
        std::cout << "VNC Server Example\n";
        std::cout << "==================\n\n";
        std::cout << "Usage: " << argv[0] << " [display] [password]\n\n";
        std::cout << "Arguments:\n";
        std::cout << "  display  - VNC display number (default: 0, listens on port 5900)\n";
        std::cout << "  password - VNC password (default: empty, no authentication required)\n\n";
        std::cout << "Example:\n";
        std::cout << "  " << argv[0] << " 1 mypassword\n";
        std::cout << "  Listens on port 5901 with password 'mypassword'\n\n";
        return 0;
    }
    
    if (argc > 1) {
        display = static_cast<rfb::U16>(std::stoi(argv[1]));
    }
    if (argc > 2) {
        password = argv[2];
    }
    
    std::cout << "VNC Server Example\n";
    std::cout << "==================\n";
    std::cout << "Starting server on port " << (5900 + display) << "\n";
    if (password.empty()) {
        std::cout << "Authentication: None\n";
    } else {
        std::cout << "Authentication: VNC password\n";
    }
    
    // Initialize framebuffer
    const U16 fb_width = 800;
    const U16 fb_height = 600;
    
    rfb::PixelFormat pf = rfb::pixel_format_rgb888();
    framebuffer.initialize(fb_width, fb_height, pf);
    
    std::cout << "Framebuffer: " << fb_width << "x" << fb_height << "\n";
    std::cout << "Pixel format: RGB888 (32-bit)\n";
    
    // Draw initial pattern
    draw_test_pattern();
    
    // Create server
    rfb::Server server;
    server.set_framebuffer_size(fb_width, fb_height);
    server.set_pixel_format(pf);
    server.set_name("VNC Server Example");
    if (!password.empty()) {
        server.set_password(password);
    }
    
    // Setup callbacks
    rfb::ServerCallbacks callbacks;
    
    callbacks.on_client_connected = [](rfb::ServerSession* session) {
        std::cout << "\n=== Client connected ===\n";
        std::cout << "Address: " << session->peer_address() << "\n";
    };
    
    callbacks.on_client_disconnected = [](rfb::ServerSession* session) {
        std::cout << "\n=== Client disconnected ===\n";
        std::cout << "Address: " << session->peer_address() << "\n";
    };
    
    callbacks.on_set_pixel_format = [](rfb::ServerSession* session, const rfb::PixelFormat& pf) {
        std::cout << "\n--- Client set pixel format ---\n";
        std::cout << "Bits per pixel: " << static_cast<int>(pf.bits_per_pixel) << "\n";
        std::cout << "Depth: " << static_cast<int>(pf.depth) << "\n";
    };
    
    callbacks.on_set_encodings = [](rfb::ServerSession* session, const std::vector<rfb::S32>& encodings) {
        std::cout << "\n--- Client set encodings ---\n";
        std::cout << "Number of encodings: " << encodings.size() << "\n";
        std::cout << "Encodings:";
        for (rfb::S32 enc : encodings) {
            std::cout << " " << enc;
        }
        std::cout << "\n";
    };
    
    callbacks.on_framebuffer_update_request = [](rfb::ServerSession* session, 
                                                   rfb::U16 x, rfb::U16 y, 
                                                   rfb::U16 width, rfb::U16 height, 
                                                   bool incremental) {
        std::cout << "\n--- Framebuffer update request ---\n";
        std::cout << "Region: (" << x << "," << y << ") " << width << "x" << height << "\n";
        std::cout << "Incremental: " << (incremental ? "yes" : "no") << "\n";
        
        // If non-incremental, mark the requested region as dirty
        if (!incremental) {
            framebuffer.mark_dirty(x, y, width, height);
        }
        
        // Send update to this session
        send_update_to_session(session);
        
        // Clear dirty regions after sending
        framebuffer.clear_dirty_regions();
    };
    
    callbacks.on_key_event = [](rfb::ServerSession* session, rfb::U32 key, bool down) {
        std::cout << "\n--- Key event ---\n";
        std::cout << "Key: 0x" << std::hex << key << std::dec << " (" << (down ? "down" : "up") << ")\n";
    };
    
    callbacks.on_pointer_event = [](rfb::ServerSession* session, rfb::U8 button_mask, 
                                     rfb::U16 x, rfb::U16 y) {
        std::cout << "\n--- Pointer event ---\n";
        std::cout << "Position: (" << x << "," << y << ")\n";
        std::cout << "Button mask: 0x" << std::hex << static_cast<int>(button_mask) << std::dec << "\n";
        
        // Draw a small circle at pointer position on left click
        if (button_mask & 0x01) {
            const U16 radius = 10;
            for (U16 dy = 0; dy < radius * 2; ++dy) {
                for (U16 dx = 0; dx < radius * 2; ++dx) {
                    // Calculate pixel position
                    S32 px = static_cast<S32>(x) + dx - radius;
                    S32 py = static_cast<S32>(y) + dy - radius;
                    
                    // Check if pixel is within framebuffer bounds
                    if (px >= 0 && px < framebuffer.width() && 
                        py >= 0 && py < framebuffer.height()) {
                        // Check if pixel is within circle
                        int dist_x = dx - radius;
                        int dist_y = dy - radius;
                        if (dist_x * dist_x + dist_y * dist_y <= radius * radius) {
                            framebuffer.set_pixel(px, py, 0xFFFFFF); // White
                        }
                    }
                }
            }
            
            // Mark dirty region (clamp to framebuffer bounds)
            S32 dirty_x = std::max(0, static_cast<S32>(x) - radius);
            S32 dirty_y = std::max(0, static_cast<S32>(y) - radius);
            S32 dirty_w = std::min(static_cast<S32>(framebuffer.width()) - dirty_x, radius * 2);
            S32 dirty_h = std::min(static_cast<S32>(framebuffer.height()) - dirty_y, radius * 2);
            
            if (dirty_w > 0 && dirty_h > 0) {
                framebuffer.mark_dirty(dirty_x, dirty_y, dirty_w, dirty_h);
            }
        }
    };
    
    callbacks.on_client_cut_text = [](rfb::ServerSession* session, const std::string& text) {
        std::cout << "\n--- Client cut text ---\n";
        std::cout << "Text (" << text.length() << " bytes): " << text << "\n";
    };
    
    callbacks.on_error = [](const std::string& error) {
        std::cerr << "\nERROR: " << error << "\n";
    };
    
    server.set_callbacks(callbacks);
    
    // Start server
    try {
        server.start(display);
        
        std::cout << "\n=== Server started successfully ===\n";
        std::cout << "Waiting for client connections...\n";
        std::cout << "Press Ctrl+C to stop the server\n\n";
        
        // Main loop
        auto last_animation_time = std::chrono::steady_clock::now();
        const auto animation_interval = std::chrono::milliseconds(50); // 20 FPS
        
        while (server.is_running()) {
            // Accept new clients
            server.accept_client();
            
            // Process messages from connected clients
            server.process_messages();
            
            // Animate framebuffer periodically
            auto now = std::chrono::steady_clock::now();
            if (now - last_animation_time >= animation_interval) {
                animate_framebuffer();
                
                // Send updates to all connected clients
                for (const auto& session_ptr : server.sessions()) {
                    send_update_to_session(session_ptr.get());
                }
                
                framebuffer.clear_dirty_regions();
                last_animation_time = now;
            }
            
            // Small sleep to avoid busy waiting
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        server.stop();
        std::cout << "\n=== Server stopped ===\n";
        return 0;
        
    } catch (const std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
        return 1;
    }
}
