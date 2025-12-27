#ifndef RFB_WEBSOCKET_HPP
#define RFB_WEBSOCKET_HPP

#include "rfb_types.hpp"
#include "rfb_buffer.hpp"
#include "rfb_transport.hpp"
#include <string>
#include <memory>
#include <vector>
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

enum class WebSocketState {
    Disconnected,
    Connecting,
    Handshaking,
    Connected,
    Error
};

enum class WebSocketOpcode : U8 {
    Continuation = 0x0,
    Text = 0x1,
    Binary = 0x2,
    Close = 0x8,
    Ping = 0x9,
    Pong = 0xA
};

class WebSocketException : public std::runtime_error {
public:
    explicit WebSocketException(const std::string& message)
        : std::runtime_error(message) {}
};

class WebSocketTransport : public Transport {
public:
    WebSocketTransport();
    ~WebSocketTransport();
    
    // Disable copy
    WebSocketTransport(const WebSocketTransport&) = delete;
    WebSocketTransport& operator=(const WebSocketTransport&) = delete;

    // Enable move
    WebSocketTransport(WebSocketTransport&& other) noexcept;
    WebSocketTransport& operator=(WebSocketTransport&& other) noexcept;
    
    // Connection management
    void connect(const std::string& host, U16 port) override;
    void listen(U16 port, int backlog = 5) override;
    std::unique_ptr<Transport> accept() override;
    void close() override;

    // State queries
    bool is_connected() const override { return state_ == WebSocketState::Connected; }
    WebSocketState state() const { return state_; }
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
    WebSocketState state_;
    bool blocking_;
    std::string peer_addr_;
    std::string host_;
    U16 port_;
    std::string path_;
    
    // WebSocket specific state
    std::vector<U8> receive_buffer_;
    size_t receive_buffer_pos_;
    bool server_mode_;
    
    // Internal helper for accepted connections
    WebSocketTransport(socket_t fd, const std::string& peer_addr);

    void throw_if_not_connected() const;
    void set_socket_option(int level, int optname, int value);
    
    // WebSocket specific methods
    void perform_client_handshake();
    void perform_server_handshake();
    void send_frame(WebSocketOpcode opcode, const U8* data, size_t size);
    bool receive_frame(std::vector<U8>& frame_data, WebSocketOpcode& opcode);
    std::string generate_websocket_key();
    std::string compute_websocket_accept(const std::string& key);
    void parse_url(const std::string& url, std::string& host, U16& port, std::string& path);
    
    // Low-level socket operations
    void socket_send(const U8* data, size_t size);
    void socket_receive(U8* data, size_t size);
    bool socket_has_data(int timeout_ms) const;
};

}

#endif
