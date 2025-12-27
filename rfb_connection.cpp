#include "rfb_connection.hpp"
#include <cerrno>
#include <cstring>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")

    // Windows socket compatibility
    #define SHUT_RDWR SD_BOTH
    #define poll WSAPoll
    // Note: POLLIN is already defined in winsock2.h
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

namespace rfb {

TCPTransport::TCPTransport()
    : socket_fd_(INVALID_SOCKET_FD), state_(ConnectionState::Disconnected), blocking_(true), peer_addr_("") {
}

TCPTransport::TCPTransport(socket_t fd, const std::string& peer_addr)
    : socket_fd_(fd), state_(ConnectionState::Connected), blocking_(true), peer_addr_(peer_addr) {
}

TCPTransport::~TCPTransport() {
    close();
}

TCPTransport::TCPTransport(TCPTransport&& other) noexcept
    : socket_fd_(other.socket_fd_),
      state_(other.state_),
      blocking_(other.blocking_),
      peer_addr_(std::move(other.peer_addr_)) {
    other.socket_fd_ = INVALID_SOCKET_FD;
    other.state_ = ConnectionState::Disconnected;
}

TCPTransport& TCPTransport::operator=(TCPTransport&& other) noexcept {
    if (this != &other) {
        close();
        socket_fd_ = other.socket_fd_;
        state_ = other.state_;
        blocking_ = other.blocking_;
        peer_addr_ = std::move(other.peer_addr_);

        other.socket_fd_ = INVALID_SOCKET_FD;
        other.state_ = ConnectionState::Disconnected;
    }
    return *this;
}

void TCPTransport::connect(const std::string& host, U16 port) {
    if (state_ != ConnectionState::Disconnected) {
        throw ConnectionException("Connection already established");
    }

    state_ = ConnectionState::Connecting;

    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ == INVALID_SOCKET_FD) {
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to create socket: " + std::string(get_error_string()));
    }

    // Disable Nagle's algorithm for low latency
    set_socket_option(IPPROTO_TCP, TCP_NODELAY, 1);

    // Resolve hostname
    struct addrinfo hints{}, *result = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    std::string port_str = std::to_string(port);
    int status = getaddrinfo(host.c_str(), port_str.c_str(), &hints, &result);
    if (status != 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to resolve host: " + std::string(gai_strerror(status)));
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
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to connect: " + std::string(get_error_string()));
    }

    state_ = ConnectionState::Connected;
}

void TCPTransport::listen(U16 port, int backlog) {
    if (state_ != ConnectionState::Disconnected) {
        throw ConnectionException("Connection already established");
    }

    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ == INVALID_SOCKET_FD) {
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to create socket: " + std::string(get_error_string()));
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
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to bind to port: " + std::string(get_error_string()));
    }

    // Listen for connections
    if (::listen(socket_fd_, backlog) < 0) {
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to listen: " + std::string(get_error_string()));
    }

    state_ = ConnectionState::Connected;
}

std::unique_ptr<Transport> TCPTransport::accept() {
    throw_if_not_connected();

    struct sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);

    socket_t client_fd = ::accept(socket_fd_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);
    if (client_fd == INVALID_SOCKET_FD) {
        throw ConnectionException("Failed to accept connection: " + std::string(get_error_string()));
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

    return std::unique_ptr<Transport>(new TCPTransport(client_fd, peer_addr));
}

void TCPTransport::close() {
    if (socket_fd_ != INVALID_SOCKET_FD) {
        // Graceful shutdown: signal we're done sending/receiving
        // This allows the other side to finish processing and close cleanly
        shutdown(socket_fd_, SHUT_RDWR);

        // Close the socket
        closesocket(socket_fd_);
        socket_fd_ = INVALID_SOCKET_FD;
    }
    state_ = ConnectionState::Disconnected;
    peer_addr_.clear();
}

std::string TCPTransport::peer_address() const {
    return peer_addr_;
}

