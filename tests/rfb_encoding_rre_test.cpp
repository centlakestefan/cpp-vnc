#include "rfb_encoding_rre.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

namespace {
// Pixel values on the wire follow the pixel format's byte order, which for
// the RGB888 preset is little-endian; Buffer::writeU32 is big-endian
// (network order), which is right for protocol fields but not for pixels.
void writePixelLE(Buffer& buf, U32 pixel) {
    buf.writeU8(static_cast<U8>(pixel & 0xFF));
    buf.writeU8(static_cast<U8>((pixel >> 8) & 0xFF));
    buf.writeU8(static_cast<U8>((pixel >> 16) & 0xFF));
    buf.writeU8(static_cast<U8>((pixel >> 24) & 0xFF));
}
}  // namespace

// Test RRE encoding with solid color (no subrectangles)
TEST(RREEncodingTest, EncodeSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    
    // 10x10 rectangle, all red
    std::vector<U32> pixels(100, 0xFF0000);
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    
    // Should contain: 4 bytes background + 4 bytes count (0) = 8 bytes minimum
    EXPECT_GE(encoded.size(), 8);
}

TEST(RREEncodingTest, EncodeTwoColors) {
    PixelFormat format = pixelFormatRgb888();
    
    // 10x10 rectangle: top half red, bottom half blue
    std::vector<U32> pixels;
    for (int i = 0; i < 50; i++) pixels.push_back(0xFF0000); // Red
    for (int i = 0; i < 50; i++) pixels.push_back(0x0000FF); // Blue
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    
    // Should be smaller than raw encoding
    // Raw would be 400 bytes, RRE should be much less
    EXPECT_LT(encoded.size(), 400);
}

TEST(RREEncodingTest, EncodeMultipleSubrectangles) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create a pattern with multiple distinct regions
    std::vector<U32> pixels(100, 0x000000); // Black background
    
    // Add a red square in top-left
    for (int y = 0; y < 3; y++) {
        for (int x = 0; x < 3; x++) {
            pixels[y * 10 + x] = 0xFF0000;
        }
    }
    
    // Add a green square in bottom-right
    for (int y = 7; y < 10; y++) {
        for (int x = 7; x < 10; x++) {
            pixels[y * 10 + x] = 0x00FF00;
        }
    }
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    
    // Should encode efficiently with subrectangles
    EXPECT_LT(encoded.size(), 400); // Less than raw encoding
}

TEST(RREEncodingTest, EncodeSinglePixelDifferent) {
    PixelFormat format = pixelFormatRgb888();
    
    // All black except one white pixel
    std::vector<U32> pixels(100, 0x000000);
    pixels[55] = 0xFFFFFF; // One white pixel in the middle
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    
    // Should be very compact: background + 1 subrectangle
    EXPECT_LT(encoded.size(), 100);
}

// Test RRE decoding
TEST(RREEncodingTest, DecodeSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    
    // Manually create RRE data for solid red rectangle
    Buffer buf;
    
    // Number of subrectangles (0), then background pixel (red) -- RFC 6143 7.7.3
    buf.writeU32(0);
    writePixelLE(buf, 0xFF0000);
    
    std::vector<U32> decoded = decodeRre(buf.data(), 10, 10, format);
    
    EXPECT_EQ(decoded.size(), 100);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0xFF0000);
    }
}

TEST(RREEncodingTest, DecodeWithSubrectangles) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create RRE data: black background with one red subrectangle
    Buffer buf;
    
    // Number of subrectangles (1), then background pixel (black)
    buf.writeU32(1);
    writePixelLE(buf, 0x000000);
    
    // Subrectangle: red, at (2,2), size 3x3
    writePixelLE(buf, 0xFF0000); // pixel value
    buf.writeU16(2);        // x
    buf.writeU16(2);        // y
    buf.writeU16(3);        // width
    buf.writeU16(3);        // height
    
    std::vector<U32> decoded = decodeRre(buf.data(), 10, 10, format);
    
    EXPECT_EQ(decoded.size(), 100);
    
    // Verify the red subrectangle
    for (int y = 2; y < 5; y++) {
        for (int x = 2; x < 5; x++) {
            EXPECT_EQ(decoded[y * 10 + x], 0xFF0000);
        }
    }
    
    // Verify background outside subrectangle
    EXPECT_EQ(decoded[0], 0x000000);
    EXPECT_EQ(decoded[11], 0x000000);
}

