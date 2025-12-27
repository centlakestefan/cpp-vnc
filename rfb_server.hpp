#pragma once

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

namespace rfb {

// Forward declaration
class ServerSession;

// Event callbacks for server
struct ServerCallbacks {
    // Called when a new client connects and completes handshake
    std::function<void(ServerSession*)> on_client_connected;
    
    // Called when a client disconnects
    std::function<void(ServerSession*)> on_client_disconnected;
    
    // Called when client requests pixel format change
    std::function<void(ServerSession*, const PixelFormat&)> on_set_pixel_format;
    
    // Called when client requests encoding change
    std::function<void(ServerSession*, const std::vector<S32>&)> on_set_encodings;
    
    // Called when client requests framebuffer update
    std::function<void(ServerSession*, U16 x, U16 y, U16 width, U16 height, bool incremental)> on_framebuffer_update_request;
    
    // Called when client sends key event
    std::function<void(ServerSession*, U32 key, bool down)> on_key_event;
    
    // Called when client sends pointer event
    std::function<void(ServerSession*, U8 button_mask, U16 x, U16 y)> on_pointer_event;
    
    // Called when client sends cut text
    std::function<void(ServerSession*, const std::string&)> on_client_cut_text;
    
    // Called when an error occurs
    std::function<void(const std::string&)> on_error;
};

// Represents a single client session
class ServerSession {
public:
    ServerSession(std::unique_ptr<Transport> connection, const ServerInit& server_init,
                  const std::string& password, const ServerCallbacks& callbacks);
    ~ServerSession();
    
    // Disable copy
    ServerSession(const ServerSession&) = delete;
    ServerSession& operator=(const ServerSession&) = delete;
    
    // Enable move
    ServerSession(ServerSession&& other) noexcept;
    ServerSession& operator=(ServerSession&& other) noexcept;
    
    // Session management
    bool is_connected() const;
    void disconnect();
    std::string peer_address() const;
    
    // Get client information
    const PixelFormat& client_pixel_format() const { return m_clientPixelFormat; }
    const std::vector<S32>& client_encodings() const { return m_clientEncodings; }
    
    // Send server-to-client messages
    void send_framebuffer_update(const FramebufferUpdateMsg& msg);
    void send_color_map_entries(const SetColorMapEntriesMsg& msg);
    void send_bell();
    void send_cut_text(const std::string& text);
    
    // Process incoming messages (non-blocking)
    // Returns true if a message was processed, false if no message available
    bool process_message();
    
    // Check if session is ready (handshake complete)
    bool is_ready() const { return m_ready; }
    
    // Start the session (perform handshake)
    void start();
    
private:
    std::unique_ptr<Transport> m_connection;
    ServerInit m_serverInit;
    std::string m_password;
    ServerCallbacks m_callbacks;
    bool m_ready;
    
    PixelFormat m_clientPixelFormat;
    std::vector<S32> m_clientEncodings;
    
    // Handshake process
    void perform_handshake();
    void protocol_version_handshake();
    void security_handshake();
    void initialization_handshake();
    
    // Message parsing
    void parse_set_pixel_format();
    void parse_set_encodings();
    void parse_framebuffer_update_request();
    void parse_key_event();
    void parse_pointer_event();
    void parse_client_cut_text();
    
    // Helper to read exact number of bytes
    std::vector<U8> read_bytes(size_t count);
};

// RFB Server
class Server {
public:
    Server();
    ~Server();
    
    // Disable copy
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    
    // Server configuration
    void set_framebuffer_size(U16 width, U16 height);
    void set_pixel_format(const PixelFormat& format);
    void set_name(const std::string& name);
    void set_password(const std::string& password);
    
    // Server management
    void start(U16 display_number);
    void stop();
    bool is_running() const { return m_running; }
    
    // Set event callbacks
    void set_callbacks(const ServerCallbacks& callbacks);
    
    // Accept new client connections (non-blocking)
    // Returns true if a client was accepted, false if no client waiting
    bool accept_client();
    
    // Process messages from all connected clients (non-blocking)
    void process_messages();
    
    // Run the server event loop (blocking)
    void run_event_loop();
    
    // Get list of connected sessions
    const std::vector<std::unique_ptr<ServerSession>>& sessions() const { return m_sessions; }
    
    // Broadcast message to all connected clients
    void broadcast_framebuffer_update(const FramebufferUpdateMsg& msg);
    void broadcast_bell();
    void broadcast_cut_text(const std::string& text);
    
private:
    std::unique_ptr<Transport> m_listenConnection;
    ServerInit m_serverInit;
    std::string m_password;
    ServerCallbacks m_callbacks;
    bool m_running;
    
    std::vector<std::unique_ptr<ServerSession>> m_sessions;
    
    // Remove disconnected sessions
    void cleanup_sessions();
};

}

