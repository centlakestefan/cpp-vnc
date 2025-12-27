#include "rfb_encoding_copyrect.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test CopyRect encoding
TEST(CopyRectEncodingTest, EncodeBasic) {
    U16 src_x = 100;
    U16 src_y = 200;
    
    std::vector<U8> encoded = encode_copyrect(src_x, src_y);
    
    // CopyRect data is 4 bytes: 2 bytes src_x + 2 bytes src_y
    EXPECT_EQ(encoded.size(), 4);
}

TEST(CopyRectEncodingTest, EncodeTopLeft) {
    U16 src_x = 0;
    U16 src_y = 0;
    
    std::vector<U8> encoded = encode_copyrect(src_x, src_y);
    
    EXPECT_EQ(encoded.size(), 4);
    
    // Verify the bytes are in network byte order (big-endian)
    Buffer buf(encoded);
    EXPECT_EQ(buf.read_u16(), 0);
    EXPECT_EQ(buf.read_u16(), 0);
}

TEST(CopyRectEncodingTest, EncodeBottomRight) {
    U16 src_x = 1919;
    U16 src_y = 1079;
    
    std::vector<U8> encoded = encode_copyrect(src_x, src_y);
    
    EXPECT_EQ(encoded.size(), 4);
    
    Buffer buf(encoded);
    EXPECT_EQ(buf.read_u16(), 1919);
    EXPECT_EQ(buf.read_u16(), 1079);
}

TEST(CopyRectEncodingTest, EncodeVariousCoordinates) {
    struct TestCase {
        U16 x, y;
    };
    
    TestCase cases[] = {
        {0, 0},
        {100, 200},
        {640, 480},
        {1024, 768},
        {1920, 1080},
        {65535, 65535} // Max U16 values
    };
    
    for (const auto& tc : cases) {
        std::vector<U8> encoded = encode_copyrect(tc.x, tc.y);
        EXPECT_EQ(encoded.size(), 4);
        
        Buffer buf(encoded);
        EXPECT_EQ(buf.read_u16(), tc.x);
        EXPECT_EQ(buf.read_u16(), tc.y);
    }
}

// Test CopyRect decoding
TEST(CopyRectEncodingTest, DecodeBasic) {
    Buffer buf;
    buf.write_u16(150);
    buf.write_u16(250);
    
    U16 src_x, src_y;
    decode_copyrect(buf.data(), src_x, src_y);
    
    EXPECT_EQ(src_x, 150);
    EXPECT_EQ(src_y, 250);
}

TEST(CopyRectEncodingTest, DecodeZeroCoordinates) {
    Buffer buf;
    buf.write_u16(0);
    buf.write_u16(0);
    
    U16 src_x, src_y;
    decode_copyrect(buf.data(), src_x, src_y);
    
    EXPECT_EQ(src_x, 0);
    EXPECT_EQ(src_y, 0);
}

TEST(CopyRectEncodingTest, DecodeMaxCoordinates) {
    Buffer buf;
    buf.write_u16(65535);
    buf.write_u16(65535);
    
    U16 src_x, src_y;
    decode_copyrect(buf.data(), src_x, src_y);
    
    EXPECT_EQ(src_x, 65535);
    EXPECT_EQ(src_y, 65535);
}

TEST(CopyRectEncodingTest, DecodeVariousCoordinates) {
    struct TestCase {
        U16 x, y;
    };
    
    TestCase cases[] = {
        {10, 20},
        {320, 240},
        {800, 600},
        {1280, 720},
        {3840, 2160}
    };
    
    for (const auto& tc : cases) {
        Buffer buf;
        buf.write_u16(tc.x);
        buf.write_u16(tc.y);
        
        U16 src_x, src_y;
        decode_copyrect(buf.data(), src_x, src_y);
        
        EXPECT_EQ(src_x, tc.x);
        EXPECT_EQ(src_y, tc.y);
    }
}

// Test round-trip encoding/decoding
TEST(CopyRectEncodingTest, RoundTripBasic) {
    U16 original_x = 42;
    U16 original_y = 84;
    
    std::vector<U8> encoded = encode_copyrect(original_x, original_y);
    
    U16 decoded_x, decoded_y;
    decode_copyrect(encoded, decoded_x, decoded_y);
    
    EXPECT_EQ(decoded_x, original_x);
    EXPECT_EQ(decoded_y, original_y);
}

TEST(CopyRectEncodingTest, RoundTripMultiple) {
    struct TestCase {
        U16 x, y;
    };
    
    TestCase cases[] = {
        {0, 0},
        {1, 1},
        {100, 200},
        {500, 500},
        {1000, 2000},
        {32767, 32767},
        {65535, 65535}
    };
    
    for (const auto& tc : cases) {
        std::vector<U8> encoded = encode_copyrect(tc.x, tc.y);
        
        U16 decoded_x, decoded_y;
        decode_copyrect(encoded, decoded_x, decoded_y);
        
        EXPECT_EQ(decoded_x, tc.x);
        EXPECT_EQ(decoded_y, tc.y);
    }
}

