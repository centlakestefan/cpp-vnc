// Client tests against an in-process fake RFB server.
//
// The fake speaks just enough RFB 3.8 to get a client connected - version
// exchange, security type None, ServerInit - and then does whatever the test
// scripts: sends hand-built framebuffer updates, or ends the connection in a
// particular way. It uses raw sockets rather than rfb::Server so it can do
// things a well-behaved server never would, like an abortive close.
//
// The disconnect tests are the C++ form of tools/fake-rfb.ps1, which was
// written to reproduce a console drop that rfb::Client could not see: on
// Windows a reset socket polls as POLLHUP/POLLERR and never POLLIN, so a
// client watching only for readable data saw an idle connection rather than a
// dead one.

#include "rfb_client.hpp"
#include "rfb_handshake.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_platform_impl.hpp"
#include "rfb_encoding_raw.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace rfb;

namespace {

// Display numbers above anything a real server on the build machine is
// likely to use; each fixture instance takes the next one.
std::atomic<U16> g_nextDisplay{190};

void sendAll(socket_t fd, const std::vector<U8>& bytes) {
    size_t sent = 0;
    while (sent < bytes.size()) {
        const int n = static_cast<int>(platform_send(fd, bytes.data() + sent, bytes.size() - sent));
        if (n <= 0) throw std::runtime_error("fake server: send failed");
        sent += static_cast<size_t>(n);
    }
}

std::vector<U8> recvExact(socket_t fd, size_t count) {
    std::vector<U8> out(count);
    size_t got = 0;
    while (got < count) {
        const int n = static_cast<int>(platform_recv(fd, out.data() + got, count - got));
        if (n <= 0) throw std::runtime_error("fake server: recv failed");
        got += static_cast<size_t>(n);
    }
    return out;
}

void putU16(std::vector<U8>& v, U16 x) {
    v.push_back(static_cast<U8>(x >> 8));
    v.push_back(static_cast<U8>(x & 0xFF));
}
void putS32(std::vector<U8>& v, S32 x) {
    const U32 u = static_cast<U32>(x);
    v.push_back(static_cast<U8>(u >> 24));
    v.push_back(static_cast<U8>(u >> 16));
    v.push_back(static_cast<U8>(u >> 8));
    v.push_back(static_cast<U8>(u));
}

// Pixel bytes in the given format's byte order.
void putPixel(std::vector<U8>& v, U32 pixel, const PixelFormat& fmt) {
    const int bpp = fmt.bitsPerPixel / 8;
    for (int i = 0; i < bpp; ++i) {
        const int shift = fmt.bigEndianFlag ? (bpp - 1 - i) * 8 : i * 8;
        v.push_back(static_cast<U8>((pixel >> shift) & 0xFF));
    }
}

class FakeRfbServer {
public:
    enum class CloseMode { Fin, Reset };

    explicit FakeRfbServer(U16 port) : m_port(port) {
        m_listen = socket(AF_INET, SOCK_STREAM, 0);
        if (m_listen == kInvalidSocket) throw std::runtime_error("socket()");
        const int one = 1;
        platform_setsockopt(m_listen, SOL_SOCKET, SO_REUSEADDR, &one);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);
        if (bind(m_listen, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            throw std::runtime_error(std::string("bind(): ") + get_error_string());
        }
        if (listen(m_listen, 1) != 0) throw std::runtime_error("listen()");
    }

    ~FakeRfbServer() {
        stop();
    }

    ServerInit serverInit() const { return m_init; }
    void setServerInit(const ServerInit& init) { m_init = init; }

    // Accepts one client and runs the RFB 3.8 handshake (None security) on a
    // background thread, then hands the connected socket to `session`. The
    // socket is closed when `session` returns, with FIN unless the session
    // called reset().
    void run(std::function<void(FakeRfbServer&)> session) {
        m_thread = std::thread([this, session]() {
            try {
                sockaddr_in peer{};
                socklen_t len = sizeof(peer);
                m_client = accept(m_listen, reinterpret_cast<sockaddr*>(&peer), &len);
                if (m_client == kInvalidSocket) return;
                handshake();
                session(*this);
            } catch (const std::exception& e) {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_error = e.what();
            }
            closeClient(CloseMode::Fin);
        });
    }

