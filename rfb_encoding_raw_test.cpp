#include "rfb_encoding_raw.hpp"
#include "rfb_pixel_format.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test Raw encoding
TEST(RawEncodingTest, EncodeSinglePixelRGB888) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0xFF0000}; // One red pixel
    
    std::vector<U8> encoded = encode_raw(pixels, 1, 1, format);
    
    // RGB888 uses 4 bytes per pixel
    EXPECT_EQ(encoded.size(), 4);
}

TEST(RawEncodingTest, Encode2x2PixelsRGB888) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {
        0xFF0000, 0x00FF00,  // Red, Green
        0x0000FF, 0xFFFFFF   // Blue, White
    };
    
    std::vector<U8> encoded = encode_raw(pixels, 2, 2, format);
    
    // 2x2 pixels * 4 bytes = 16 bytes
    EXPECT_EQ(encoded.size(), 16);
}

TEST(RawEncodingTest, Encode10x10PixelsRGB888) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(100, 0x808080); // 100 gray pixels
    
    std::vector<U8> encoded = encode_raw(pixels, 10, 10, format);
    
    // 100 pixels * 4 bytes = 400 bytes
    EXPECT_EQ(encoded.size(), 400);
}

TEST(RawEncodingTest, EncodeSinglePixelRGB565) {
    PixelFormat format = pixel_format_rgb565();
    std::vector<U32> pixels = {0xFFFF}; // One white pixel
    
    std::vector<U8> encoded = encode_raw(pixels, 1, 1, format);
    
    // RGB565 uses 2 bytes per pixel
    EXPECT_EQ(encoded.size(), 2);
}

TEST(RawEncodingTest, EncodeVariousColorsRGB888) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {
        0xFF0000,  // Red
        0x00FF00,  // Green
        0x0000FF,  // Blue
        0xFFFF00,  // Yellow
        0xFF00FF,  // Magenta
        0x00FFFF   // Cyan
    };
    
    std::vector<U8> encoded = encode_raw(pixels, 6, 1, format);
    
    EXPECT_EQ(encoded.size(), 24); // 6 pixels * 4 bytes
}

// Test Raw decoding
TEST(RawEncodingTest, DecodeSinglePixelRGB888) {
    PixelFormat format = pixel_format_rgb888();
    
    // Manually create encoded data for red pixel
    std::vector<U8> encoded = {0x00, 0x00, 0xFF, 0x00}; // R=FF, G=00, B=00 (little endian)
    
    std::vector<U32> decoded = decode_raw(encoded, 1, 1, format);
    
    EXPECT_EQ(decoded.size(), 1);
    // Check that red component is extracted correctly
    U16 red = extract_red(decoded[0], format);
    EXPECT_EQ(red, 0xFF);
}

TEST(RawEncodingTest, Decode2x2PixelsRGB888) {
    PixelFormat format = pixel_format_rgb888();
    
    // 2x2 pixels of different colors
    std::vector<U8> encoded(16, 0);
    // Fill with some pattern (implementation-specific byte order)
    
    std::vector<U32> decoded = decode_raw(encoded, 2, 2, format);
    
    EXPECT_EQ(decoded.size(), 4);
}

TEST(RawEncodingTest, Decode10x10PixelsRGB565) {
    PixelFormat format = pixel_format_rgb565();
    
    // 10x10 pixels, 2 bytes each = 200 bytes
    std::vector<U8> encoded(200, 0xFF);
    
    std::vector<U32> decoded = decode_raw(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded.size(), 100);
}

