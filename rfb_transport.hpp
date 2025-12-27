#ifndef RFB_TRANSPORT_HPP
#define RFB_TRANSPORT_HPP

#include "rfb_types.hpp"
#include "rfb_buffer.hpp"
#include <string>
#include <memory>

namespace rfb {

enum class TransportType {
    TCP = 0,
    WEBSOCKET = 1
};

class Transport {
public:
    virtual ~Transport() = default;

    // Connection management
    virtual void connect(const std::string& host, U16 port) = 0;
    virtual void listen(U16 port, int backlog = 5) = 0;
    virtual std::unique_ptr<Transport> accept() = 0;
    virtual void close() = 0;

    // State queries
    virtual bool is_connected() const = 0;
    virtual std::string peer_address() const = 0;

    // Blocking mode
    virtual void set_blocking(bool blocking) = 0;
    virtual bool is_blocking() const = 0;

    // Core I/O operations
    virtual void send(const Buffer& buffer) = 0;
    virtual void send(const U8* data, size_t size) = 0;
    virtual void send_u8(U8 value) = 0;
    virtual void send_u16(U16 value) = 0;
    virtual void send_u32(U32 value) = 0;
    virtual void send_s32(S32 value) = 0;

    virtual void receive(Buffer& buffer, size_t size) = 0;
    virtual void receive(U8* data, size_t size) = 0;
    virtual U8 receive_u8() = 0;
    virtual U16 receive_u16() = 0;
    virtual U32 receive_u32() = 0;
    virtual S32 receive_s32() = 0;

    virtual bool has_data_available(int timeout_ms = 0) const = 0;
};

// Factory function to create transport instances
std::unique_ptr<Transport> create_transport(TransportType type = TransportType::TCP);

}

#endif
