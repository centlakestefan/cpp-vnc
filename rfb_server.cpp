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
    : connection_(std::move(connection))
    , server_init_(server_init)
    , password_(password)
    , callbacks_(callbacks)
    , ready_(false)
    , client_pixel_format_(server_init.pixel_format)
{
}

ServerSession::~ServerSession() {
    disconnect();
}

ServerSession::ServerSession(ServerSession&& other) noexcept
    : connection_(std::move(other.connection_))
    , server_init_(std::move(other.server_init_))
    , password_(std::move(other.password_))
    , callbacks_(std::move(other.callbacks_))
    , ready_(other.ready_)
    , client_pixel_format_(other.client_pixel_format_)
    , client_encodings_(std::move(other.client_encodings_))
{
    other.ready_ = false;
}

ServerSession& ServerSession::operator=(ServerSession&& other) noexcept {
    if (this != &other) {
        connection_ = std::move(other.connection_);
        server_init_ = std::move(other.server_init_);
        password_ = std::move(other.password_);
        callbacks_ = std::move(other.callbacks_);
        ready_ = other.ready_;
        client_pixel_format_ = other.client_pixel_format_;
        client_encodings_ = std::move(other.client_encodings_);
        other.ready_ = false;
    }
    return *this;
}

bool ServerSession::is_connected() const {
    return connection_ && connection_->is_connected();
}

void ServerSession::disconnect() {
    if (connection_ && connection_->is_connected()) {
        connection_->close();
        ready_ = false;
    }
}

std::string ServerSession::peer_address() const {
    if (connection_) {
        return connection_->peer_address();
    }
    return "";
}

void ServerSession::start() {
    try {
        perform_handshake();
        ready_ = true;
        
        if (callbacks_.on_client_connected) {
            callbacks_.on_client_connected(this);
        }
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Handshake failed: ") + e.what());
        }
        disconnect();
        throw;
    }
}

void ServerSession::perform_handshake() {
    protocol_version_handshake();
    security_handshake();
    initialization_handshake();
}

void ServerSession::protocol_version_handshake() {
    // Send server protocol version (3.8)
    ProtocolVersion server_version;
    server_version.major = 3;
    server_version.minor = 8;
    std::vector<U8> server_version_data = serialize(server_version);
    connection_->send(server_version_data.data(), server_version_data.size());
    
    // Receive client protocol version
    std::vector<U8> version_buffer = read_bytes(ProtocolVersion::SIZE);
    ProtocolVersion client_version = parse_protocol_version(version_buffer);
    
    // Verify version compatibility (we support 3.3, 3.7, 3.8)
    if (client_version.major != 3 || 
        (client_version.minor != 3 && client_version.minor != 7 && client_version.minor != 8)) {
        throw std::runtime_error("Unsupported protocol version");
    }
}

void ServerSession::security_handshake() {
    // Prepare list of security types
    std::vector<SecurityType> security_types;
    if (!password_.empty()) {
        security_types.push_back(SecurityType::VNCAuthentication);
    }
    security_types.push_back(SecurityType::None);
    
    // Send security types
    SecurityTypes sec_types;
    sec_types.types = security_types;
    std::vector<U8> sec_types_data = serialize(sec_types);
    connection_->send(sec_types_data.data(), sec_types_data.size());
    
    // Receive client's selected security type
    std::vector<U8> selection_buffer = read_bytes(1);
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
        auto security_handler = create_security_handler(SecurityType::VNCAuthentication, password_);
        
        // Generate and send challenge
        std::vector<U8> challenge = security_handler->generate_challenge();
        connection_->send(challenge.data(), challenge.size());
        
        // Receive and verify response
        std::vector<U8> response = read_bytes(16);
        auth_success = security_handler->verify_response(response);
    }
    
    // Send security result
    SecurityResult result;
    result.status = auth_success ? 0 : 1;
    if (!auth_success) {
        result.reason = "Authentication failed";
    }
    std::vector<U8> result_data = serialize(result);
    connection_->send(result_data.data(), result_data.size());
    
    if (!auth_success) {
        throw std::runtime_error("Authentication failed");
    }
}

void ServerSession::initialization_handshake() {
    // Receive ClientInit
    std::vector<U8> client_init_buffer = read_bytes(ClientInit::SIZE);
    ClientInit client_init = parse_client_init(client_init_buffer);
    
    // Send ServerInit
    std::vector<U8> server_init_data = serialize(server_init_);
    connection_->send(server_init_data.data(), server_init_data.size());
}

