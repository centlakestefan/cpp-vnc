#include "rfb_connection.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <cerrno>
#include <cstring>

namespace rfb {

Connection::Connection()
    : socket_fd_(-1), state_(ConnectionState::Disconnected), blocking_(true), peer_addr_("") {
}

Connection::Connection(int fd, const std::string& peer_addr)
    : socket_fd_(fd), state_(ConnectionState::Connected), blocking_(true), peer_addr_(peer_addr) {
}

Connection::~Connection() {
    close();
}

Connection::Connection(Connection&& other) noexcept
    : socket_fd_(other.socket_fd_),
      state_(other.state_),
      blocking_(other.blocking_),
      peer_addr_(std::move(other.peer_addr_)) {
    other.socket_fd_ = -1;
    other.state_ = ConnectionState::Disconnected;
}

Connection& Connection::operator=(Connection&& other) noexcept {
    if (this != &other) {
        close();
        socket_fd_ = other.socket_fd_;
        state_ = other.state_;
        blocking_ = other.blocking_;
        peer_addr_ = std::move(other.peer_addr_);
        
        other.socket_fd_ = -1;
        other.state_ = ConnectionState::Disconnected;
    }
    return *this;
}

void Connection::connect(const std::string& host, U16 port) {
    if (state_ != ConnectionState::Disconnected) {
        throw ConnectionException("Connection already established");
    }
    
    state_ = ConnectionState::Connecting;
    
    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ < 0) {
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to create socket: " + std::string(strerror(errno)));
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
        ::close(socket_fd_);
        socket_fd_ = -1;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to resolve host: " + std::string(gai_strerror(status)));
    }
    
    // Connect to server
    status = ::connect(socket_fd_, result->ai_addr, result->ai_addrlen);
    
    // Save peer address
    struct sockaddr_in* addr_in = reinterpret_cast<struct sockaddr_in*>(result->ai_addr);
    peer_addr_ = std::string(inet_ntoa(addr_in->sin_addr)) + ":" + std::to_string(ntohs(addr_in->sin_port));
    
    freeaddrinfo(result);
    
    if (status < 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to connect: " + std::string(strerror(errno)));
    }
    
    state_ = ConnectionState::Connected;
}

void Connection::listen(U16 port, int backlog) {
    if (state_ != ConnectionState::Disconnected) {
        throw ConnectionException("Connection already established");
    }
    
    // Create socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ < 0) {
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to create socket: " + std::string(strerror(errno)));
    }
    
    // Allow address reuse
    set_socket_option(SOL_SOCKET, SO_REUSEADDR, 1);
    
    // Bind to port
    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(socket_fd_, reinterpret_cast<struct sockaddr*>(&server_addr), sizeof(server_addr)) < 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to bind to port: " + std::string(strerror(errno)));
    }
    
    // Listen for connections
    if (::listen(socket_fd_, backlog) < 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
        state_ = ConnectionState::Error;
        throw ConnectionException("Failed to listen: " + std::string(strerror(errno)));
    }
    
    state_ = ConnectionState::Connected;
}

std::unique_ptr<Connection> Connection::accept() {
    throw_if_not_connected();
    
    struct sockaddr_in client_addr{};
    socklen_t client_len = sizeof(client_addr);
    
    int client_fd = ::accept(socket_fd_, reinterpret_cast<struct sockaddr*>(&client_addr), &client_len);
    if (client_fd < 0) {
        throw ConnectionException("Failed to accept connection: " + std::string(strerror(errno)));
    }
    
    // Disable Nagle's algorithm for low latency
    int flag = 1;
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));
    
    std::string peer_addr = std::string(inet_ntoa(client_addr.sin_addr)) + ":" + 
                           std::to_string(ntohs(client_addr.sin_port));
    
    return std::unique_ptr<Connection>(new Connection(client_fd, peer_addr));
}

void Connection::close() {
    if (socket_fd_ >= 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
    }
    state_ = ConnectionState::Disconnected;
    peer_addr_.clear();
}

std::string Connection::peer_address() const {
    return peer_addr_;
}