// Test round-trip encoding/decoding
TEST(RawEncodingTest, RoundTripRGB888) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> original = {
        0xFF0000, 0x00FF00, 0x0000FF,
        0xFFFF00, 0xFF00FF, 0x00FFFF
    };
    
    std::vector<U8> encoded = encode_raw(original, 3, 2, format);
    std::vector<U32> decoded = decode_raw(encoded, 3, 2, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(RawEncodingTest, RoundTripRGB565) {
    PixelFormat format = pixel_format_rgb565();
    
    // Create pixels in RGB565 format
    std::vector<U32> original;
    for (int i = 0; i < 10; i++) {
        original.push_back(create_pixel(i * 3, i * 6, i * 3, format));
    }
    
    std::vector<U8> encoded = encode_raw(original, 10, 1, format);
    std::vector<U32> decoded = decode_raw(encoded, 10, 1, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(RawEncodingTest, RoundTripRGB8) {
    PixelFormat format = pixel_format_rgb8();
    std::vector<U32> original(64, 0);
    
    // Fill with various colors in RGB8 range
    for (size_t i = 0; i < 64; i++) {
        U16 r = (i % 8);        // 0-7
        U16 g = ((i / 8) % 8);  // 0-7
        U16 b = (i / 64);       // 0-3
        original[i] = create_pixel(r, g, b, format);
    }
    
    std::vector<U8> encoded = encode_raw(original, 8, 8, format);
    std::vector<U32> decoded = decode_raw(encoded, 8, 8, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

// Test with large data
TEST(RawEncodingTest, LargeFramebufferRGB888) {
    PixelFormat format = pixel_format_rgb888();
    
    // 1920x1080 framebuffer
    size_t pixel_count = 1920 * 1080;
    std::vector<U32> pixels(pixel_count, 0x808080);
    
    std::vector<U8> encoded = encode_raw(pixels, 1920, 1080, format);
    
    // 1920*1080*4 = 8,294,400 bytes
    EXPECT_EQ(encoded.size(), pixel_count * 4);
    
    std::vector<U32> decoded = decode_raw(encoded, 1920, 1080, format);
    EXPECT_EQ(decoded.size(), pixel_count);
}

// Test edge cases
TEST(RawEncodingTest, SingleRow) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0xFF0000, 0x00FF00, 0x0000FF};
    
    std::vector<U8> encoded = encode_raw(pixels, 3, 1, format);
    std::vector<U32> decoded = decode_raw(encoded, 3, 1, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(RawEncodingTest, SingleColumn) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0xFF0000, 0x00FF00, 0x0000FF};
    
    std::vector<U8> encoded = encode_raw(pixels, 1, 3, format);
    std::vector<U32> decoded = decode_raw(encoded, 1, 3, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(RawEncodingTest, BlackPixels) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(100, 0x000000);
    
    std::vector<U8> encoded = encode_raw(pixels, 10, 10, format);
    std::vector<U32> decoded = decode_raw(encoded, 10, 10, format);
    
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0x000000);
    }
}

TEST(RawEncodingTest, WhitePixels) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(100, 0xFFFFFF);
    
    std::vector<U8> encoded = encode_raw(pixels, 10, 10, format);
    std::vector<U32> decoded = decode_raw(encoded, 10, 10, format);
    
    for (U32 pixel : decoded) {
        // Extract components and check they're at maximum
        EXPECT_EQ(extract_red(pixel, format), 255);
        EXPECT_EQ(extract_green(pixel, format), 255);
        EXPECT_EQ(extract_blue(pixel, format), 255);
    }
}

// Test different pixel formats in sequence
TEST(RawEncodingTest, MultiplePixelFormats) {
    std::vector<U32> original = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF};
    
    // Test with RGB888
    {
        PixelFormat format = pixel_format_rgb888();
        std::vector<U8> encoded = encode_raw(original, 2, 2, format);
        std::vector<U32> decoded = decode_raw(encoded, 2, 2, format);
        EXPECT_EQ(decoded.size(), 4);
    }
    
    // Test with RGB565
    {
        PixelFormat format = pixel_format_rgb565();
        // Convert pixels to RGB565 format first
        std::vector<U32> converted;
        for (U32 pixel : original) {
            converted.push_back(convert_pixel(pixel, pixel_format_rgb888(), format));
        }
        std::vector<U8> encoded = encode_raw(converted, 2, 2, format);
        std::vector<U32> decoded = decode_raw(encoded, 2, 2, format);
        EXPECT_EQ(decoded.size(), 4);
    }
}

// Test consistency
TEST(RawEncodingTest, EncodingConsistency) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0x123456, 0x789ABC, 0xDEF012};
    
    // Encode multiple times
    std::vector<U8> encoded1 = encode_raw(pixels, 3, 1, format);
    std::vector<U8> encoded2 = encode_raw(pixels, 3, 1, format);
    std::vector<U8> encoded3 = encode_raw(pixels, 3, 1, format);
    
    // All encodings should be identical
    EXPECT_EQ(encoded1, encoded2);
    EXPECT_EQ(encoded2, encoded3);
}

TEST(RawEncodingTest, RowMajorOrder) {
    PixelFormat format = pixel_format_rgb888();
    
    // Create a 3x2 rectangle with distinct pixels
    std::vector<U32> pixels = {
        1, 2, 3,  // First row
        4, 5, 6   // Second row
    };
    
    std::vector<U8> encoded = encode_raw(pixels, 3, 2, format);
    std::vector<U32> decoded = decode_raw(encoded, 3, 2, format);
    
    // Verify row-major order is preserved
    EXPECT_EQ(decoded[0], 1); // (0,0)
    EXPECT_EQ(decoded[1], 2); // (1,0)
    EXPECT_EQ(decoded[2], 3); // (2,0)
    EXPECT_EQ(decoded[3], 4); // (0,1)
    EXPECT_EQ(decoded[4], 5); // (1,1)
    EXPECT_EQ(decoded[5], 6); // (2,1)
}
