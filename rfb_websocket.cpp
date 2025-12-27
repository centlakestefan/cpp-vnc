#include "rfb_websocket.hpp"
#include <cerrno>
#include <cstring>
#include <random>
#include <sstream>
#include <iomanip>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")

    // Windows socket compatibility
    #define SHUT_RDWR SD_BOTH
    #define poll WSAPoll
    typedef int socklen_t;

    // Windows uses different error codes
    inline int get_socket_error() { return WSAGetLastError(); }
    inline bool is_eintr() { return WSAGetLastError() == WSAEINTR; }
    inline bool is_ewouldblock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
    inline const char* get_error_string() {
        static thread_local char buf[256];
        FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                      nullptr, WSAGetLastError(), 0, buf, sizeof(buf), nullptr);
        return buf;
    }

    // Winsock initialization
    struct WinsockInit {
        WinsockInit() {
            WSADATA wsa_data;
            WSAStartup(MAKEWORD(2, 2), &wsa_data);
        }
        ~WinsockInit() {
            WSACleanup();
        }
    };
    static WinsockInit winsock_init;

#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <poll.h>

    inline int get_socket_error() { return errno; }
    inline bool is_eintr() { return errno == EINTR; }
    inline bool is_ewouldblock() { return errno == EAGAIN || errno == EWOULDBLOCK; }
    inline const char* get_error_string() { return strerror(errno); }

    inline void closesocket(int fd) { ::close(fd); }
#endif

// OpenSSL for SHA-1 hashing (WebSocket handshake)
#include <openssl/sha.h>
#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/buffer.h>

namespace rfb {

// Base64 encoding helper
static std::string base64_encode(const U8* data, size_t size) {
    BIO* bio = BIO_new(BIO_s_mem());
    BIO* b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    bio = BIO_push(b64, bio);
    
    BIO_write(bio, data, static_cast<int>(size));
    BIO_flush(bio);
    
    BUF_MEM* buffer_ptr;
    BIO_get_mem_ptr(bio, &buffer_ptr);
    
    std::string result(buffer_ptr->data, buffer_ptr->length);
    BIO_free_all(bio);
    
    return result;
}

WebSocketTransport::WebSocketTransport()
    : socket_fd_(INVALID_SOCKET_FD), 
      state_(WebSocketState::Disconnected), 
      blocking_(true), 
      peer_addr_(""),
      host_(""),
      port_(0),
      path_("/"),
      receive_buffer_pos_(0),
      server_mode_(false) {
}

WebSocketTransport::WebSocketTransport(socket_t fd, const std::string& peer_addr)
    : socket_fd_(fd), 
      state_(WebSocketState::Connected), 
      blocking_(true), 
      peer_addr_(peer_addr),
      host_(""),
      port_(0),
      path_("/"),
      receive_buffer_pos_(0),
      server_mode_(true) {
}

WebSocketTransport::~WebSocketTransport() {
    close();
}

WebSocketTransport::WebSocketTransport(WebSocketTransport&& other) noexcept
    : socket_fd_(other.socket_fd_),
      state_(other.state_),
      blocking_(other.blocking_),
      peer_addr_(std::move(other.peer_addr_)),
      host_(std::move(other.host_)),
      port_(other.port_),
      path_(std::move(other.path_)),
      receive_buffer_(std::move(other.receive_buffer_)),
      receive_buffer_pos_(other.receive_buffer_pos_),
      server_mode_(other.server_mode_) {
    other.socket_fd_ = INVALID_SOCKET_FD;
    other.state_ = WebSocketState::Disconnected;
    other.port_ = 0;
    other.receive_buffer_pos_ = 0;
}

WebSocketTransport& WebSocketTransport::operator=(WebSocketTransport&& other) noexcept {
    if (this != &other) {
        close();
        socket_fd_ = other.socket_fd_;
        state_ = other.state_;
        blocking_ = other.blocking_;
        peer_addr_ = std::move(other.peer_addr_);
        host_ = std::move(other.host_);
        port_ = other.port_;
        path_ = std::move(other.path_);
        receive_buffer_ = std::move(other.receive_buffer_);
        receive_buffer_pos_ = other.receive_buffer_pos_;
        server_mode_ = other.server_mode_;

        other.socket_fd_ = INVALID_SOCKET_FD;
        other.state_ = WebSocketState::Disconnected;
        other.port_ = 0;
        other.receive_buffer_pos_ = 0;
    }
    return *this;
}

void WebSocketTransport::connect(const std::string& host, U16 port) {
    if (state_ != WebSocketState::Disconnected) {
        throw WebSocketException("Connection already established");
    }

    // Check if host contains a URL or just a hostname
    if (host.find("://") != std::string::npos || host.find('/') != std::string::npos) {
        // Parse as URL
        parse_url(host, host_, port_, path_);
        // If port parameter is not default (not 0), override parsed port
        if (port != 0) {
            port_ = port;
        }
    } else {
        // Treat as hostname
        host_ = host;
        port_ = port;
        path_ = "/";
    }
    
    server_mode_ = false;
    state_ = WebSocketState::Connecting;

    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ == INVALID_SOCKET_FD) {
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to create socket: " + std::string(get_error_string()));
    }

