#include "rfb_websocket.hpp"
#include <gtest/gtest.h>

using namespace rfb;

TEST(WebSocketTransportTest, Construction) {
    WebSocketTransport transport;
    EXPECT_FALSE(transport.is_connected());
    EXPECT_EQ(transport.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, StateAfterClose) {
    WebSocketTransport transport;
    transport.close();
    EXPECT_FALSE(transport.is_connected());
    EXPECT_EQ(transport.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, SendWithoutConnection) {
    WebSocketTransport transport;
    Buffer buf;
    buf.write_u8(42);
    EXPECT_THROW(transport.send(buf), WebSocketException);
}

TEST(WebSocketTransportTest, ReceiveWithoutConnection) {
    WebSocketTransport transport;
    Buffer buf;
    EXPECT_THROW(transport.receive(buf, 1), WebSocketException);
}

TEST(WebSocketTransportTest, PeerAddressWhenDisconnected) {
    WebSocketTransport transport;
    EXPECT_EQ(transport.peer_address(), "");
}

TEST(WebSocketTransportTest, HasDataAvailableWhenDisconnected) {
    WebSocketTransport transport;
    EXPECT_FALSE(transport.has_data_available());
}

TEST(WebSocketTransportTest, SetBlockingWithoutConnection) {
    WebSocketTransport transport;
    EXPECT_THROW(transport.set_blocking(false), WebSocketException);
}

TEST(WebSocketTransportTest, MoveConstruction) {
    WebSocketTransport transport1;
    WebSocketTransport transport2(std::move(transport1));
    EXPECT_FALSE(transport2.is_connected());
    EXPECT_EQ(transport2.state(), WebSocketState::Disconnected);
}

TEST(WebSocketTransportTest, MoveAssignment) {
    WebSocketTransport transport1;
    WebSocketTransport transport2;
    transport2 = std::move(transport1);
    EXPECT_FALSE(transport2.is_connected());
    EXPECT_EQ(transport2.state(), WebSocketState::Disconnected);
}

// Factory function test
TEST(WebSocketTransportTest, CreateTransportFactory) {
    auto transport = create_transport(TransportType::WEBSOCKET);
    EXPECT_NE(transport, nullptr);
    EXPECT_FALSE(transport->is_connected());
}
