#ifndef RFB_CONNECTION_HPP
#define RFB_CONNECTION_HPP

#include "rfb_types.hpp"
#include "rfb_buffer.hpp"
#include "rfb_transport.hpp"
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

class TCPTransport : public Transport {
public:
    TCPTransport();
    ~TCPTransport();
    
    // Disable copy
    TCPTransport(const TCPTransport&) = delete;
    TCPTransport& operator=(const TCPTransport&) = delete;

    // Enable move
    TCPTransport(TCPTransport&& other) noexcept;
    TCPTransport& operator=(TCPTransport&& other) noexcept;
    
    // Connection management
    void connect(const std::string& host, U16 port) override;
    void listen(U16 port, int backlog = 5) override;
    std::unique_ptr<Transport> accept() override;
    void close() override;

    // State queries
    bool is_connected() const override { return state_ == ConnectionState::Connected; }
    ConnectionState state() const { return state_; }
    std::string peer_address() const override;

    // Blocking mode
    void set_blocking(bool blocking) override;
    bool is_blocking() const override { return blocking_; }
    
    // Send operations
    void send(const Buffer& buffer) override;
    void send(const U8* data, size_t size) override;
    void send_u8(U8 value) override;
    void send_u16(U16 value) override;
    void send_u32(U32 value) override;
    void send_s32(S32 value) override;

    // Receive operations
    void receive(Buffer& buffer, size_t size) override;
    void receive(U8* data, size_t size) override;
    U8 receive_u8() override;
    U16 receive_u16() override;
    U32 receive_u32() override;
    S32 receive_s32() override;

    // Check if data is available (non-blocking check)
    bool has_data_available(int timeout_ms = 0) const override;
    
private:
    socket_t socket_fd_;
    ConnectionState state_;
    bool blocking_;
    std::string peer_addr_;

    // Internal helper for accepted connections
    TCPTransport(socket_t fd, const std::string& peer_addr);

    void throw_if_not_connected() const;
    void set_socket_option(int level, int optname, int value);
};

// Backward compatibility typedef
using Connection = TCPTransport;

}

#endif