// Test round-trip encoding/decoding
TEST(RREEncodingTest, RoundTripSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> original(100, 0x123456);
    
    std::vector<U8> encoded = encodeRre(original, 10, 10, format);
    std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(RREEncodingTest, RoundTripComplexPattern) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create a checkerboard pattern
    std::vector<U32> original;
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 10; x++) {
            original.push_back((x + y) % 2 ? 0xFFFFFF : 0x000000);
        }
    }
    
    std::vector<U8> encoded = encodeRre(original, 10, 10, format);
    std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(RREEncodingTest, RoundTripHorizontalBands) {
    PixelFormat format = pixelFormatRgb888();
    
    // Horizontal color bands
    std::vector<U32> original;
    for (int y = 0; y < 10; y++) {
        U32 color = (y * 0x111111) & 0xFFFFFF;
        for (int x = 0; x < 10; x++) {
            original.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encodeRre(original, 10, 10, format);
    std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(RREEncodingTest, RoundTripRGB565) {
    PixelFormat format = pixelFormatRgb565();
    
    // Create pattern in RGB565
    std::vector<U32> original;
    for (int i = 0; i < 64; i++) {
        U16 r = (i % 32);
        U16 g = ((i / 2) % 64);
        U16 b = (i % 32);
        original.push_back(createPixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encodeRre(original, 8, 8, format);
    std::vector<U32> decoded = decodeRre(encoded, 8, 8, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

// Test compression efficiency
TEST(RREEncodingTest, CompressionVsRaw) {
    PixelFormat format = pixelFormatRgb888();
    
    // Solid color should compress very well
    std::vector<U32> solid(100, 0xFF0000);
    std::vector<U8> rre_solid = encodeRre(solid, 10, 10, format);
    
    // Raw encoding would be 400 bytes (100 pixels * 4 bytes)
    // RRE should be just 8 bytes (4 background + 4 count)
    EXPECT_LT(rre_solid.size(), 50);
}

TEST(RREEncodingTest, CompressionSimplePattern) {
    PixelFormat format = pixelFormatRgb888();
    
    // Two-color pattern should also compress well
    std::vector<U32> two_color;
    for (int i = 0; i < 100; i++) {
        two_color.push_back(i < 50 ? 0xFF0000 : 0x0000FF);
    }
    
    std::vector<U8> rre_encoded = encodeRre(two_color, 10, 10, format);
    
    // Should be much smaller than 400 bytes
    EXPECT_LT(rre_encoded.size(), 200);
}

// Test edge cases
TEST(RREEncodingTest, SinglePixel) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels = {0xFF0000};
    
    std::vector<U8> encoded = encodeRre(pixels, 1, 1, format);
    std::vector<U32> decoded = decodeRre(encoded, 1, 1, format);
    
    EXPECT_EQ(decoded.size(), 1);
    EXPECT_EQ(decoded[0], 0xFF0000);
}

TEST(RREEncodingTest, SingleRow) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels = {0xFF0000, 0x00FF00, 0x0000FF};
    
    std::vector<U8> encoded = encodeRre(pixels, 3, 1, format);
    std::vector<U32> decoded = decodeRre(encoded, 3, 1, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(RREEncodingTest, SingleColumn) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels = {0xFF0000, 0x00FF00, 0x0000FF};
    
    std::vector<U8> encoded = encodeRre(pixels, 1, 3, format);
    std::vector<U32> decoded = decodeRre(encoded, 1, 3, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(RREEncodingTest, LargeRectangle) {
    PixelFormat format = pixelFormatRgb888();
    
    // 100x100 solid color
    std::vector<U32> pixels(10000, 0x808080);
    
    std::vector<U8> encoded = encodeRre(pixels, 100, 100, format);
    
    // Should compress extremely well (just background, no subrects)
    EXPECT_LT(encoded.size(), 1000);
    
    std::vector<U32> decoded = decodeRre(encoded, 100, 100, format);
    EXPECT_EQ(decoded.size(), 10000);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0x808080);
    }
}

TEST(RREEncodingTest, AllDifferentPixels) {
    PixelFormat format = pixelFormatRgb888();
    
    // Worst case: every pixel is different
    std::vector<U32> pixels;
    for (U32 i = 0; i < 100; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded, pixels);
}

// Test RRESubrect structure
TEST(RRESubrectTest, Initialization) {
    RRESubrect rect;
    rect.pixelValue = 0xFF0000;
    rect.x = 10;
    rect.y = 20;
    rect.width = 30;
    rect.height = 40;
    
    EXPECT_EQ(rect.pixelValue, 0xFF0000);
    EXPECT_EQ(rect.x, 10);
    EXPECT_EQ(rect.y, 20);
    EXPECT_EQ(rect.width, 30);
    EXPECT_EQ(rect.height, 40);
}

// Integration tests
TEST(RREEncodingTest, MultipleEncodings) {
    PixelFormat format = pixelFormatRgb888();
    
    // Encode several different patterns
    std::vector<std::vector<U32>> patterns = {
        std::vector<U32>(100, 0xFF0000),  // Solid red
        std::vector<U32>(100, 0x00FF00),  // Solid green
        std::vector<U32>(100, 0x0000FF)   // Solid blue
    };
    
    for (const auto& pattern : patterns) {
        std::vector<U8> encoded = encodeRre(pattern, 10, 10, format);
        std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
        
        EXPECT_EQ(decoded, pattern);
    }
}

TEST(RREEncodingTest, GradientPattern) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create a gradient
    std::vector<U32> pixels;
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 10; x++) {
            U8 intensity = (x + y) * 12;
            U32 color = (intensity << 16) | (intensity << 8) | intensity;
            pixels.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encodeRre(pixels, 10, 10, format);
    std::vector<U32> decoded = decodeRre(encoded, 10, 10, format);
    
    EXPECT_EQ(decoded, pixels);
}
