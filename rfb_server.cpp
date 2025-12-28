#include "rfb_server.hpp"
#include "rfb_buffer.hpp"
#include <stdexcept>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <thread>

namespace rfb {

namespace {
    // Helper functions for byte order conversion
    inline U16 from_network_u16(U16 value) {
        return ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);
    }
    
    inline U32 from_network_u32(U32 value) {
        return ((value & 0xFF000000) >> 24) |
               ((value & 0x00FF0000) >> 8)  |
               ((value & 0x0000FF00) << 8)  |
               ((value & 0x000000FF) << 24);
    }
    
    inline S32 from_network_s32(S32 value) {
        U32 uval = static_cast<U32>(value);
        return static_cast<S32>(from_network_u32(uval));
    }
    
    inline U16 to_network_u16(U16 value) {
        return ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);
    }
    
    inline U32 to_network_u32(U32 value) {
        return ((value & 0xFF000000) >> 24) |
               ((value & 0x00FF0000) >> 8)  |
               ((value & 0x0000FF00) << 8)  |
               ((value & 0x000000FF) << 24);
    }
    
    inline S32 to_network_s32(S32 value) {
        U32 uval = static_cast<U32>(value);
        return static_cast<S32>(to_network_u32(uval));
    }
}

// ===== ServerSession Implementation =====

ServerSession::ServerSession(std::unique_ptr<Transport> connection, const ServerInit& server_init,
                             const std::string& password, const ServerCallbacks& callbacks)
    : m_connection(std::move(connection))
    , m_serverInit(server_init)
    , m_password(password)
    , m_callbacks(callbacks)
    , m_ready(false)
    , m_clientPixelFormat(server_init.pixelFormat)
{
}

ServerSession::~ServerSession() {
    disconnect();
}

ServerSession::ServerSession(ServerSession&& other) noexcept
    : m_connection(std::move(other.m_connection))
    , m_serverInit(std::move(other.m_serverInit))
    , m_password(std::move(other.m_password))
    , m_callbacks(std::move(other.m_callbacks))
    , m_ready(other.m_ready)
    , m_clientPixelFormat(other.m_clientPixelFormat)
    , m_clientEncodings(std::move(other.m_clientEncodings))
{
    other.m_ready = false;
}

ServerSession& ServerSession::operator=(ServerSession&& other) noexcept {
    if (this != &other) {
        m_connection = std::move(other.m_connection);
        m_serverInit = std::move(other.m_serverInit);
        m_password = std::move(other.m_password);
        m_callbacks = std::move(other.m_callbacks);
        m_ready = other.m_ready;
        m_clientPixelFormat = other.m_clientPixelFormat;
        m_clientEncodings = std::move(other.m_clientEncodings);
        other.m_ready = false;
    }
    return *this;
}

bool ServerSession::isConnected() const {
    return m_connection && m_connection->isConnected();
}

void ServerSession::disconnect() {
    if (m_connection && m_connection->isConnected()) {
        m_connection->close();
        m_ready = false;
    }
}

std::string ServerSession::peerAddress() const {
    if (m_connection) {
        return m_connection->peerAddress();
    }
    return "";
}

void ServerSession::start() {
    try {
        performHandshake();
        m_ready = true;
        
        if (m_callbacks.onClientConnected) {
            m_callbacks.onClientConnected(this);
        }
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Handshake failed: ") + e.what());
        }
        disconnect();
        throw;
    }
}

void ServerSession::performHandshake() {
    protocolVersionHandshake();
    securityHandshake();
    initializationHandshake();
}

void ServerSession::protocolVersionHandshake() {
    // Send server protocol version (3.8)
    ProtocolVersion server_version;
    server_version.major = 3;
    server_version.minor = 8;
    std::vector<U8> server_version_data = serialize(server_version);
    m_connection->send(server_version_data.data(), server_version_data.size());
    
    // Receive client protocol version
    std::vector<U8> version_buffer = readBytes(ProtocolVersion::SIZE);
    ProtocolVersion client_version = parseProtocolVersion(version_buffer);
    
    // Verify version compatibility (we support 3.3, 3.7, 3.8)
    if (client_version.major != 3 || 
        (client_version.minor != 3 && client_version.minor != 7 && client_version.minor != 8)) {
        throw std::runtime_error("Unsupported protocol version");
    }
}

