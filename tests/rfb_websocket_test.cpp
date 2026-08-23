#include "rfb_websocket.hpp"
#include <gtest/gtest.h>
#include "rfb_platform_impl.hpp"
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <atomic>
#include <functional>
#include <stdexcept>
#include <thread>

using namespace rfb;

TEST(WebSocketTransportTest, Construction) {
    WebSocketTransport transport;
    EXPECT_FALSE(transport.isConnected());
    EXPECT_EQ(transport.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, StateAfterClose) {
    WebSocketTransport transport;
    transport.close();
    EXPECT_FALSE(transport.isConnected());
    EXPECT_EQ(transport.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, SendWithoutConnection) {
    WebSocketTransport transport;
    Buffer buf;
    buf.writeU8(42);
    EXPECT_THROW(transport.send(buf), WebSocketException);
}

TEST(WebSocketTransportTest, ReceiveWithoutConnection) {
    WebSocketTransport transport;
    Buffer buf;
    EXPECT_THROW(transport.receive(buf, 1), WebSocketException);
}

TEST(WebSocketTransportTest, PeerAddressWhenDisconnected) {
    WebSocketTransport transport;
    EXPECT_EQ(transport.peerAddress(), "");
}

TEST(WebSocketTransportTest, HasDataAvailableWhenDisconnected) {
    WebSocketTransport transport;
    EXPECT_FALSE(transport.hasDataAvailable());
}

TEST(WebSocketTransportTest, SetBlockingWithoutConnection) {
    WebSocketTransport transport;
    EXPECT_THROW(transport.setBlocking(false), WebSocketException);
}

TEST(WebSocketTransportTest, MoveConstruction) {
    WebSocketTransport transport1;
    WebSocketTransport transport2(std::move(transport1));
    EXPECT_FALSE(transport2.isConnected());
    EXPECT_EQ(transport2.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, MoveAssignment) {
    WebSocketTransport transport1;
    WebSocketTransport transport2;
    transport2 = std::move(transport1);
    EXPECT_FALSE(transport2.isConnected());
    EXPECT_EQ(transport2.state(), WebSocketState::Disconnected);
}

// Factory function test
TEST(WebSocketTransportTest, CreateTransportFactory) {
    auto transport = createTransport(TransportType::WEBSOCKET);
    EXPECT_NE(transport, nullptr);
    EXPECT_FALSE(transport->isConnected());
}

// --- URL parsing ---------------------------------------------------------------

TEST(WebSocketTransportTest, ParseUrlBasic) {
    WebSocketTransport t;
    std::string host, path;
    U16 port = 0;
    t.parseUrl("wss://esxi.example:443/ticket/abc", host, port, path);
    EXPECT_EQ(host, "esxi.example");
    EXPECT_EQ(port, 443);
    EXPECT_EQ(path, "/ticket/abc");
    EXPECT_TRUE(t.isTLSEnabled());
    EXPECT_TRUE(t.isTLSVerifyEnabled()) << "wss:// must not silently disable verification";

    WebSocketTransport plain;
    plain.parseUrl("ws://host/", host, port, path);
    EXPECT_EQ(host, "host");
    EXPECT_EQ(port, 80);
    EXPECT_FALSE(plain.isTLSEnabled());
}

TEST(WebSocketTransportTest, ParseUrlRejectsWhitespaceAndControlCharacters) {
    // testvnc once sprintf'd a trailing "\n" into the URL; the newline went
    // straight into the HTTP request line and the upgrade failed opaquely.
    WebSocketTransport t;
    std::string host, path;
    U16 port = 0;
    EXPECT_THROW(t.parseUrl("wss://host:443/ticket/abc\n", host, port, path), WebSocketException);
    EXPECT_THROW(t.parseUrl("wss://host:443/ticket/a bc", host, port, path), WebSocketException);
    EXPECT_THROW(t.parseUrl("wss://host:443/\r\nX-Injected: 1", host, port, path), WebSocketException);
    EXPECT_THROW(t.parseUrl("", host, port, path), WebSocketException);
    EXPECT_THROW(t.parseUrl("wss://:443/", host, port, path), WebSocketException);
}

// --- Client handshake against a loopback fake server ---------------------------

namespace {

std::string base64(const unsigned char* data, size_t len) {
    std::string out(4 * ((len + 2) / 3) + 1, '\0');
    const int n = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(&out[0]), data, static_cast<int>(len));
    out.resize(static_cast<size_t>(n));
    return out;
}

std::string wsAccept(const std::string& key) {
    const std::string magic = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    unsigned char sha[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char*>(magic.data()), magic.size(), sha);
    return base64(sha, SHA_DIGEST_LENGTH);
}

std::string headerValue(const std::string& request, const std::string& name) {
    const size_t at = request.find(name + ": ");
    if (at == std::string::npos) return {};
    const size_t start = at + name.size() + 2;
    return request.substr(start, request.find("\r\n", start) - start);
}

// Accepts one TCP connection, reads the HTTP upgrade request, and answers
// with whatever `respond` builds from it. Records the request for the test.
class FakeWsServer {
public:
    explicit FakeWsServer(U16 port, std::function<std::string(const std::string& request)> respond)
        : m_respond(std::move(respond)) {
        m_listen = socket(AF_INET, SOCK_STREAM, 0);
        const int one = 1;
        platform_setsockopt(m_listen, SOL_SOCKET, SO_REUSEADDR, &one);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);
        if (bind(m_listen, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(m_listen, 1) != 0) {
            throw std::runtime_error(std::string("fake ws server: ") + get_error_string());
        }
        m_thread = std::thread([this] {
            sockaddr_in peer{};
            socklen_t len = sizeof(peer);
            const socket_t fd = accept(m_listen, reinterpret_cast<sockaddr*>(&peer), &len);
            if (fd == kInvalidSocket) return;
            std::string request;
            U8 byte;
            while (request.find("\r\n\r\n") == std::string::npos && platform_recv(fd, &byte, 1) == 1) {
                request.push_back(static_cast<char>(byte));
            }
            m_request = request;
            const std::string response = m_respond(request);
            if (!response.empty()) {
                platform_send(fd, reinterpret_cast<const unsigned char*>(response.data()), response.size());
            }
            closesocket(fd);
        });
    }
    ~FakeWsServer() {
        closesocket(m_listen);
        if (m_thread.joinable()) m_thread.join();
    }
    std::string request() const { return m_request; }

private:
    socket_t m_listen;
    std::thread m_thread;
    std::string m_request;
    std::function<std::string(const std::string&)> m_respond;
};

std::atomic<U16> g_wsPort{18800};

}  // namespace

TEST(WebSocketTransportTest, HandshakeOffersBinarySubprotocol) {
    // VMware WebMKS closes the connection with zero bytes when the upgrade
    // offers no subprotocol; "binary" is what RFB over WebSocket is.
    const U16 port = g_wsPort++;
    FakeWsServer server(port, [](const std::string& req) {
        return "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-WebSocket-Accept: " + wsAccept(headerValue(req, "Sec-WebSocket-Key")) + "\r\n"
               "Sec-WebSocket-Protocol: binary\r\n\r\n";
    });
    WebSocketTransport t;
    t.connect("ws://127.0.0.1:" + std::to_string(port) + "/ticket/x", 0);
    EXPECT_TRUE(t.isConnected());
    t.close();
    EXPECT_NE(server.request().find("Sec-WebSocket-Protocol: binary\r\n"), std::string::npos) << server.request();
    EXPECT_NE(server.request().find("GET /ticket/x HTTP/1.1\r\n"), std::string::npos) << server.request();
}

TEST(WebSocketTransportTest, HandshakeAcceptsLowercaseAcceptHeaderName) {
    // VCSA 8.0's websockify spells it "Sec-Websocket-Accept".
    const U16 port = g_wsPort++;
    FakeWsServer server(port, [](const std::string& req) {
        return "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-Websocket-Accept:   " + wsAccept(headerValue(req, "Sec-WebSocket-Key")) + "  \r\n\r\n";
    });
    WebSocketTransport t;
    EXPECT_NO_THROW(t.connect("ws://127.0.0.1:" + std::to_string(port) + "/", 0));
    EXPECT_TRUE(t.isConnected());
    t.close();
}

TEST(WebSocketTransportTest, HandshakeRejectsWrongAcceptValue) {
    const U16 port = g_wsPort++;
    FakeWsServer server(port, [](const std::string&) {
        return std::string("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                           "Sec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n");
    });
    WebSocketTransport t;
    EXPECT_THROW(t.connect("ws://127.0.0.1:" + std::to_string(port) + "/", 0), WebSocketException);
}

TEST(WebSocketTransportTest, HandshakeReportsZeroByteClose) {
    // The WebMKS failure mode: server hangs up without a response.
    const U16 port = g_wsPort++;
    FakeWsServer server(port, [](const std::string&) { return std::string(); });
    WebSocketTransport t;
    EXPECT_THROW(t.connect("ws://127.0.0.1:" + std::to_string(port) + "/", 0), WebSocketException);
    EXPECT_FALSE(t.isConnected());
}

TEST(WebSocketTransportTest, HandshakeCarriesExtraHeaders) {
    // Proxmox rejects the upgrade without its auth cookie; the transport
    // has to let a caller add such headers.
    const U16 port = g_wsPort++;
    FakeWsServer server(port, [](const std::string& req) {
        return "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-WebSocket-Accept: " + wsAccept(headerValue(req, "Sec-WebSocket-Key")) + "\r\n\r\n";
    });
    WebSocketTransport t;
    t.setExtraHeaders({"Cookie: PVEAuthCookie=PVE%3Aroot%40pam%3A0123", "Authorization: PVEAPIToken=u@pve!id=x"});
    t.connect("ws://127.0.0.1:" + std::to_string(port) + "/api2/json/nodes/n/qemu/100/vncwebsocket?port=5900&vncticket=T", 0);
    t.close();
    const std::string req = server.request();
    EXPECT_NE(req.find("\r\nCookie: PVEAuthCookie=PVE%3Aroot%40pam%3A0123\r\n"), std::string::npos) << req;
    EXPECT_NE(req.find("\r\nAuthorization: PVEAPIToken=u@pve!id=x\r\n"), std::string::npos) << req;
    EXPECT_NE(req.find("GET /api2/json/nodes/n/qemu/100/vncwebsocket?port=5900&vncticket=T HTTP/1.1\r\n"), std::string::npos) << req;
    // Headers must come before the blank line that ends the request.
    EXPECT_LT(req.find("Cookie:"), req.find("\r\n\r\n"));
}

TEST(WebSocketTransportTest, ExtraHeadersAreValidated) {
    WebSocketTransport t;
    EXPECT_THROW(t.setExtraHeaders({"no-colon"}), WebSocketException);
    EXPECT_THROW(t.setExtraHeaders({"X: injected\r\nY: 1"}), WebSocketException);
    EXPECT_NO_THROW(t.setExtraHeaders({"X-One: 1", "X-Two: two words"}));
}
