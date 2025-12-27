#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

class BufferTest : public ::testing::Test {
protected:
    Buffer buffer;
};

// Test constructor and initialization
TEST_F(BufferTest, DefaultConstructor) {
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0);
    EXPECT_EQ(buffer.position(), 0);
    EXPECT_EQ(buffer.remaining(), 0);
}

TEST_F(BufferTest, ConstructorWithCapacity) {
    Buffer buf(1024);
    EXPECT_TRUE(buf.empty());
    EXPECT_EQ(buf.size(), 0);
}

TEST_F(BufferTest, ConstructorWithVector) {
    std::vector<U8> data = {1, 2, 3, 4, 5};
    Buffer buf(data);
    EXPECT_FALSE(buf.empty());
    EXPECT_EQ(buf.size(), 5);
    EXPECT_EQ(buf.remaining(), 5);
}

TEST_F(BufferTest, ConstructorWithRawData) {
    U8 data[] = {1, 2, 3, 4, 5};
    Buffer buf(data, 5);
    EXPECT_FALSE(buf.empty());
    EXPECT_EQ(buf.size(), 5);
    EXPECT_EQ(buf.remaining(), 5);
}

// Test write operations
TEST_F(BufferTest, WriteU8) {
    buffer.write_u8(0x42);
    EXPECT_EQ(buffer.size(), 1);
    EXPECT_EQ(buffer.data()[0], 0x42);
}

TEST_F(BufferTest, WriteU16) {
    buffer.write_u16(0x1234);
    EXPECT_EQ(buffer.size(), 2);
    // Should be in network byte order (big-endian)
    EXPECT_EQ(buffer.data()[0], 0x12);
    EXPECT_EQ(buffer.data()[1], 0x34);
}

TEST_F(BufferTest, WriteU32) {
    buffer.write_u32(0x12345678);
    EXPECT_EQ(buffer.size(), 4);
    // Should be in network byte order (big-endian)
    EXPECT_EQ(buffer.data()[0], 0x12);
    EXPECT_EQ(buffer.data()[1], 0x34);
    EXPECT_EQ(buffer.data()[2], 0x56);
    EXPECT_EQ(buffer.data()[3], 0x78);
}

TEST_F(BufferTest, WriteS32) {
    buffer.write_s32(-1);
    EXPECT_EQ(buffer.size(), 4);
    EXPECT_EQ(buffer.data()[0], 0xFF);
    EXPECT_EQ(buffer.data()[1], 0xFF);
    EXPECT_EQ(buffer.data()[2], 0xFF);
    EXPECT_EQ(buffer.data()[3], 0xFF);
}

TEST_F(BufferTest, WriteBytesFromPointer) {
    U8 data[] = {1, 2, 3, 4, 5};
    buffer.write_bytes(data, 5);
    EXPECT_EQ(buffer.size(), 5);
    EXPECT_EQ(buffer.data()[0], 1);
    EXPECT_EQ(buffer.data()[4], 5);
}

TEST_F(BufferTest, WriteBytesFromVector) {
    std::vector<U8> data = {1, 2, 3, 4, 5};
    buffer.write_bytes(data);
    EXPECT_EQ(buffer.size(), 5);
    EXPECT_EQ(buffer.data()[0], 1);
    EXPECT_EQ(buffer.data()[4], 5);
}

TEST_F(BufferTest, MultipleWrites) {
    buffer.write_u8(0x01);
    buffer.write_u16(0x0203);
    buffer.write_u32(0x04050607);
    EXPECT_EQ(buffer.size(), 7);
    EXPECT_EQ(buffer.data()[0], 0x01);
    EXPECT_EQ(buffer.data()[1], 0x02);
    EXPECT_EQ(buffer.data()[2], 0x03);
    EXPECT_EQ(buffer.data()[3], 0x04);
    EXPECT_EQ(buffer.data()[6], 0x07);
}

// Test read operations
TEST_F(BufferTest, ReadU8) {
    buffer.write_u8(0x42);
    buffer.reset();
    EXPECT_EQ(buffer.read_u8(), 0x42);
    EXPECT_EQ(buffer.position(), 1);
}

TEST_F(BufferTest, ReadU16) {
    buffer.write_u16(0x1234);
    buffer.reset();
    EXPECT_EQ(buffer.read_u16(), 0x1234);
    EXPECT_EQ(buffer.position(), 2);
}