    // Disable Nagle's algorithm for low latency
    set_socket_option(IPPROTO_TCP, TCP_NODELAY, 1);

    // Resolve hostname
    struct addrinfo hints{}, *result = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    std::string port_str = std::to_string(port_);
    int status = getaddrinfo(host_.c_str(), port_str.c_str(), &hints, &result);
    if (status != 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to resolve host: " + std::string(gai_strerror(status)));
    }

    // Connect to server
    status = ::connect(socket_fd_, result->ai_addr, static_cast<int>(result->ai_addrlen));

    // Save peer address
    struct sockaddr_in* addr_in = reinterpret_cast<struct sockaddr_in*>(result->ai_addr);
    char addr_buf[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr_in->sin_addr, addr_buf, sizeof(addr_buf));
    peer_addr_ = std::string(addr_buf) + ":" + std::to_string(ntohs(addr_in->sin_port));

    freeaddrinfo(result);

    if (status < 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to connect: " + std::string(get_error_string()));
    }

    // Perform WebSocket handshake
    state_ = WebSocketState::Handshaking;
    try {
        perform_client_handshake();
        state_ = WebSocketState::Connected;
    } catch (...) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = WebSocketState::Error;
        throw;
    }
}

void WebSocketTransport::listen(U16 port, int backlog) {
    if (state_ != WebSocketState::Disconnected) {
        throw WebSocketException("Connection already established");
    }

    port_ = port;
    server_mode_ = true;

    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ == INVALID_SOCKET_FD) {
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to create socket: " + std::string(get_error_string()));
    }

    // Allow address reuse
    set_socket_option(SOL_SOCKET, SO_REUSEADDR, 1);

    // Bind to port
    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(socket_fd_, reinterpret_cast<struct sockaddr*>(&server_addr), sizeof(server_addr)) < 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to bind to port: " + std::string(get_error_string()));
    }

    // Listen for connections
    if (::listen(socket_fd_, backlog) < 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = WebSocketState::Error;
        throw WebSocketException("Failed to listen: " + std::string(get_error_string()));
    }

    state_ = WebSocketState::Connected;
}

std::unique_ptr<Transport> WebSocketTransport::accept() {
    throw_if_not_connected();

    struct sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);

    socket_t client_fd = ::accept(socket_fd_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);
    if (client_fd == INVALID_SOCKET_FD) {
        throw WebSocketException("Failed to accept connection: " + std::string(get_error_string()));
    }

    // Disable Nagle's algorithm for low latency
    int flag = 1;
#ifdef _WIN32
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&flag), sizeof(flag));
#else
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
#endif

    char addr_buf[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, addr_buf, sizeof(addr_buf));
    std::string peer_addr = std::string(addr_buf) + ":" +
                           std::to_string(ntohs(client_addr.sin_port));

    auto client = std::unique_ptr<Transport>(new WebSocketTransport(client_fd, peer_addr));
    
    // Need to perform WebSocket handshake for accepted client
    WebSocketTransport* ws_client = static_cast<WebSocketTransport*>(client.get());
    ws_client->state_ = WebSocketState::Handshaking;
    try {
        ws_client->perform_server_handshake();
        ws_client->state_ = WebSocketState::Connected;
    } catch (...) {
        ws_client->close();
        throw;
    }
    
    return client;
}