    void stop() {
        if (m_listen != kInvalidSocket) {
            closesocket(m_listen);
            m_listen = kInvalidSocket;
        }
        if (m_thread.joinable()) m_thread.join();
        closeClient(CloseMode::Fin);
    }

    std::string error() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_error;
    }

    // --- for use inside the session callback ---

    void send(const std::vector<U8>& bytes) { sendAll(m_client, bytes); }
    std::vector<U8> recv(size_t count) { return recvExact(m_client, count); }

    // Reads and discards whatever client messages have arrived; used to
    // consume the SetEncodings/FramebufferUpdateRequest a client sends.
    void drain() {
        platform_set_blocking(m_client, false);
        U8 buf[512];
        while (platform_recv(m_client, buf, sizeof(buf)) > 0) {}
        platform_set_blocking(m_client, true);
    }

    // Blocks until a client message of the given type arrives (skipping
    // others), and returns its payload as parsed by `size_of`.
    std::vector<U8> waitForMessage(U8 type, std::function<size_t(const std::vector<U8>&)> sizeOf) {
        for (;;) {
            const std::vector<U8> head = recv(1);
            const std::vector<U8> body = recv(sizeOf(head));
            if (head[0] == type) return body;
        }
    }

    // Closes the client socket abortively: the peer gets RST, not FIN.
    void reset() { closeClient(CloseMode::Reset); }

    // A FramebufferUpdate carrying one Raw rectangle of a solid colour.
    std::vector<U8> rawRectUpdate(U16 x, U16 y, U16 w, U16 h, U32 pixel, const PixelFormat& fmt) {
        std::vector<U8> msg = {0 /*type*/, 0 /*pad*/};
        putU16(msg, 1);
        putU16(msg, x); putU16(msg, y); putU16(msg, w); putU16(msg, h);
        putS32(msg, static_cast<S32>(EncodingType::Raw));
        for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) putPixel(msg, pixel, fmt);
        return msg;
    }

private:
    void handshake() {
        sendAll(m_client, std::vector<U8>(std::begin("RFB 003.008\n"), std::end("RFB 003.008\n") - 1));
        recvExact(m_client, 12);                     // client version
        sendAll(m_client, {1, 1});                   // one security type: None
        recvExact(m_client, 1);                      // client's choice
        sendAll(m_client, {0, 0, 0, 0});             // SecurityResult OK
        recvExact(m_client, 1);                      // ClientInit
        sendAll(m_client, serialize(m_init));
    }

    void closeClient(CloseMode mode) {
        if (m_client == kInvalidSocket) return;
        if (mode == CloseMode::Reset) {
            linger l{};
            l.l_onoff = 1;
            l.l_linger = 0;
            setsockopt(m_client, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&l), sizeof(l));
        }
        closesocket(m_client);
        m_client = kInvalidSocket;
    }

    U16 m_port;
    socket_t m_listen = kInvalidSocket;
    socket_t m_client = kInvalidSocket;
    std::thread m_thread;
    mutable std::mutex m_mutex;
    std::string m_error;
    ServerInit m_init = [] {
        ServerInit init;
        init.framebufferWidth = 64;
        init.framebufferHeight = 48;
        init.pixelFormat = pixelFormatRgb888();
        init.name = "fake";
        return init;
    }();
};

// Size of a client-to-server message body given its type byte.
size_t clientMessageBodySize(const std::vector<U8>& head) {
    switch (head[0]) {
        case 0:  return 19;  // SetPixelFormat
        case 2:  return 3;   // SetEncodings header; encodings follow (handled by caller via drain)
        case 3:  return 9;   // FramebufferUpdateRequest
        case 4:  return 7;   // KeyEvent
        case 5:  return 5;   // PointerEvent
        case 6:  return 7;   // ClientCutText header
        default: return 0;
    }
}

class ClientTest : public ::testing::Test {
protected:
    void SetUp() override {
        display = g_nextDisplay++;
        server = std::make_unique<FakeRfbServer>(static_cast<U16>(5900 + display));
        callbacks.onError = [this](const std::string& m) { errors.push_back(m); };
        callbacks.onDisconnected = [this]() { disconnected = true; };
        callbacks.onFramebufferUpdate = [this](const FramebufferUpdateMsg&) { ++updates; };
        client.setCallbacks(callbacks);
    }

    void TearDown() override {
        if (client.isConnected()) client.disconnect();
        server->stop();
        EXPECT_EQ(server->error(), "");
    }