TEST_F(BufferTest, ReadU32) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    EXPECT_EQ(buffer.read_u32(), 0x12345678);
    EXPECT_EQ(buffer.position(), 4);
}

TEST_F(BufferTest, ReadS32) {
    buffer.write_s32(-12345);
    buffer.reset();
    EXPECT_EQ(buffer.read_s32(), -12345);
    EXPECT_EQ(buffer.position(), 4);
}

TEST_F(BufferTest, ReadBytesToPointer) {
    U8 data[] = {1, 2, 3, 4, 5};
    buffer.write_bytes(data, 5);
    buffer.reset();
    
    U8 result[5];
    buffer.read_bytes(result, 5);
    EXPECT_EQ(buffer.position(), 5);
    for (int i = 0; i < 5; i++) {
        EXPECT_EQ(result[i], data[i]);
    }
}

TEST_F(BufferTest, ReadBytesToVector) {
    std::vector<U8> data = {1, 2, 3, 4, 5};
    buffer.write_bytes(data);
    buffer.reset();
    
    std::vector<U8> result = buffer.read_bytes(5);
    EXPECT_EQ(buffer.position(), 5);
    EXPECT_EQ(result.size(), 5);
    for (size_t i = 0; i < 5; i++) {
        EXPECT_EQ(result[i], data[i]);
    }
}

TEST_F(BufferTest, MultipleReads) {
    buffer.write_u8(0x01);
    buffer.write_u16(0x0203);
    buffer.write_u32(0x04050607);
    buffer.reset();
    
    EXPECT_EQ(buffer.read_u8(), 0x01);
    EXPECT_EQ(buffer.read_u16(), 0x0203);
    EXPECT_EQ(buffer.read_u32(), 0x04050607);
    EXPECT_EQ(buffer.position(), 7);
    EXPECT_EQ(buffer.remaining(), 0);
}

// Test peek operations
TEST_F(BufferTest, PeekU8) {
    buffer.write_u8(0x42);
    buffer.reset();
    EXPECT_EQ(buffer.peek_u8(), 0x42);
    EXPECT_EQ(buffer.position(), 0); // Position should not change
    EXPECT_EQ(buffer.peek_u8(), 0x42); // Can peek multiple times
}

TEST_F(BufferTest, PeekU16) {
    buffer.write_u16(0x1234);
    buffer.reset();
    EXPECT_EQ(buffer.peek_u16(), 0x1234);
    EXPECT_EQ(buffer.position(), 0);
}

TEST_F(BufferTest, PeekU32) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    EXPECT_EQ(buffer.peek_u32(), 0x12345678);
    EXPECT_EQ(buffer.position(), 0);
}

TEST_F(BufferTest, PeekS32) {
    buffer.write_s32(-12345);
    buffer.reset();
    EXPECT_EQ(buffer.peek_s32(), -12345);
    EXPECT_EQ(buffer.position(), 0);
}

// Test position management
TEST_F(BufferTest, SetPosition) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    buffer.set_position(2);
    EXPECT_EQ(buffer.position(), 2);
    EXPECT_EQ(buffer.remaining(), 2);
}

TEST_F(BufferTest, Skip) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    buffer.skip(2);
    EXPECT_EQ(buffer.position(), 2);
    EXPECT_EQ(buffer.read_u16(), 0x5678);
}

TEST_F(BufferTest, Reset) {
    buffer.write_u32(0x12345678);
    buffer.read_u16();
    EXPECT_EQ(buffer.position(), 2);
    buffer.reset();
    EXPECT_EQ(buffer.position(), 0);
}

// Test buffer state
TEST_F(BufferTest, SizeAndRemaining) {
    buffer.write_u32(0x12345678);
    EXPECT_EQ(buffer.size(), 4);
    EXPECT_EQ(buffer.remaining(), 4);
    
    buffer.reset();
    buffer.read_u16();
    EXPECT_EQ(buffer.size(), 4);
    EXPECT_EQ(buffer.remaining(), 2);
}

TEST_F(BufferTest, HasRemaining) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    
    EXPECT_TRUE(buffer.has_remaining(4));
    EXPECT_FALSE(buffer.has_remaining(5));
    
    buffer.read_u16();
    EXPECT_TRUE(buffer.has_remaining(2));
    EXPECT_FALSE(buffer.has_remaining(3));
}