void WebSocketTransport::close() {
    if (socket_fd_ != INVALID_SOCKET_FD) {
        // Send close frame if connected
        if (state_ == WebSocketState::Connected) {
            try {
                send_frame(WebSocketOpcode::Close, nullptr, 0);
            } catch (...) {
                // Ignore errors during close
            }
        }
        
        // Graceful shutdown
        shutdown(socket_fd_, SHUT_RDWR);

        // Close the socket
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
    }
    state_ = WebSocketState::Disconnected;
    peer_addr_.clear();
    receive_buffer_.clear();
    receive_buffer_pos_ = 0;
}

std::string WebSocketTransport::peer_address() const {
    return peer_addr_;
}

void WebSocketTransport::set_blocking(bool blocking) {
    throw_if_not_connected();

#ifdef _WIN32
    u_long mode = blocking ? 0 : 1;
    if (ioctlsocket(socket_fd_, FIONBIO, &mode) != 0) {
        throw WebSocketException("Failed to set socket blocking mode: " + std::string(get_error_string()));
    }
#else
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    if (flags < 0) {
        throw WebSocketException("Failed to get socket flags: " + std::string(get_error_string()));
    }

    if (blocking) {
        flags &= ~O_NONBLOCK;
    } else {
        flags |= O_NONBLOCK;
    }

    if (fcntl(socket_fd_, F_SETFL, flags) < 0) {
        throw WebSocketException("Failed to set socket flags: " + std::string(get_error_string()));
    }
#endif

    blocking_ = blocking;
}

void WebSocketTransport::send(const Buffer& buffer) {
    send(buffer.raw_data(), buffer.size());
}

void WebSocketTransport::send(const U8* data, size_t size) {
    throw_if_not_connected();
    send_frame(WebSocketOpcode::Binary, data, size);
}

void WebSocketTransport::send_u8(U8 value) {
    Buffer buf;
    buf.write_u8(value);
    send(buf);
}

void WebSocketTransport::send_u16(U16 value) {
    Buffer buf;
    buf.write_u16(value);
    send(buf);
}

void WebSocketTransport::send_u32(U32 value) {
    Buffer buf;
    buf.write_u32(value);
    send(buf);
}

void WebSocketTransport::send_s32(S32 value) {
    Buffer buf;
    buf.write_s32(value);
    send(buf);
}

void WebSocketTransport::receive(Buffer& buffer, size_t size) {
    buffer.resize(size);
    receive(buffer.raw_data(), size);
}

void WebSocketTransport::receive(U8* data, size_t size) {
    throw_if_not_connected();

    size_t total_received = 0;
    
    while (total_received < size) {
        // First, try to use data from receive buffer
        if (receive_buffer_pos_ < receive_buffer_.size()) {
            size_t available = receive_buffer_.size() - receive_buffer_pos_;
            size_t to_copy = std::min(available, size - total_received);
            std::memcpy(data + total_received, receive_buffer_.data() + receive_buffer_pos_, to_copy);
            receive_buffer_pos_ += to_copy;
            total_received += to_copy;
            
            // Clear buffer if we've consumed all data
            if (receive_buffer_pos_ >= receive_buffer_.size()) {
                receive_buffer_.clear();
                receive_buffer_pos_ = 0;
            }
        }
        
        // If we still need more data, receive a frame
        if (total_received < size) {
            std::vector<U8> frame_data;
            WebSocketOpcode opcode;
            
            if (!receive_frame(frame_data, opcode)) {
                state_ = WebSocketState::Disconnected;
                throw WebSocketException("Connection closed by peer");
            }
            
            // Handle control frames
            if (opcode == WebSocketOpcode::Close) {
                state_ = WebSocketState::Disconnected;
                throw WebSocketException("Connection closed by peer");
            } else if (opcode == WebSocketOpcode::Ping) {
                // Respond with pong
                send_frame(WebSocketOpcode::Pong, frame_data.data(), frame_data.size());
                continue;
            } else if (opcode == WebSocketOpcode::Pong) {
                // Ignore pong frames
                continue;
            }
            
            // Add received data to buffer
            receive_buffer_.insert(receive_buffer_.end(), frame_data.begin(), frame_data.end());
            receive_buffer_pos_ = 0;
        }
    }
}

U8 WebSocketTransport::receive_u8() {
    Buffer buf;
    receive(buf, sizeof(U8));
    buf.reset();
    return buf.read_u8();
}

U16 WebSocketTransport::receive_u16() {
    Buffer buf;
    receive(buf, sizeof(U16));
    buf.reset();
    return buf.read_u16();
}

