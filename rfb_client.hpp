#ifndef RFB_CLIENT_HPP
#define RFB_CLIENT_HPP

#include "rfb_types.hpp"
#include "rfb_transport.hpp"
#include "rfb_handshake.hpp"
#include "rfb_security.hpp"
#include "rfb_messages.hpp"
#include "rfb_server_messages.hpp"
#include <string>
#include <memory>
#include <functional>
#include <vector>

// Forward declare z_stream from zlib
struct z_stream_s;
typedef struct z_stream_s z_stream;

namespace rfb {

// Event callbacks for client
struct ClientCallbacks {
    // Called when framebuffer update is received
    std::function<void(const FramebufferUpdateMsg&)> on_framebuffer_update;
    
    // Called when color map entries are set
    std::function<void(const SetColorMapEntriesMsg&)> on_color_map_entries;
    
    // Called when bell is received
    std::function<void()> on_bell;
    
    // Called when server cut text is received
    std::function<void(const std::string&)> on_server_cut_text;
    
    // Called when connection is established
    std::function<void(const ServerInit&)> on_connected;
    
    // Called when connection is closed
    std::function<void()> on_disconnected;
    
    // Called when error occurs
    std::function<void(const std::string&)> on_error;
};

class Client {
public:
    Client();
    ~Client();
    
    // Disable copy
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    
    // Connection management
    void connect(const std::string& host, U16 display_number, const std::string& password = "");
    void disconnect();
    bool is_connected() const;
    
    // Set event callbacks
    void set_callbacks(const ClientCallbacks& callbacks);
    
    // Get server information
    const ServerInit& server_info() const { return server_init_; }
    
    // Send client-to-server messages
    void set_pixel_format(const PixelFormat& format);
    void set_encodings(const std::vector<S32>& encodings);
    void request_framebuffer_update(U16 x, U16 y, U16 width, U16 height, bool incremental);
    void send_key_event(U32 key, bool down);
    void send_pointer_event(U8 button_mask, U16 x, U16 y);
    void send_cut_text(const std::string& text);

    // Convenience functions
    void send_ctrl_alt_delete();
    
    // Process incoming messages (non-blocking)
    // Returns true if a message was processed, false if no message available
    bool process_message();
    
    // Process messages in a loop with timeout (blocking)
    // Returns false when connection is closed
    void run_event_loop();

private:
    std::unique_ptr<Transport> connection_;
    ClientCallbacks callbacks_;
    ServerInit server_init_;
    bool connected_;

    // ZRLE decompression stream (persistent across rectangles)
    // Using unique_ptr to hide zlib implementation details
    std::unique_ptr<z_stream> zrle_stream_;
    bool zrle_stream_initialized_;

    // Handshake process
    void perform_handshake(const std::string& password);
    void protocol_version_handshake();
    void security_handshake(const std::string& password);
    void initialization_handshake();

    // Message parsing
    void parse_framebuffer_update();
    void parse_set_color_map_entries();
    void parse_bell();
    void parse_server_cut_text();

    // ZRLE stream management
    void init_zrle_stream();
    void reset_zrle_stream();
    std::vector<U8> decompress_zrle(const U8* compressed_data, U32 compressed_length, size_t estimated_size);

    // Helper to read exact number of bytes
    std::vector<U8> read_bytes(size_t count);
};

}

#endif