TEST_F(BufferTest, Empty) {
    EXPECT_TRUE(buffer.empty());
    buffer.write_u8(1);
    EXPECT_FALSE(buffer.empty());
}

// Test buffer manipulation
TEST_F(BufferTest, Clear) {
    buffer.write_u32(0x12345678);
    buffer.reset();
    buffer.read_u16();
    
    buffer.clear();
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.size(), 0);
    EXPECT_EQ(buffer.position(), 0);
    EXPECT_EQ(buffer.remaining(), 0);
}

TEST_F(BufferTest, Reserve) {
    buffer.reserve(1024);
    // Reserve doesn't change size, just capacity
    EXPECT_EQ(buffer.size(), 0);
}

TEST_F(BufferTest, Resize) {
    buffer.resize(10);
    EXPECT_EQ(buffer.size(), 10);
    EXPECT_EQ(buffer.remaining(), 10);
}

// Test error handling
TEST_F(BufferTest, ReadBeyondEnd) {
    buffer.write_u8(0x01);
    buffer.reset();
    buffer.read_u8();
    
    // Reading beyond end should throw
    EXPECT_THROW(buffer.read_u8(), std::runtime_error);
}

TEST_F(BufferTest, PeekBeyondEnd) {
    buffer.write_u8(0x01);
    buffer.reset();
    buffer.read_u8();
    
    // Peeking beyond end should throw
    EXPECT_THROW(buffer.peek_u8(), std::runtime_error);
}

TEST_F(BufferTest, SetPositionBeyondEnd) {
    buffer.write_u8(0x01);
    
    // Setting position beyond end should throw
    EXPECT_THROW(buffer.set_position(10), std::runtime_error);
}

// Test byte order conversion utilities
TEST(ByteOrderTest, ToNetworkU16) {
    U16 value = 0x1234;
    U16 network = byte_order::to_network_u16(value);
    // On little-endian, should be swapped; on big-endian, should be same
    #if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        EXPECT_EQ(network, 0x3412);
    #else
        EXPECT_EQ(network, 0x1234);
    #endif
}

TEST(ByteOrderTest, FromNetworkU16) {
    U16 network = 0x1234; // Big-endian representation
    U16 host = byte_order::from_network_u16(network);
    // Should convert from big-endian to host byte order
    U16 expected = 0x1234; // Expecting this after proper conversion
    // After to_network and from_network, should get back original
    EXPECT_EQ(byte_order::from_network_u16(byte_order::to_network_u16(expected)), expected);
}

TEST(ByteOrderTest, ToNetworkU32) {
    U32 value = 0x12345678;
    U32 network = byte_order::to_network_u32(value);
    #if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        EXPECT_EQ(network, 0x78563412);
    #else
        EXPECT_EQ(network, 0x12345678);
    #endif
}

TEST(ByteOrderTest, FromNetworkU32) {
    U32 value = 0x12345678;
    // Round-trip test
    EXPECT_EQ(byte_order::from_network_u32(byte_order::to_network_u32(value)), value);
}

TEST(ByteOrderTest, ToNetworkS32) {
    S32 value = -12345;
    S32 network = byte_order::to_network_s32(value);
    // Round-trip test
    EXPECT_EQ(byte_order::from_network_s32(network), value);
}

TEST(ByteOrderTest, FromNetworkS32) {
    S32 value = -987654321;
    EXPECT_EQ(byte_order::from_network_s32(byte_order::to_network_s32(value)), value);
}

// Test data access
TEST_F(BufferTest, RawDataConst) {
    buffer.write_u32(0x12345678);
    const Buffer& const_buffer = buffer;
    const U8* data = const_buffer.raw_data();
    EXPECT_EQ(data[0], 0x12);
    EXPECT_EQ(data[3], 0x78);
}

TEST_F(BufferTest, RawDataMutable) {
    buffer.write_u32(0x12345678);
    U8* data = buffer.raw_data();
    data[0] = 0xFF;
    buffer.reset();
    EXPECT_EQ(buffer.read_u8(), 0xFF);
}

TEST_F(BufferTest, DataVector) {
    buffer.write_u32(0x12345678);
    const std::vector<U8>& data = buffer.data();
    EXPECT_EQ(data.size(), 4);
    EXPECT_EQ(data[0], 0x12);
    EXPECT_EQ(data[3], 0x78);
}
