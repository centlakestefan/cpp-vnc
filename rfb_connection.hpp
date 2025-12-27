#ifndef RFB_CONNECTION_HPP
#define RFB_CONNECTION_HPP

#include "rfb_types.hpp"
#include "rfb_buffer.hpp"
#include <string>
#include <memory>
#include <stdexcept>

#ifdef _WIN32
    #include <winsock2.h>
    typedef SOCKET socket_t;
    #define INVALID_SOCKET_FD INVALID_SOCKET
#else
    typedef int socket_t;
    #define INVALID_SOCKET_FD -1
#endif

namespace rfb {

enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Error
};

class ConnectionException : public std::runtime_error {
public:
    explicit ConnectionException(const std::string& message)
        : std::runtime_error(message) {}
};

class Connection {
public:
    Connection();
    ~Connection();
    
    // Disable copy
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    
    // Enable move
    Connection(Connection&& other) noexcept;
    Connection& operator=(Connection&& other) noexcept;
    
    // Connection management
    void connect(const std::string& host, U16 port);
    void listen(U16 port, int backlog = 5);
    std::unique_ptr<Connection> accept();
    void close();
    
    // State queries
    bool is_connected() const { return state_ == ConnectionState::Connected; }
    ConnectionState state() const { return state_; }
    std::string peer_address() const;
    
    // Blocking mode
    void set_blocking(bool blocking);
    bool is_blocking() const { return blocking_; }
    
    // Send operations
    void send(const Buffer& buffer);
    void send(const U8* data, size_t size);
    void send_u8(U8 value);
    void send_u16(U16 value);
    void send_u32(U32 value);
    void send_s32(S32 value);
    
    // Receive operations
    void receive(Buffer& buffer, size_t size);
    void receive(U8* data, size_t size);
    U8 receive_u8();
    U16 receive_u16();
    U32 receive_u32();
    S32 receive_s32();
    
    // Check if data is available (non-blocking check)
    bool has_data_available(int timeout_ms = 0) const;
    
private:
    socket_t socket_fd_;
    ConnectionState state_;
    bool blocking_;
    std::string peer_addr_;

    // Internal helper for accepted connections
    Connection(socket_t fd, const std::string& peer_addr);

    void throw_if_not_connected() const;
    void set_socket_option(int level, int optname, int value);
};

}

#endif