U32 WebSocketTransport::receive_u32() {
    Buffer buf;
    receive(buf, sizeof(U32));
    buf.reset();
    return buf.read_u32();
}

S32 WebSocketTransport::receive_s32() {
    Buffer buf;
    receive(buf, sizeof(S32));
    buf.reset();
    return buf.read_s32();
}

bool WebSocketTransport::has_data_available(int timeout_ms) const {
    if (!is_connected()) {
        return false;
    }
    
    // Check if we have buffered data
    if (receive_buffer_pos_ < receive_buffer_.size()) {
        return true;
    }

    return socket_has_data(timeout_ms);
}

void WebSocketTransport::throw_if_not_connected() const {
    if (state_ != WebSocketState::Connected) {
        throw WebSocketException("Socket is not connected");
    }
}

void WebSocketTransport::set_socket_option(int level, int optname, int value) {
#ifdef _WIN32
    if (setsockopt(socket_fd_, level, optname, reinterpret_cast<const char*>(&value), sizeof(value)) < 0) {
        throw WebSocketException("Failed to set socket option: " + std::string(get_error_string()));
    }
#else
    if (setsockopt(socket_fd_, level, optname, &value, sizeof(value)) < 0) {
        throw WebSocketException("Failed to set socket option: " + std::string(get_error_string()));
    }
#endif
}

std::string WebSocketTransport::generate_websocket_key() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);
    
    U8 key_bytes[16];
    for (int i = 0; i < 16; i++) {
        key_bytes[i] = static_cast<U8>(dis(gen));
    }
    
    return base64_encode(key_bytes, 16);
}

std::string WebSocketTransport::compute_websocket_accept(const std::string& key) {
    const std::string magic = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string concat = key + magic;
    
    U8 hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const U8*>(concat.c_str()), concat.length(), hash);
    
    return base64_encode(hash, SHA_DIGEST_LENGTH);
}

void WebSocketTransport::parse_url(const std::string& url, std::string& host, U16& port, std::string& path) {
    // Parse URL in format: [ws://|wss://]host[:port][/path]
    size_t pos = 0;
    
    // Skip protocol if present
    size_t protocol_end = url.find("://");
    if (protocol_end != std::string::npos) {
        std::string protocol = url.substr(0, protocol_end);
        pos = protocol_end + 3;
        
        // Set default port based on protocol
        if (protocol == "ws") {
            port = 80;
        } else if (protocol == "wss") {
            port = 443;
        } else {
            port = 80; // default
        }
    } else {
        port = 80; // default port
    }
    
    // Find path separator
    size_t path_start = url.find('/', pos);
    std::string host_port;
    
    if (path_start != std::string::npos) {
        host_port = url.substr(pos, path_start - pos);
        path = url.substr(path_start);
    } else {
        host_port = url.substr(pos);
        path = "/";
    }
    
    // Parse host and port
    size_t port_sep = host_port.find(':');
    if (port_sep != std::string::npos) {
        host = host_port.substr(0, port_sep);
        std::string port_str = host_port.substr(port_sep + 1);
        try {
            int port_val = std::stoi(port_str);
            if (port_val > 0 && port_val <= 65535) {
                port = static_cast<U16>(port_val);
            }
        } catch (...) {
            throw WebSocketException("Invalid port number in URL");
        }
    } else {
        host = host_port;
    }
    
    if (host.empty()) {
        throw WebSocketException("Invalid URL: empty host");
    }
}