void Connection::set_blocking(bool blocking) {
    throw_if_not_connected();
    
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    if (flags < 0) {
        throw ConnectionException("Failed to get socket flags: " + std::string(strerror(errno)));
    }
    
    if (blocking) {
        flags &= ~O_NONBLOCK;
    } else {
        flags |= O_NONBLOCK;
    }
    
    if (fcntl(socket_fd_, F_SETFL, flags) < 0) {
        throw ConnectionException("Failed to set socket flags: " + std::string(strerror(errno)));
    }
    
    blocking_ = blocking;
}

void Connection::send(const Buffer& buffer) {
    send(buffer.raw_data(), buffer.size());
}

void Connection::send(const U8* data, size_t size) {
    throw_if_not_connected();
    
    size_t total_sent = 0;
    while (total_sent < size) {
        ssize_t sent = ::send(socket_fd_, data + total_sent, size - total_sent, 0);
        if (sent < 0) {
            if (errno == EINTR) {
                continue; // Interrupted, retry
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                if (!blocking_) {
                    throw ConnectionException("Would block on non-blocking socket");
                }
                continue; // Should not happen in blocking mode, but retry anyway
            }
            state_ = ConnectionState::Error;
            throw ConnectionException("Failed to send data: " + std::string(strerror(errno)));
        }
        total_sent += sent;
    }
}

void Connection::send_u8(U8 value) {
    Buffer buf;
    buf.write_u8(value);
    send(buf);
}

void Connection::send_u16(U16 value) {
    Buffer buf;
    buf.write_u16(value);
    send(buf);
}

void Connection::send_u32(U32 value) {
    Buffer buf;
    buf.write_u32(value);
    send(buf);
}

void Connection::send_s32(S32 value) {
    Buffer buf;
    buf.write_s32(value);
    send(buf);
}

void Connection::receive(Buffer& buffer, size_t size) {
    buffer.resize(size);
    receive(buffer.raw_data(), size);
}

void Connection::receive(U8* data, size_t size) {
    throw_if_not_connected();
    
    size_t total_received = 0;
    while (total_received < size) {
        ssize_t received = ::recv(socket_fd_, data + total_received, size - total_received, 0);
        if (received < 0) {
            if (errno == EINTR) {
                continue; // Interrupted, retry
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                if (!blocking_) {
                    throw ConnectionException("Would block on non-blocking socket");
                }
                continue; // Should not happen in blocking mode, but retry anyway
            }
            state_ = ConnectionState::Error;
            throw ConnectionException("Failed to receive data: " + std::string(strerror(errno)));
        }
        if (received == 0) {
            state_ = ConnectionState::Disconnected;
            throw ConnectionException("Connection closed by peer");
        }
        total_received += received;
    }
}

U8 Connection::receive_u8() {
    Buffer buf;
    receive(buf, sizeof(U8));
    buf.reset();
    return buf.read_u8();
}

U16 Connection::receive_u16() {
    Buffer buf;
    receive(buf, sizeof(U16));
    buf.reset();
    return buf.read_u16();
}

U32 Connection::receive_u32() {
    Buffer buf;
    receive(buf, sizeof(U32));
    buf.reset();
    return buf.read_u32();
}

S32 Connection::receive_s32() {
    Buffer buf;
    receive(buf, sizeof(S32));
    buf.reset();
    return buf.read_s32();
}

bool Connection::has_data_available(int timeout_ms) const {
    if (!is_connected()) {
        return false;
    }
    
    struct pollfd pfd{};
    pfd.fd = socket_fd_;
    pfd.events = POLLIN;
    
    int result = poll(&pfd, 1, timeout_ms);
    if (result < 0) {
        if (errno == EINTR) {
            return false; // Interrupted, no data
        }
        throw ConnectionException("Failed to poll socket: " + std::string(strerror(errno)));
    }
    
    return result > 0 && (pfd.revents & POLLIN);
}

void Connection::throw_if_not_connected() const {
    if (state_ != ConnectionState::Connected) {
        throw ConnectionException("Socket is not connected");
    }
}

void Connection::set_socket_option(int level, int optname, int value) {
    if (setsockopt(socket_fd_, level, optname, &value, sizeof(value)) < 0) {
        throw ConnectionException("Failed to set socket option: " + std::string(strerror(errno)));
    }
}

}