void ServerSession::securityHandshake() {
    // Prepare list of security types
    std::vector<SecurityType> security_types;
    if (!m_password.empty()) {
        security_types.push_back(SecurityType::VNCAuthentication);
    }
    security_types.push_back(SecurityType::None);
    
    // Send security types
    SecurityTypes sec_types;
    sec_types.types = security_types;
    std::vector<U8> sec_types_data = serialize(sec_types);
    m_connection->send(sec_types_data.data(), sec_types_data.size());
    
    // Receive client's selected security type
    std::vector<U8> selection_buffer = readBytes(1);
    SecurityType selected_type = static_cast<SecurityType>(selection_buffer[0]);
    
    // Verify selected type is in our list
    bool valid_selection = false;
    for (SecurityType type : security_types) {
        if (type == selected_type) {
            valid_selection = true;
            break;
        }
    }
    
    if (!valid_selection) {
        throw std::runtime_error("Invalid security type selected");
    }
    
    // Perform security-specific handshake
    bool auth_success = true;
    if (selected_type == SecurityType::VNCAuthentication) {
        auto security_handler = createSecurityHandler(SecurityType::VNCAuthentication, m_password);
        
        // Generate and send challenge
        std::vector<U8> challenge = security_handler->generateChallenge();
        m_connection->send(challenge.data(), challenge.size());
        
        // Receive and verify response
        std::vector<U8> response = readBytes(16);
        auth_success = security_handler->verifyResponse(response);
    }
    
    // Send security result
    SecurityResult result;
    result.status = auth_success ? 0 : 1;
    if (!auth_success) {
        result.reason = "Authentication failed";
    }
    std::vector<U8> result_data = serialize(result);
    m_connection->send(result_data.data(), result_data.size());
    
    if (!auth_success) {
        throw std::runtime_error("Authentication failed");
    }
}

void ServerSession::initializationHandshake() {
    // Receive ClientInit
    std::vector<U8> client_init_buffer = readBytes(ClientInit::SIZE);
    ClientInit client_init = parseClientInit(client_init_buffer);
    
    // Send ServerInit
    std::vector<U8> server_init_data = serialize(m_serverInit);
    m_connection->send(server_init_data.data(), server_init_data.size());
}