void TCPTransport::set_blocking(bool blocking) {
    throw_if_not_connected();

#ifdef _WIN32
    u_long mode = blocking ? 0 : 1;
    if (ioctlsocket(socket_fd_, FIONBIO, &mode) != 0) {
        throw ConnectionException("Failed to set socket blocking mode: " + std::string(get_error_string()));
    }
#else
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    if (flags < 0) {
        throw ConnectionException("Failed to get socket flags: " + std::string(get_error_string()));
    }

    if (blocking) {
        flags &= ~O_NONBLOCK;
    } else {
        flags |= O_NONBLOCK;
    }

    if (fcntl(socket_fd_, F_SETFL, flags) < 0) {
        throw ConnectionException("Failed to set socket flags: " + std::string(get_error_string()));
    }
#endif

    blocking_ = blocking;
}

void TCPTransport::send(const Buffer& buffer) {
    send(buffer.raw_data(), buffer.size());
}

void TCPTransport::send(const U8* data, size_t size) {
    throw_if_not_connected();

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
                continue; // Interrupted, retry
            }
            if (is_ewouldblock()) {
                if (!blocking_) {
                    throw ConnectionException("Would block on non-blocking socket");
                }
                continue; // Should not happen in blocking mode, but retry anyway
            }
            state_ = ConnectionState::Error;
            throw ConnectionException("Failed to send data: " + std::string(get_error_string()));
        }
        total_sent += sent;
    }
}

void TCPTransport::send_u8(U8 value) {
    Buffer buf;
    buf.write_u8(value);
    send(buf);
}

void TCPTransport::send_u16(U16 value) {
    Buffer buf;
    buf.write_u16(value);
    send(buf);
}

void TCPTransport::send_u32(U32 value) {
    Buffer buf;
    buf.write_u32(value);
    send(buf);
}

void TCPTransport::send_s32(S32 value) {
    Buffer buf;
    buf.write_s32(value);
    send(buf);
}

void TCPTransport::receive(Buffer& buffer, size_t size) {
    buffer.resize(size);
    receive(buffer.raw_data(), size);
}

void TCPTransport::receive(U8* data, size_t size) {
    throw_if_not_connected();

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
                continue; // Interrupted, retry
            }
            if (is_ewouldblock()) {
                if (!blocking_) {
                    throw ConnectionException("Would block on non-blocking socket");
                }
                continue; // Should not happen in blocking mode, but retry anyway
            }
            state_ = ConnectionState::Error;
            throw ConnectionException("Failed to receive data: " + std::string(get_error_string()));
        }
        if (received == 0) {
            state_ = ConnectionState::Disconnected;
            throw ConnectionException("Connection closed by peer");
        }
        total_received += received;
    }
}

U8 TCPTransport::receive_u8() {
    Buffer buf;
    receive(buf, sizeof(U8));
    buf.reset();
    return buf.read_u8();
}

U16 TCPTransport::receive_u16() {
    Buffer buf;
    receive(buf, sizeof(U16));
    buf.reset();
    return buf.read_u16();
}

U32 TCPTransport::receive_u32() {
    Buffer buf;
    receive(buf, sizeof(U32));
    buf.reset();
    return buf.read_u32();
}

S32 TCPTransport::receive_s32() {
    Buffer buf;
    receive(buf, sizeof(S32));
    buf.reset();
    return buf.read_s32();
}

bool TCPTransport::has_data_available(int timeout_ms) const {
    if (!is_connected()) {
        return false;
    }

    struct pollfd pfd{};
    pfd.fd = socket_fd_;
    pfd.events = POLLIN;

    int result = poll(&pfd, 1, timeout_ms);
    if (result < 0) {
        if (is_eintr()) {
            return false; // Interrupted, no data
        }
        throw ConnectionException("Failed to poll socket: " + std::string(get_error_string()));
    }

    return result > 0 && (pfd.revents & POLLIN);
}

void TCPTransport::throw_if_not_connected() const {
    if (state_ != ConnectionState::Connected) {
        throw ConnectionException("Socket is not connected");
    }
}

void TCPTransport::set_socket_option(int level, int optname, int value) {
#ifdef _WIN32
    if (setsockopt(socket_fd_, level, optname, reinterpret_cast<const char*>(&value), sizeof(value)) < 0) {
        throw ConnectionException("Failed to set socket option: " + std::string(get_error_string()));
    }
#else
    if (setsockopt(socket_fd_, level, optname, &value, sizeof(value)) < 0) {
        throw ConnectionException("Failed to set socket option: " + std::string(get_error_string()));
    }
#endif
}

}
