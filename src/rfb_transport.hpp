#pragma once

#include "rfb_types.hpp"
#include "rfb_buffer.hpp"
#include <string>
#include <memory>
#include <vector>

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
    virtual bool isConnected() const = 0;
    virtual std::string peerAddress() const = 0;

    // Blocking mode
    virtual void setBlocking(bool blocking) = 0;
    virtual bool isBlocking() const = 0;

    // Core I/O operations
    virtual void send(const Buffer& buffer) = 0;
    virtual void send(const U8* data, size_t size) = 0;
    virtual void sendU8(U8 value) = 0;
    virtual void sendU16(U16 value) = 0;
    virtual void sendU32(U32 value) = 0;
    virtual void sendS32(S32 value) = 0;

    virtual void receive(Buffer& buffer, size_t size) = 0;
    virtual void receive(U8* data, size_t size) = 0;
    virtual U8 receiveU8() = 0;
    virtual U16 receiveU16() = 0;
    virtual U32 receiveU32() = 0;
    virtual S32 receiveS32() = 0;

    virtual bool hasDataAvailable(int timeout_ms = 0) const = 0;

    // TLS configuration. Only meaningful for transports that can carry TLS
    // (WebSocket over wss://); the defaults are no-ops so callers can set
    // policy without knowing the transport type.
    //
    // Certificates are verified by default. Turning verification off is an
    // explicit opt-in for lab hosts with self-signed certificates.
    virtual void setTLSVerify(bool /*verify*/) {}
    // PEM bundle to trust in addition to the platform store, e.g. a private
    // CA that signed an ESXi host's certificate.
    virtual void setTLSCAFile(const std::string& /*pem_path*/) {}

    // Extra HTTP headers for a WebSocket upgrade request, e.g. the
    // "Cookie: PVEAuthCookie=..." Proxmox requires or an Authorization
    // header. No-op for transports without an HTTP handshake. Each entry
    // is one header line without the CRLF; values must not contain
    // control characters.
    virtual void setExtraHeaders(const std::vector<std::string>& /*headers*/) {}
};

// Factory function to create transport instances
std::unique_ptr<Transport> createTransport(TransportType type = TransportType::TCP);

}