void WebSocketTransport::perform_client_handshake() {
    // Generate WebSocket key
    std::string ws_key = generate_websocket_key();
    
    // Build HTTP upgrade request
    std::ostringstream request;
    request << "GET " << path_ << " HTTP/1.1\r\n";
    request << "Host: " << host_ << ":" << port_ << "\r\n";
    request << "Upgrade: websocket\r\n";
    request << "Connection: Upgrade\r\n";
    request << "Sec-WebSocket-Key: " << ws_key << "\r\n";
    request << "Sec-WebSocket-Version: 13\r\n";
    request << "\r\n";
    
    std::string request_str = request.str();
    socket_send(reinterpret_cast<const U8*>(request_str.c_str()), request_str.length());
    
    // Read response (up to 4KB)
    std::vector<U8> response_buf(4096);
    size_t response_size = 0;
    
    // Read until we see \r\n\r\n
    bool headers_complete = false;
    while (!headers_complete && response_size < response_buf.size()) {
        U8 byte;
        socket_receive(&byte, 1);
        response_buf[response_size++] = byte;
        
        if (response_size >= 4) {
            if (response_buf[response_size-4] == '\r' &&
                response_buf[response_size-3] == '\n' &&
                response_buf[response_size-2] == '\r' &&
                response_buf[response_size-1] == '\n') {
                headers_complete = true;
            }
        }
    }
    
    if (!headers_complete) {
        throw WebSocketException("Failed to receive complete HTTP response");
    }
    
    // Parse response
    std::string response(reinterpret_cast<char*>(response_buf.data()), response_size);
    
    // Check for HTTP 101 Switching Protocols
    if (response.find("HTTP/1.1 101") == std::string::npos &&
        response.find("HTTP/1.0 101") == std::string::npos) {
        throw WebSocketException("Server did not accept WebSocket upgrade");
    }
    
    // Verify Sec-WebSocket-Accept
    std::string expected_accept = compute_websocket_accept(ws_key);
    std::string accept_header = "Sec-WebSocket-Accept: " + expected_accept;
    
    if (response.find(accept_header) == std::string::npos) {
        throw WebSocketException("Invalid Sec-WebSocket-Accept header");
    }
}

void WebSocketTransport::perform_server_handshake() {
    // Read HTTP request (up to 4KB)
    std::vector<U8> request_buf(4096);
    size_t request_size = 0;
    
    // Read until we see \r\n\r\n
    bool headers_complete = false;
    while (!headers_complete && request_size < request_buf.size()) {
        U8 byte;
        socket_receive(&byte, 1);
        request_buf[request_size++] = byte;
        
        if (request_size >= 4) {
            if (request_buf[request_size-4] == '\r' &&
                request_buf[request_size-3] == '\n' &&
                request_buf[request_size-2] == '\r' &&
                request_buf[request_size-1] == '\n') {
                headers_complete = true;
            }
        }
    }
    
    if (!headers_complete) {
        throw WebSocketException("Failed to receive complete HTTP request");
    }
    
    // Parse request
    std::string request(reinterpret_cast<char*>(request_buf.data()), request_size);
    
    // Find Sec-WebSocket-Key
    size_t key_pos = request.find("Sec-WebSocket-Key:");
    if (key_pos == std::string::npos) {
        throw WebSocketException("Missing Sec-WebSocket-Key header");
    }
    
    key_pos += 18; // Length of "Sec-WebSocket-Key:"
    while (key_pos < request.length() && (request[key_pos] == ' ' || request[key_pos] == '\t')) {
        key_pos++;
    }
    
    size_t key_end = request.find('\r', key_pos);
    if (key_end == std::string::npos) {
        throw WebSocketException("Invalid Sec-WebSocket-Key header");
    }
    
    std::string ws_key = request.substr(key_pos, key_end - key_pos);
    std::string accept_key = compute_websocket_accept(ws_key);
    
    // Build HTTP upgrade response
    std::ostringstream response;
    response << "HTTP/1.1 101 Switching Protocols\r\n";
    response << "Upgrade: websocket\r\n";
    response << "Connection: Upgrade\r\n";
    response << "Sec-WebSocket-Accept: " << accept_key << "\r\n";
    response << "\r\n";
    
    std::string response_str = response.str();
    socket_send(reinterpret_cast<const U8*>(response_str.c_str()), response_str.length());
}

void WebSocketTransport::send_frame(WebSocketOpcode opcode, const U8* data, size_t size) {
    std::vector<U8> frame;
    
    // First byte: FIN bit + opcode
    U8 first_byte = 0x80 | static_cast<U8>(opcode);
    frame.push_back(first_byte);
    
    // Second byte: MASK bit + payload length
    bool mask = !server_mode_; // Clients must mask, servers must not
    U8 second_byte = mask ? 0x80 : 0x00;
    
    if (size < 126) {
        second_byte |= static_cast<U8>(size);
        frame.push_back(second_byte);
    } else if (size < 65536) {
        second_byte |= 126;
        frame.push_back(second_byte);
        frame.push_back(static_cast<U8>((size >> 8) & 0xFF));
        frame.push_back(static_cast<U8>(size & 0xFF));
    } else {
        second_byte |= 127;
        frame.push_back(second_byte);
        for (int i = 7; i >= 0; i--) {
            frame.push_back(static_cast<U8>((size >> (i * 8)) & 0xFF));
        }
    }
    
    // Masking key (if client)
    U8 masking_key[4] = {0};
    if (mask) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 255);
        for (int i = 0; i < 4; i++) {
            masking_key[i] = static_cast<U8>(dis(gen));
            frame.push_back(masking_key[i]);
        }
    }
    
    // Payload data (masked if client)
    for (size_t i = 0; i < size; i++) {
        U8 byte = data[i];
        if (mask) {
            byte ^= masking_key[i % 4];
        }
        frame.push_back(byte);
    }
    
    socket_send(frame.data(), frame.size());
}