void ServerSession::sendFramebufferUpdate(const FramebufferUpdateMsg& msg) {
    if (!isConnected()) {
        return;
    }
    
    try {
        std::vector<U8> data = serialize(msg);
        m_connection->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Failed to send framebuffer update: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::sendColorMapEntries(const SetColorMapEntriesMsg& msg) {
    if (!isConnected()) {
        return;
    }
    
    try {
        std::vector<U8> data = serialize(msg);
        m_connection->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Failed to send color map entries: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::sendBell() {
    if (!isConnected()) {
        return;
    }
    
    try {
        BellMsg msg;
        std::vector<U8> data = serialize(msg);
        m_connection->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Failed to send bell: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::sendCutText(const std::string& text) {
    if (!isConnected()) {
        return;
    }
    
    try {
        ServerCutTextMsg msg;
        msg.text = text;
        std::vector<U8> data = serialize(msg);
        m_connection->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Failed to send cut text: ") + e.what());
        }
        disconnect();
    }
}

bool ServerSession::processMessage() {
    if (!isConnected() || !m_ready) {
        return false;
    }
    
    // Check if data is available (non-blocking)
    if (!m_connection->hasDataAvailable(0)) {
        return false;
    }
    
    try {
        // Read message type
        U8 msg_type = m_connection->receiveU8();
        
        // Process message based on type
        switch (static_cast<ClientToServerMsg>(msg_type)) {
            case ClientToServerMsg::SetPixelFormat:
                parseSetPixelFormat();
                break;
                
            case ClientToServerMsg::SetEncodings:
                parseSetEncodings();
                break;
                
            case ClientToServerMsg::FramebufferUpdateRequest:
                parseFramebufferUpdateRequest();
                break;
                
            case ClientToServerMsg::KeyEvent:
                parseKeyEvent();
                break;
                
            case ClientToServerMsg::PointerEvent:
                parsePointerEvent();
                break;
                
            case ClientToServerMsg::ClientCutText:
                parseClientCutText();
                break;
                
            default:
                if (m_callbacks.onError) {
                    m_callbacks.onError("Unknown message type: " + std::to_string(msg_type));
                }
                return false;
        }
        
        return true;
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Error processing message: ") + e.what());
        }
        disconnect();
        return false;
    }
}

void ServerSession::parseSetPixelFormat() {
    // Read padding (3 bytes) and pixel format (16 bytes)
    std::vector<U8> buffer = readBytes(3 + 16);
    
    // Parse pixel format (skip 3 bytes padding)
    PixelFormat format;
    std::memcpy(&format, &buffer[3], sizeof(PixelFormat));
    
    m_clientPixelFormat = format;
    
    if (m_callbacks.onSetPixelFormat) {
        m_callbacks.onSetPixelFormat(this, format);
    }
}

void ServerSession::parseSetEncodings() {
    // Read padding (1 byte) and number of encodings (2 bytes)
    std::vector<U8> header = readBytes(3);
    U16 num_encodings;
    std::memcpy(&num_encodings, &header[1], sizeof(U16));
    num_encodings = from_network_u16(num_encodings);
    
    // Read encodings
    std::vector<S32> encodings;
    for (U16 i = 0; i < num_encodings; ++i) {
        std::vector<U8> enc_buffer = readBytes(4);
        S32 encoding;
        std::memcpy(&encoding, enc_buffer.data(), sizeof(S32));
        encoding = from_network_s32(encoding);
        encodings.push_back(encoding);
    }
    
    m_clientEncodings = encodings;
    
    if (m_callbacks.onSetEncodings) {
        m_callbacks.onSetEncodings(this, encodings);
    }
}

void ServerSession::parseFramebufferUpdateRequest() {
    // Read incremental flag (1 byte), x (2 bytes), y (2 bytes), width (2 bytes), height (2 bytes)
    std::vector<U8> buffer = readBytes(9);
    
    U8 incremental = buffer[0];
    U16 x, y, width, height;
    
    std::memcpy(&x, &buffer[1], sizeof(U16));
    std::memcpy(&y, &buffer[3], sizeof(U16));
    std::memcpy(&width, &buffer[5], sizeof(U16));
    std::memcpy(&height, &buffer[7], sizeof(U16));
    
    x = from_network_u16(x);
    y = from_network_u16(y);
    width = from_network_u16(width);
    height = from_network_u16(height);
    
    if (m_callbacks.onFramebufferUpdateRequest) {
        m_callbacks.onFramebufferUpdateRequest(this, x, y, width, height, incremental != 0);
    }
}

void ServerSession::parseKeyEvent() {
    // Read down_flag (1 byte), padding (2 bytes), key (4 bytes)
    std::vector<U8> buffer = readBytes(7);
    
    U8 down_flag = buffer[0];
    U32 key;
    std::memcpy(&key, &buffer[3], sizeof(U32));
    key = from_network_u32(key);
    
    if (m_callbacks.onKeyEvent) {
        m_callbacks.onKeyEvent(this, key, down_flag != 0);
    }
}

void ServerSession::parsePointerEvent() {
    // Read button_mask (1 byte), x (2 bytes), y (2 bytes)
    std::vector<U8> buffer = readBytes(5);
    
    U8 button_mask = buffer[0];
    U16 x, y;
    
    std::memcpy(&x, &buffer[1], sizeof(U16));
    std::memcpy(&y, &buffer[3], sizeof(U16));
    
    x = from_network_u16(x);
    y = from_network_u16(y);
    
    if (m_callbacks.onPointerEvent) {
        m_callbacks.onPointerEvent(this, button_mask, x, y);
    }
}

void ServerSession::parseClientCutText() {
    // Read padding (3 bytes) and length (4 bytes)
    std::vector<U8> header = readBytes(7);
    
    U32 length;
    std::memcpy(&length, &header[3], sizeof(U32));
    length = from_network_u32(length);
    
    // Read text
    std::vector<U8> text_data = readBytes(length);
    std::string text(reinterpret_cast<const char*>(text_data.data()), length);
    
    if (m_callbacks.onClientCutText) {
        m_callbacks.onClientCutText(this, text);
    }
}

std::vector<U8> ServerSession::readBytes(size_t count) {
    std::vector<U8> buffer(count);
    m_connection->receive(buffer.data(), count);
    return buffer;
}

// ===== Server Implementation =====

Server::Server()
    : m_listenConnection(createTransport(TransportType::TCP)),
      m_running(false)
{
    // Set default values
    m_serverInit.framebufferWidth = 1024;
    m_serverInit.framebufferHeight = 768;
    m_serverInit.pixelFormat.bitsPerPixel = 32;
    m_serverInit.pixelFormat.depth = 24;
    m_serverInit.pixelFormat.bigEndianFlag = 0;
    m_serverInit.pixelFormat.trueColorFlag = 1;
    m_serverInit.pixelFormat.redMax = 255;
    m_serverInit.pixelFormat.greenMax = 255;
    m_serverInit.pixelFormat.blueMax = 255;
    m_serverInit.pixelFormat.redShift = 16;
    m_serverInit.pixelFormat.greenShift = 8;
    m_serverInit.pixelFormat.blueShift = 0;
    std::memset(m_serverInit.pixelFormat.padding, 0, 3);
    m_serverInit.name = "RFB Server";
}

Server::~Server() {
    stop();
}

Server::Server(Server&& other) noexcept
    : m_listenConnection(std::move(other.m_listenConnection)),
      m_serverInit(std::move(other.m_serverInit)),
      m_password(std::move(other.m_password)),
      m_callbacks(std::move(other.m_callbacks)),
      m_running(other.m_running),
      m_sessions(std::move(other.m_sessions)) {
    other.m_running = false;
}

Server& Server::operator=(Server&& other) noexcept {
    if (this != &other) {
        stop();
        
        m_listenConnection = std::move(other.m_listenConnection);
        m_serverInit = std::move(other.m_serverInit);
        m_password = std::move(other.m_password);
        m_callbacks = std::move(other.m_callbacks);
        m_running = other.m_running;
        m_sessions = std::move(other.m_sessions);
        
        other.m_running = false;
    }
    return *this;
}

void Server::setFramebufferSize(U16 width, U16 height) {
    m_serverInit.framebufferWidth = width;
    m_serverInit.framebufferHeight = height;
}

void Server::setPixelFormat(const PixelFormat& format) {
    m_serverInit.pixelFormat = format;
}

void Server::setName(const std::string& name) {
    m_serverInit.name = name;
}

void Server::setPassword(const std::string& password) {
    m_password = password;
}

void Server::setCallbacks(const ServerCallbacks& callbacks) {
    m_callbacks = callbacks;
}

void Server::start(U16 display_number) {
    if (m_running) {
        throw std::runtime_error("Server already running");
    }
    
    // Listen on port 5900+N
    U16 port = 5900 + display_number;
    m_listenConnection->listen(port);
    m_running = true;
}

void Server::stop() {
    if (m_running) {
        // Disconnect all sessions
        for (auto& session : m_sessions) {
            if (session) {
                session->disconnect();
            }
        }
        m_sessions.clear();
        
        // Close listen socket
        m_listenConnection->close();
        m_running = false;
    }
}

bool Server::acceptClient() {
    if (!m_running) {
        return false;
    }
    
    try {
        // Check if there's a pending connection (non-blocking)
        m_listenConnection->setBlocking(false);
        
        auto client_connection = m_listenConnection->accept();
        if (!client_connection) {
            return false;
        }
        
        // Create new session
        auto session = std::make_unique<ServerSession>(
            std::move(client_connection),
            m_serverInit,
            m_password,
            m_callbacks
        );
        
        // Start handshake
        session->start();
        
        // Add to sessions list
        m_sessions.push_back(std::move(session));
        
        return true;
    } catch (const std::exception& e) {
        if (m_callbacks.onError) {
            m_callbacks.onError(std::string("Failed to accept client: ") + e.what());
        }
        return false;
    }
}

void Server::processMessages() {
    if (!m_running) {
        return;
    }
    
    // Process messages from all connected clients
    for (auto& session : m_sessions) {
        if (session && session->isConnected()) {
            session->processMessage();
        }
    }
    
    // Clean up disconnected sessions
    cleanupSessions();
}

void Server::runEventLoop() {
    while (m_running) {
        // Try to accept new clients
        acceptClient();
        
        // Process messages from connected clients
        processMessages();
        
        // Small delay to avoid busy waiting
        // In a real implementation, use select/poll/epoll
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void Server::broadcastFramebufferUpdate(const FramebufferUpdateMsg& msg) {
    for (auto& session : m_sessions) {
        if (session && session->isConnected() && session->isReady()) {
            session->sendFramebufferUpdate(msg);
        }
    }
}

void Server::broadcastBell() {
    for (auto& session : m_sessions) {
        if (session && session->isConnected() && session->isReady()) {
            session->sendBell();
        }
    }
}

void Server::broadcastCutText(const std::string& text) {
    for (auto& session : m_sessions) {
        if (session && session->isConnected() && session->isReady()) {
            session->sendCutText(text);
        }
    }
}

void Server::cleanupSessions() {
    // Remove disconnected sessions
    auto it = std::remove_if(m_sessions.begin(), m_sessions.end(),
        [this](const std::unique_ptr<ServerSession>& session) {
            if (!session || !session->isConnected()) {
                if (session && m_callbacks.onClientDisconnected) {
                    m_callbacks.onClientDisconnected(session.get());
                }
                return true;
            }
            return false;
        });
    
    m_sessions.erase(it, m_sessions.end());
}

}