    void connect() { client.connect("127.0.0.1", display, ""); }

    // Pumps the client until `done` or the deadline passes.
    bool pumpUntil(std::function<bool()> done, std::chrono::milliseconds timeout = std::chrono::milliseconds(3000)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline) {
            if (done()) return true;
            client.processMessage();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return done();
    }

    U16 display = 0;
    std::unique_ptr<FakeRfbServer> server;
    Client client;
    ClientCallbacks callbacks;
    std::vector<std::string> errors;
    bool disconnected = false;
    int updates = 0;
};

}  // namespace

// --- Handshake and framebuffer ----------------------------------------------

TEST_F(ClientTest, HandshakeInitialisesFramebuffer) {
    server->run([](FakeRfbServer&) {});
    connect();
    EXPECT_TRUE(client.isConnected());
    EXPECT_EQ(client.serverInfo().name, "fake");
    EXPECT_EQ(client.framebuffer().width(), 64);
    EXPECT_EQ(client.framebuffer().height(), 48);
    EXPECT_EQ(client.framebuffer().pixels().size(), 64u * 48u);
    EXPECT_EQ(client.updateCount(), 0u);
}

TEST_F(ClientTest, RawRectangleIsComposited) {
    server->run([](FakeRfbServer& s) {
        s.send(s.rawRectUpdate(10, 5, 4, 3, 0x00FF8040, s.serverInit().pixelFormat));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    ASSERT_TRUE(pumpUntil([&] { return updates >= 1; }));
    const Framebuffer& fb = client.framebuffer();
    EXPECT_EQ(fb.getPixel(10, 5), 0x00FF8040u);
    EXPECT_EQ(fb.getPixel(13, 7), 0x00FF8040u);
    EXPECT_EQ(fb.getPixel(9, 5), 0u);
    EXPECT_EQ(fb.getPixel(14, 5), 0u);
    EXPECT_EQ(fb.getPixel(10, 8), 0u);
    EXPECT_EQ(client.updateCount(), 1u);
    EXPECT_FALSE(fb.getDirtyRegions().empty());
    EXPECT_TRUE(errors.empty());
}

TEST_F(ClientTest, CopyRectMovesPixels) {
    server->run([](FakeRfbServer& s) {
        const PixelFormat fmt = s.serverInit().pixelFormat;
        s.send(s.rawRectUpdate(0, 0, 2, 2, 0x00123456, fmt));
        // CopyRect: copy the 2x2 block at (0,0) to (20,10).
        std::vector<U8> msg = {0, 0};
        putU16(msg, 1);
        putU16(msg, 20); putU16(msg, 10); putU16(msg, 2); putU16(msg, 2);
        putS32(msg, static_cast<S32>(EncodingType::CopyRect));
        putU16(msg, 0); putU16(msg, 0);
        s.send(msg);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    ASSERT_TRUE(pumpUntil([&] { return updates >= 2; }));
    const Framebuffer& fb = client.framebuffer();
    EXPECT_EQ(fb.getPixel(20, 10), 0x00123456u);
    EXPECT_EQ(fb.getPixel(21, 11), 0x00123456u);
    EXPECT_EQ(fb.getPixel(22, 10), 0u);
    EXPECT_TRUE(errors.empty());
}

TEST_F(ClientTest, DesktopSizeResizesFramebuffer) {
    U16 newW = 0, newH = 0;
    callbacks.onDesktopResize = [&](U16 w, U16 h) { newW = w; newH = h; };
    client.setCallbacks(callbacks);
    server->run([](FakeRfbServer& s) {
        std::vector<U8> msg = {0, 0};
        putU16(msg, 1);
        putU16(msg, 0); putU16(msg, 0); putU16(msg, 100); putU16(msg, 80);
        putS32(msg, static_cast<S32>(EncodingType::DesktopSizePseudo));
        s.send(msg);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    ASSERT_TRUE(pumpUntil([&] { return updates >= 1; }));
    EXPECT_EQ(newW, 100);
    EXPECT_EQ(newH, 80);
    EXPECT_EQ(client.framebuffer().width(), 100);
    EXPECT_EQ(client.framebuffer().height(), 80);
    EXPECT_EQ(client.serverInfo().framebufferWidth, 100);
    EXPECT_EQ(client.serverInfo().framebufferHeight, 80);
}

TEST_F(ClientTest, OutOfBoundsRectangleIsClippedNotFatal) {
    server->run([](FakeRfbServer& s) {
        // 4x4 at (62,46) on a 64x48 screen: only the 2x2 corner fits.
        s.send(s.rawRectUpdate(62, 46, 4, 4, 0x00ABCDEF, s.serverInit().pixelFormat));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    ASSERT_TRUE(pumpUntil([&] { return updates >= 1; }));
    EXPECT_EQ(client.framebuffer().getPixel(63, 47), 0x00ABCDEFu);
    EXPECT_EQ(client.framebuffer().getPixel(61, 47), 0u);
    EXPECT_TRUE(client.isConnected());
}

// --- SetPixelFormat keeps the decoder in sync --------------------------------

TEST_F(ClientTest, SetPixelFormatSwitchesDecoderAndFramebuffer) {
    // The server honours the client's format for everything it sends after
    // SetPixelFormat. Before the fix the client kept decoding with the
    // server's original 32bpp format and read the wrong number of bytes.
    server->run([](FakeRfbServer& s) {
        s.waitForMessage(0, clientMessageBodySize);  // SetPixelFormat
        const PixelFormat rgb565 = pixelFormatRgb565();
        const U32 red565 = createPixel(255, 0, 0, rgb565);
        s.send(s.rawRectUpdate(0, 0, 3, 1, red565, rgb565));
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    client.setPixelFormat(pixelFormatRgb565());
    EXPECT_EQ(client.serverInfo().pixelFormat.bitsPerPixel, 16);
    EXPECT_EQ(client.framebuffer().pixelFormat().bitsPerPixel, 16);

    ASSERT_TRUE(pumpUntil([&] { return updates >= 1; }));
    EXPECT_TRUE(errors.empty()) << errors.front();
    const PixelFormat& fmt = client.framebuffer().pixelFormat();
    const U32 p = client.framebuffer().getPixel(1, 0);
    EXPECT_EQ(extractRed(p, fmt), fmt.redMax);
    EXPECT_EQ(extractGreen(p, fmt), 0);
    EXPECT_EQ(extractBlue(p, fmt), 0);
}

TEST_F(ClientTest, SetPixelFormatConvertsExistingPixels) {
    server->run([](FakeRfbServer& s) {
        s.send(s.rawRectUpdate(0, 0, 1, 1, 0x00FF0000, s.serverInit().pixelFormat));  // red in RGB888
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    });
    connect();
    ASSERT_TRUE(pumpUntil([&] { return updates >= 1; }));
    client.setPixelFormat(pixelFormatRgb565());
    const PixelFormat& fmt = client.framebuffer().pixelFormat();
    EXPECT_EQ(extractRed(client.framebuffer().getPixel(0, 0), fmt), fmt.redMax);
    EXPECT_EQ(extractBlue(client.framebuffer().getPixel(0, 0), fmt), 0);
}

// --- Disconnect detection ----------------------------------------------------
// The three shapes from tools/fake-rfb.ps1.

TEST_F(ClientTest, CleanCloseIsDetected) {
    server->run([](FakeRfbServer&) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        // returning closes with FIN
    });
    connect();
    EXPECT_TRUE(pumpUntil([&] { return disconnected; }));
    EXPECT_FALSE(client.isConnected());
}

TEST_F(ClientTest, AbortiveCloseIsDetected) {
    // A reset socket sets POLLHUP/POLLERR but not POLLIN on Windows. Before
    // the fix hasDataAvailable() answered "no data" forever and the client
    // only learned of the drop when its next send failed.
    server->run([](FakeRfbServer& s) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        s.reset();
    });
    connect();
    EXPECT_TRUE(pumpUntil([&] { return disconnected; }));
    EXPECT_FALSE(client.isConnected());
    EXPECT_FALSE(errors.empty());  // reported as a connection fault, not silently
}

TEST_F(ClientTest, SilentServerIsNotDeclaredDead) {
    // The healthy-server control: a peer that sends nothing is idle, not
    // gone, and must not be reported as a disconnect.
    server->run([](FakeRfbServer&) {
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
    });
    connect();
    EXPECT_FALSE(pumpUntil([&] { return disconnected; }, std::chrono::milliseconds(500)));
    EXPECT_TRUE(client.isConnected());
    EXPECT_TRUE(errors.empty());
}