bool WebSocketTransport::receive_frame(std::vector<U8>& frame_data, WebSocketOpcode& opcode) {
    frame_data.clear();
    
    // Read first two bytes
    U8 header[2];
    socket_receive(header, 2);
    
    // Parse first byte
    bool fin = (header[0] & 0x80) != 0;
    opcode = static_cast<WebSocketOpcode>(header[0] & 0x0F);
    
    // Parse second byte
    bool mask = (header[1] & 0x80) != 0;
    U64 payload_len = header[1] & 0x7F;
    
    // Read extended payload length if needed
    if (payload_len == 126) {
        U8 len_bytes[2];
        socket_receive(len_bytes, 2);
        payload_len = (static_cast<U64>(len_bytes[0]) << 8) | len_bytes[1];
    } else if (payload_len == 127) {
        U8 len_bytes[8];
        socket_receive(len_bytes, 8);
        payload_len = 0;
        for (int i = 0; i < 8; i++) {
            payload_len = (payload_len << 8) | len_bytes[i];
        }
    }
    
    // Read masking key if present
    U8 masking_key[4] = {0};
    if (mask) {
        socket_receive(masking_key, 4);
    }
    
    // Read payload data
    if (payload_len > 0) {
        frame_data.resize(static_cast<size_t>(payload_len));
        socket_receive(frame_data.data(), static_cast<size_t>(payload_len));
        
        // Unmask if needed
        if (mask) {
            for (size_t i = 0; i < frame_data.size(); i++) {
                frame_data[i] ^= masking_key[i % 4];
            }
        }
    }
    
    return fin;
}

void WebSocketTransport::socket_send(const U8* data, size_t size) {
    size_t total_sent = 0;
    while (total_sent < size) {
#ifdef _WIN32
        int sent = ::send(socket_fd_, reinterpret_cast<const char*>(data + total_sent),
                         static_cast<int>(size - total_sent), 0);
#else
        ssize_t sent = ::send(socket_fd_, data + total_sent, size - total_sent, 0);
#endif
        if (sent < 0) {
            if (is_eintr()) {
                continue;
            }
            if (is_ewouldblock()) {
                if (!blocking_) {
                    throw WebSocketException("Would block on non-blocking socket");
                }
                continue;
            }
            state_ = WebSocketState::Error;
            throw WebSocketException("Failed to send data: " + std::string(get_error_string()));
        }
        total_sent += sent;
    }
}

void WebSocketTransport::socket_receive(U8* data, size_t size) {
    size_t total_received = 0;
    while (total_received < size) {
#ifdef _WIN32
        int received = ::recv(socket_fd_, reinterpret_cast<char*>(data + total_received),
                             static_cast<int>(size - total_received), 0);
#else
        ssize_t received = ::recv(socket_fd_, data + total_received, size - total_received, 0);
#endif
        if (received < 0) {
            if (is_eintr()) {
                continue;
            }
            if (is_ewouldblock()) {
                if (!blocking_) {
                    throw WebSocketException("Would block on non-blocking socket");
                }
                continue;
            }
            state_ = WebSocketState::Error;
            throw WebSocketException("Failed to receive data: " + std::string(get_error_string()));
        }
        if (received == 0) {
            state_ = WebSocketState::Disconnected;
            throw WebSocketException("Connection closed by peer");
        }
        total_received += received;
    }
}

bool WebSocketTransport::socket_has_data(int timeout_ms) const {
    struct pollfd pfd{};
    pfd.fd = socket_fd_;
    pfd.events = POLLIN;

    int result = poll(&pfd, 1, timeout_ms);
    if (result < 0) {
        if (is_eintr()) {
            return false;
        }
        throw WebSocketException("Failed to poll socket: " + std::string(get_error_string()));
    }

    return result > 0 && (pfd.revents & POLLIN);
}

}