void ServerSession::send_framebuffer_update(const FramebufferUpdateMsg& msg) {
    if (!is_connected()) {
        return;
    }
    
    try {
        std::vector<U8> data = serialize(msg);
        connection_->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Failed to send framebuffer update: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::send_color_map_entries(const SetColorMapEntriesMsg& msg) {
    if (!is_connected()) {
        return;
    }
    
    try {
        std::vector<U8> data = serialize(msg);
        connection_->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Failed to send color map entries: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::send_bell() {
    if (!is_connected()) {
        return;
    }
    
    try {
        BellMsg msg;
        std::vector<U8> data = serialize(msg);
        connection_->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Failed to send bell: ") + e.what());
        }
        disconnect();
    }
}

void ServerSession::send_cut_text(const std::string& text) {
    if (!is_connected()) {
        return;
    }
    
    try {
        ServerCutTextMsg msg;
        msg.text = text;
        std::vector<U8> data = serialize(msg);
        connection_->send(data.data(), data.size());
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Failed to send cut text: ") + e.what());
        }
        disconnect();
    }
}

bool ServerSession::process_message() {
    if (!is_connected() || !ready_) {
        return false;
    }
    
    // Check if data is available (non-blocking)
    if (!connection_->has_data_available(0)) {
        return false;
    }
    
    try {
        // Read message type
        U8 msg_type = connection_->receive_u8();
        
        // Process message based on type
        switch (static_cast<ClientToServerMsg>(msg_type)) {
            case ClientToServerMsg::SetPixelFormat:
                parse_set_pixel_format();
                break;
                
            case ClientToServerMsg::SetEncodings:
                parse_set_encodings();
                break;
                
            case ClientToServerMsg::FramebufferUpdateRequest:
                parse_framebuffer_update_request();
                break;
                
            case ClientToServerMsg::KeyEvent:
                parse_key_event();
                break;
                
            case ClientToServerMsg::PointerEvent:
                parse_pointer_event();
                break;
                
            case ClientToServerMsg::ClientCutText:
                parse_client_cut_text();
                break;
                
            default:
                if (callbacks_.on_error) {
                    callbacks_.on_error("Unknown message type: " + std::to_string(msg_type));
                }
                return false;
        }
        
        return true;
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Error processing message: ") + e.what());
        }
        disconnect();
        return false;
    }
}

void ServerSession::parse_set_pixel_format() {
    // Read padding (3 bytes) and pixel format (16 bytes)
    std::vector<U8> buffer = read_bytes(3 + 16);
    
    // Parse pixel format (skip 3 bytes padding)
    PixelFormat format;
    std::memcpy(&format, &buffer[3], sizeof(PixelFormat));
    
    client_pixel_format_ = format;
    
    if (callbacks_.on_set_pixel_format) {
        callbacks_.on_set_pixel_format(this, format);
    }
}

void ServerSession::parse_set_encodings() {
    // Read padding (1 byte) and number of encodings (2 bytes)
    std::vector<U8> header = read_bytes(3);
    U16 num_encodings;
    std::memcpy(&num_encodings, &header[1], sizeof(U16));
    num_encodings = from_network_u16(num_encodings);
    
    // Read encodings
    std::vector<S32> encodings;
    for (U16 i = 0; i < num_encodings; ++i) {
        std::vector<U8> enc_buffer = read_bytes(4);
        S32 encoding;
        std::memcpy(&encoding, enc_buffer.data(), sizeof(S32));
        encoding = from_network_s32(encoding);
        encodings.push_back(encoding);
    }
    
    client_encodings_ = encodings;
    
    if (callbacks_.on_set_encodings) {
        callbacks_.on_set_encodings(this, encodings);
    }
}

void ServerSession::parse_framebuffer_update_request() {
    // Read incremental flag (1 byte), x (2 bytes), y (2 bytes), width (2 bytes), height (2 bytes)
    std::vector<U8> buffer = read_bytes(9);
    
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
    
    if (callbacks_.on_framebuffer_update_request) {
        callbacks_.on_framebuffer_update_request(this, x, y, width, height, incremental != 0);
    }
}

void ServerSession::parse_key_event() {
    // Read down_flag (1 byte), padding (2 bytes), key (4 bytes)
    std::vector<U8> buffer = read_bytes(7);
    
    U8 down_flag = buffer[0];
    U32 key;
    std::memcpy(&key, &buffer[3], sizeof(U32));
    key = from_network_u32(key);
    
    if (callbacks_.on_key_event) {
        callbacks_.on_key_event(this, key, down_flag != 0);
    }
}

void ServerSession::parse_pointer_event() {
    // Read button_mask (1 byte), x (2 bytes), y (2 bytes)
    std::vector<U8> buffer = read_bytes(5);
    
    U8 button_mask = buffer[0];
    U16 x, y;
    
    std::memcpy(&x, &buffer[1], sizeof(U16));
    std::memcpy(&y, &buffer[3], sizeof(U16));
    
    x = from_network_u16(x);
    y = from_network_u16(y);
    
    if (callbacks_.on_pointer_event) {
        callbacks_.on_pointer_event(this, button_mask, x, y);
    }
}

void ServerSession::parse_client_cut_text() {
    // Read padding (3 bytes) and length (4 bytes)
    std::vector<U8> header = read_bytes(7);
    
    U32 length;
    std::memcpy(&length, &header[3], sizeof(U32));
    length = from_network_u32(length);
    
    // Read text
    std::vector<U8> text_data = read_bytes(length);
    std::string text(reinterpret_cast<const char*>(text_data.data()), length);
    
    if (callbacks_.on_client_cut_text) {
        callbacks_.on_client_cut_text(this, text);
    }
}

std::vector<U8> ServerSession::read_bytes(size_t count) {
    std::vector<U8> buffer(count);
    connection_->receive(buffer.data(), count);
    return buffer;
}

// ===== Server Implementation =====

Server::Server()
    : listen_connection_(create_transport(TransportType::TCP)),
      running_(false)
{
    // Set default values
    server_init_.framebuffer_width = 1024;
    server_init_.framebuffer_height = 768;
    server_init_.pixel_format.bits_per_pixel = 32;
    server_init_.pixel_format.depth = 24;
    server_init_.pixel_format.big_endian_flag = 0;
    server_init_.pixel_format.true_color_flag = 1;
    server_init_.pixel_format.red_max = 255;
    server_init_.pixel_format.green_max = 255;
    server_init_.pixel_format.blue_max = 255;
    server_init_.pixel_format.red_shift = 16;
    server_init_.pixel_format.green_shift = 8;
    server_init_.pixel_format.blue_shift = 0;
    std::memset(server_init_.pixel_format.padding, 0, 3);
    server_init_.name = "RFB Server";
}

Server::~Server() {
    stop();
}

void Server::set_framebuffer_size(U16 width, U16 height) {
    server_init_.framebuffer_width = width;
    server_init_.framebuffer_height = height;
}

void Server::set_pixel_format(const PixelFormat& format) {
    server_init_.pixel_format = format;
}

void Server::set_name(const std::string& name) {
    server_init_.name = name;
}

void Server::set_password(const std::string& password) {
    password_ = password;
}

void Server::set_callbacks(const ServerCallbacks& callbacks) {
    callbacks_ = callbacks;
}

void Server::start(U16 display_number) {
    if (running_) {
        throw std::runtime_error("Server already running");
    }
    
    // Listen on port 5900+N
    U16 port = 5900 + display_number;
    listen_connection_->listen(port);
    running_ = true;
}

void Server::stop() {
    if (running_) {
        // Disconnect all sessions
        for (auto& session : sessions_) {
            if (session) {
                session->disconnect();
            }
        }
        sessions_.clear();
        
        // Close listen socket
        listen_connection_->close();
        running_ = false;
    }
}

bool Server::accept_client() {
    if (!running_) {
        return false;
    }
    
    try {
        // Check if there's a pending connection (non-blocking)
        listen_connection_->set_blocking(false);
        
        auto client_connection = listen_connection_->accept();
        if (!client_connection) {
            return false;
        }
        
        // Create new session
        auto session = std::make_unique<ServerSession>(
            std::move(client_connection),
            server_init_,
            password_,
            callbacks_
        );
        
        // Start handshake
        session->start();
        
        // Add to sessions list
        sessions_.push_back(std::move(session));
        
        return true;
    } catch (const std::exception& e) {
        if (callbacks_.on_error) {
            callbacks_.on_error(std::string("Failed to accept client: ") + e.what());
        }
        return false;
    }
}

void Server::process_messages() {
    if (!running_) {
        return;
    }
    
    // Process messages from all connected clients
    for (auto& session : sessions_) {
        if (session && session->is_connected()) {
            session->process_message();
        }
    }
    
    // Clean up disconnected sessions
    cleanup_sessions();
}

void Server::run_event_loop() {
    while (running_) {
        // Try to accept new clients
        accept_client();
        
        // Process messages from connected clients
        process_messages();
        
        // Small delay to avoid busy waiting
        // In a real implementation, use select/poll/epoll
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void Server::broadcast_framebuffer_update(const FramebufferUpdateMsg& msg) {
    for (auto& session : sessions_) {
        if (session && session->is_connected() && session->is_ready()) {
            session->send_framebuffer_update(msg);
        }
    }
}

void Server::broadcast_bell() {
    for (auto& session : sessions_) {
        if (session && session->is_connected() && session->is_ready()) {
            session->send_bell();
        }
    }
}

void Server::broadcast_cut_text(const std::string& text) {
    for (auto& session : sessions_) {
        if (session && session->is_connected() && session->is_ready()) {
            session->send_cut_text(text);
        }
    }
}

void Server::cleanup_sessions() {
    // Remove disconnected sessions
    auto it = std::remove_if(sessions_.begin(), sessions_.end(),
        [this](const std::unique_ptr<ServerSession>& session) {
            if (!session || !session->is_connected()) {
                if (session && callbacks_.on_client_disconnected) {
                    callbacks_.on_client_disconnected(session.get());
                }
                return true;
            }
            return false;
        });
    
    sessions_.erase(it, sessions_.end());
}

}