TEST(CopyRectEncodingTest, RoundTripRandomCoordinates) {
    // Test a variety of coordinate combinations
    for (U16 x = 0; x < 1000; x += 111) {
        for (U16 y = 0; y < 1000; y += 137) {
            std::vector<U8> encoded = encode_copyrect(x, y);
            
            U16 decoded_x, decoded_y;
            decode_copyrect(encoded, decoded_x, decoded_y);
            
            EXPECT_EQ(decoded_x, x);
            EXPECT_EQ(decoded_y, y);
        }
    }
}

// Test encoding consistency
TEST(CopyRectEncodingTest, EncodingConsistency) {
    U16 x = 123;
    U16 y = 456;
    
    // Encode multiple times
    std::vector<U8> encoded1 = encode_copyrect(x, y);
    std::vector<U8> encoded2 = encode_copyrect(x, y);
    std::vector<U8> encoded3 = encode_copyrect(x, y);
    
    // All encodings should be identical
    EXPECT_EQ(encoded1, encoded2);
    EXPECT_EQ(encoded2, encoded3);
}

// Test byte order (network byte order)
TEST(CopyRectEncodingTest, NetworkByteOrder) {
    // Encode coordinates with distinct byte patterns
    U16 x = 0x1234;
    U16 y = 0x5678;
    
    std::vector<U8> encoded = encode_copyrect(x, y);
    
    EXPECT_EQ(encoded.size(), 4);
    
    // In network byte order (big-endian):
    // 0x1234 -> 0x12, 0x34
    // 0x5678 -> 0x56, 0x78
    EXPECT_EQ(encoded[0], 0x12);
    EXPECT_EQ(encoded[1], 0x34);
    EXPECT_EQ(encoded[2], 0x56);
    EXPECT_EQ(encoded[3], 0x78);
}

TEST(CopyRectEncodingTest, DecodingNetworkByteOrder) {
    // Create data in network byte order
    std::vector<U8> data = {0x12, 0x34, 0x56, 0x78};
    
    U16 x, y;
    decode_copyrect(data, x, y);
    
    EXPECT_EQ(x, 0x1234);
    EXPECT_EQ(y, 0x5678);
}

// Test edge cases
TEST(CopyRectEncodingTest, SameSourceAndDestination) {
    // While semantically odd, should encode/decode correctly
    U16 x = 100;
    U16 y = 100;
    
    std::vector<U8> encoded = encode_copyrect(x, y);
    
    U16 decoded_x, decoded_y;
    decode_copyrect(encoded, decoded_x, decoded_y);
    
    EXPECT_EQ(decoded_x, x);
    EXPECT_EQ(decoded_y, y);
}

TEST(CopyRectEncodingTest, LargeCoordinateDifference) {
    // Source far from destination
    U16 x = 0;
    U16 y = 65535;
    
    std::vector<U8> encoded = encode_copyrect(x, y);
    
    U16 decoded_x, decoded_y;
    decode_copyrect(encoded, decoded_x, decoded_y);
    
    EXPECT_EQ(decoded_x, x);
    EXPECT_EQ(decoded_y, y);
}

// Integration test: Multiple CopyRect operations
TEST(CopyRectEncodingTest, SequenceOfOperations) {
    std::vector<std::pair<U16, U16>> operations = {
        {10, 10},   // Copy from (10, 10)
        {50, 50},   // Copy from (50, 50)
        {100, 100}, // Copy from (100, 100)
        {0, 500},   // Copy from (0, 500)
        {500, 0}    // Copy from (500, 0)
    };
    
    std::vector<std::vector<U8>> encoded_operations;
    
    // Encode all operations
    for (const auto& op : operations) {
        encoded_operations.push_back(encode_copyrect(op.first, op.second));
    }
    
    // Decode and verify
    for (size_t i = 0; i < operations.size(); i++) {
        U16 x, y;
        decode_copyrect(encoded_operations[i], x, y);
        
        EXPECT_EQ(x, operations[i].first);
        EXPECT_EQ(y, operations[i].second);
    }
}

TEST(CopyRectEncodingTest, ComparisonWithRawEncoding) {
    // CopyRect should always be 4 bytes regardless of rectangle size
    U16 x = 100;
    U16 y = 200;
    
    std::vector<U8> copyrect = encode_copyrect(x, y);
    
    // CopyRect is always 4 bytes
    EXPECT_EQ(copyrect.size(), 4);
    
    // This is much smaller than Raw encoding would be for any reasonably sized rectangle
    // For example, a 100x100 rectangle in RGB888 would be 100*100*4 = 40,000 bytes
    // CopyRect is only 4 bytes - 10,000x smaller!
}

TEST(CopyRectEncodingTest, BufferIntegration) {
    // Test that encoded data works correctly with Buffer class
    U16 x = 333;
    U16 y = 777;
    
    std::vector<U8> encoded = encode_copyrect(x, y);
    
    // Use Buffer to read back
    Buffer buf(encoded);
    EXPECT_EQ(buf.read_u16(), x);
    EXPECT_EQ(buf.read_u16(), y);
    EXPECT_EQ(buf.remaining(), 0);
}

TEST(CopyRectEncodingTest, DecodeFromBuffer) {
    // Create a buffer with CopyRect data
    Buffer buf;
    buf.write_u16(888);
    buf.write_u16(999);
    
    // Decode
    U16 x, y;
    decode_copyrect(buf.data(), x, y);
    
    EXPECT_EQ(x, 888);
    EXPECT_EQ(y, 999);
}
