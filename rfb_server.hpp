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
    std::function<void(ServerSession*)> onClientConnected;
    
    // Called when a client disconnects
    std::function<void(ServerSession*)> onClientDisconnected;
    
    // Called when client requests pixel format change
    std::function<void(ServerSession*, const PixelFormat&)> onSetPixelFormat;
    
    // Called when client requests encoding change
    std::function<void(ServerSession*, const std::vector<S32>&)> onSetEncodings;
    
    // Called when client requests framebuffer update
    std::function<void(ServerSession*, U16 x, U16 y, U16 width, U16 height, bool incremental)> onFramebufferUpdateRequest;
    
    // Called when client sends key event
    std::function<void(ServerSession*, U32 key, bool down)> onKeyEvent;
    
    // Called when client sends pointer event
    std::function<void(ServerSession*, U8 button_mask, U16 x, U16 y)> onPointerEvent;
    
    // Called when client sends cut text
    std::function<void(ServerSession*, const std::string&)> onClientCutText;
    
    // Called when an error occurs
    std::function<void(const std::string&)> onError;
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
    bool isConnected() const;
    void disconnect();
    std::string peerAddress() const;
    
    // Get client information
    const PixelFormat& clientPixelFormat() const { return m_clientPixelFormat; }
    const std::vector<S32>& clientEncodings() const { return m_clientEncodings; }
    
    // Send server-to-client messages
    void sendFramebufferUpdate(const FramebufferUpdateMsg& msg);
    void sendColorMapEntries(const SetColorMapEntriesMsg& msg);
    void sendBell();
    void sendCutText(const std::string& text);
    
    // Process incoming messages (non-blocking)
    // Returns true if a message was processed, false if no message available
    bool processMessage();
    
    // Check if session is ready (handshake complete)
    bool isReady() const { return m_ready; }
    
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
    void performHandshake();
    void protocolVersionHandshake();
    void securityHandshake();
    void initializationHandshake();
    
    // Message parsing
    void parseSetPixelFormat();
    void parseSetEncodings();
    void parseFramebufferUpdateRequest();
    void parseKeyEvent();
    void parsePointerEvent();
    void parseClientCutText();
    
    // Helper to read exact number of bytes
    std::vector<U8> readBytes(size_t count);
};

// RFB Server
class Server {
public:
    Server();
    ~Server();
    
    // Disable copy
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    
    // Enable move
    Server(Server&& other) noexcept;
    Server& operator=(Server&& other) noexcept;
    
    // Server configuration
    void setFramebufferSize(U16 width, U16 height);
    void setPixelFormat(const PixelFormat& format);
    void setName(const std::string& name);
    void setPassword(const std::string& password);
    
    // Server management
    void start(U16 display_number);
    void stop();
    bool isRunning() const { return m_running; }
    
    // Set event callbacks
    void setCallbacks(const ServerCallbacks& callbacks);
    
    // Accept new client connections (non-blocking)
    // Returns true if a client was accepted, false if no client waiting
    bool acceptClient();
    
    // Process messages from all connected clients (non-blocking)
    void processMessages();
    
    // Run the server event loop (blocking)
    void runEventLoop();
    
    // Get list of connected sessions
    const std::vector<std::unique_ptr<ServerSession>>& sessions() const { return m_sessions; }
    
    // Broadcast message to all connected clients
    void broadcastFramebufferUpdate(const FramebufferUpdateMsg& msg);
    void broadcastBell();
    void broadcastCutText(const std::string& text);
    
private:
    std::unique_ptr<Transport> m_listenConnection;
    ServerInit m_serverInit;
    std::string m_password;
    ServerCallbacks m_callbacks;
    bool m_running;
    
    std::vector<std::unique_ptr<ServerSession>> m_sessions;
    
    // Remove disconnected sessions
    void cleanupSessions();
};

}

