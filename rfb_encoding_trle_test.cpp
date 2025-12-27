#include "rfb_encoding_trle.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test TRLE encoding with solid color tile
TEST(TRLEEncodingTest, EncodeSolidColor16x16) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x16 tile, all red (exactly one tile)
    std::vector<U32> pixels(256, 0xFF0000);
    
    std::vector<U8> encoded = encode_trle(pixels, 16, 16, format);
    
    // TRLE should compress solid colors very efficiently
    EXPECT_LT(encoded.size(), 100);
}

TEST(TRLEEncodingTest, EncodeSolidColor32x32) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x32 pixels = 2x2 tiles, all same color
    std::vector<U32> pixels(1024, 0x00FF00);
    
    std::vector<U8> encoded = encode_trle(pixels, 32, 32, format);
    
    // Should compress extremely well
    EXPECT_LT(encoded.size(), 200);
}

TEST(TRLEEncodingTest, EncodeMultipleTiles) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x16 = 2 horizontal tiles with different colors
    std::vector<U32> pixels;
    for (int i = 0; i < 256; i++) pixels.push_back(0xFF0000); // Red tile
    for (int i = 0; i < 256; i++) pixels.push_back(0x0000FF); // Blue tile
    
    std::vector<U8> encoded = encode_trle(pixels, 32, 16, format);
    
    EXPECT_GT(encoded.size(), 0);
    EXPECT_LT(encoded.size(), 1024); // Should be less than raw
}

TEST(TRLEEncodingTest, EncodeTwoColorPattern) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x16 with two colors (should use palette encoding)
    std::vector<U32> pixels;
    for (int i = 0; i < 256; i++) {
        pixels.push_back(i % 2 ? 0xFFFFFF : 0x000000);
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 16, 16, format);
    
    // Palette encoding should be efficient
    EXPECT_LT(encoded.size(), 400);
}

TEST(TRLEEncodingTest, EncodeRunLength) {
    PixelFormat format = pixel_format_rgb888();
    
    // Create runs of same color
    std::vector<U32> pixels;
    for (int run = 0; run < 16; run++) {
        U32 color = run * 0x111111;
        for (int i = 0; i < 16; i++) {
            pixels.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 16, 16, format);
    
    // Run-length encoding should be efficient
    EXPECT_LT(encoded.size(), 400);
}

// Test TRLE decoding
TEST(TRLEEncodingTest, DecodeSolidColor) {
    PixelFormat format = pixel_format_rgb888();
    
    // Encode and decode solid color
    std::vector<U32> original(256, 0xFF0000);
    
    std::vector<U8> encoded = encode_trle(original, 16, 16, format);
    std::vector<U32> decoded = decode_trle(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), 256);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0xFF0000);
    }
}

// Test round-trip encoding/decoding
TEST(TRLEEncodingTest, RoundTripSolidColor) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> original(256, 0x123456);
    
    std::vector<U8> encoded = encode_trle(original, 16, 16, format);
    std::vector<U32> decoded = decode_trle(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(TRLEEncodingTest, RoundTripMultipleTiles) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x32 = 4 tiles with different colors
    std::vector<U32> original;
    for (int tile = 0; tile < 4; tile++) {
        U32 color = tile * 0x111111;
        for (int i = 0; i < 256; i++) {
            original.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encode_trle(original, 32, 32, format);
    std::vector<U32> decoded = decode_trle(encoded, 32, 32, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(TRLEEncodingTest, RoundTripNonAligned) {
    PixelFormat format = pixel_format_rgb888();
    
    // 20x20 - partial tiles
    std::vector<U32> original;
    for (int y = 0; y < 20; y++) {
        for (int x = 0; x < 20; x++) {
            original.push_back((x + y) * 0x111111);
        }
    }
    
    std::vector<U8> encoded = encode_trle(original, 20, 20, format);
    std::vector<U32> decoded = decode_trle(encoded, 20, 20, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(TRLEEncodingTest, RoundTripCheckerboard) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x16 checkerboard pattern
    std::vector<U32> original;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            original.push_back((x + y) % 2 ? 0xFFFFFF : 0x000000);
        }
    }
    
    std::vector<U8> encoded = encode_trle(original, 16, 16, format);
    std::vector<U32> decoded = decode_trle(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(TRLEEncodingTest, RoundTripRGB565) {
    PixelFormat format = pixel_format_rgb565();
    
    // 16x16 in RGB565 format
    std::vector<U32> original;
    for (int i = 0; i < 256; i++) {
        U16 r = (i % 32);
        U16 g = ((i / 2) % 64);
        U16 b = (i % 32);
        original.push_back(create_pixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encode_trle(original, 16, 16, format);
    std::vector<U32> decoded = decode_trle(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(TRLEEncodingTest, RoundTripRGB8) {
    PixelFormat format = pixel_format_rgb8();
    
    // 16x16 in RGB8 format
    std::vector<U32> original;
    for (int i = 0; i < 256; i++) {
        U16 r = (i % 8);
        U16 g = ((i / 8) % 8);
        U16 b = (i / 64);
        original.push_back(create_pixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encode_trle(original, 16, 16, format);
    std::vector<U32> decoded = decode_trle(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

// Test compression efficiency
TEST(TRLEEncodingTest, CompressionSolidColor) {
    PixelFormat format = pixel_format_rgb888();
    
    // Large solid color area
    std::vector<U32> pixels(1024, 0xFF0000); // 32x32 pixels
    
    std::vector<U8> encoded = encode_trle(pixels, 32, 32, format);
    
    // Should compress very well
    // Raw would be 4096 bytes
    EXPECT_LT(encoded.size(), 500);
}

TEST(TRLEEncodingTest, CompressionPalettePattern) {
    PixelFormat format = pixel_format_rgb888();
    
    // Pattern with limited colors (good for palette)
    std::vector<U32> pixels;
    U32 palette[] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00};
    for (int i = 0; i < 256; i++) {
        pixels.push_back(palette[i % 4]);
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 16, 16, format);
    
    // Palette encoding should be efficient
    EXPECT_LT(encoded.size(), 512);
}

// Test edge cases
TEST(TRLEEncodingTest, SinglePixel) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0xFF0000};
    
    std::vector<U8> encoded = encode_trle(pixels, 1, 1, format);
    std::vector<U32> decoded = decode_trle(encoded, 1, 1, format);
    
    EXPECT_EQ(decoded.size(), 1);
    EXPECT_EQ(decoded[0], 0xFF0000);
}

TEST(TRLEEncodingTest, SingleRow) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 20; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 20, 1, format);
    std::vector<U32> decoded = decode_trle(encoded, 20, 1, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(TRLEEncodingTest, SingleColumn) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 20; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 1, 20, format);
    std::vector<U32> decoded = decode_trle(encoded, 1, 20, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(TRLEEncodingTest, LargeRectangle) {
    PixelFormat format = pixel_format_rgb888();
    
    // 64x64 = 4x4 grid of tiles
    std::vector<U32> pixels;
    for (int ty = 0; ty < 4; ty++) {
        for (int row = 0; row < 16; row++) {
            for (int tx = 0; tx < 4; tx++) {
                U32 color = (tx + ty * 4) * 0x111111;
                for (int col = 0; col < 16; col++) {
                    pixels.push_back(color);
                }
            }
        }
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 64, 64, format);
    std::vector<U32> decoded = decode_trle(encoded, 64, 64, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(TRLEEncodingTest, GradientPattern) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x32 gradient
    std::vector<U32> pixels;
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            U8 intensity = (x + y) * 4;
            U32 color = (intensity << 16) | (intensity << 8) | intensity;
            pixels.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 32, 32, format);
    std::vector<U32> decoded = decode_trle(encoded, 32, 32, format);
    
    EXPECT_EQ(decoded, pixels);
}

// Test consistency
TEST(TRLEEncodingTest, EncodingConsistency) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(256, 0x808080);
    
    // Encode multiple times
    std::vector<U8> encoded1 = encode_trle(pixels, 16, 16, format);
    std::vector<U8> encoded2 = encode_trle(pixels, 16, 16, format);
    std::vector<U8> encoded3 = encode_trle(pixels, 16, 16, format);
    
    // All encodings should be identical
    EXPECT_EQ(encoded1, encoded2);
    EXPECT_EQ(encoded2, encoded3);
}

// Integration tests
TEST(TRLEEncodingTest, ComplexPattern) {
    PixelFormat format = pixel_format_rgb888();
    
    // Create a complex pattern with regions of different characteristics
    std::vector<U32> pixels(1024, 0x000000);
    
    // Solid region (good for solid encoding)
    for (int i = 0; i < 256; i++) {
        pixels[i] = 0xFF0000;
    }
    
    // Two-color region (good for palette)
    for (int i = 256; i < 512; i++) {
        pixels[i] = (i % 2) ? 0x00FF00 : 0x0000FF;
    }
    
    // Gradient region
    for (int i = 512; i < 768; i++) {
        U8 intensity = i - 512;
        pixels[i] = (intensity << 16) | (intensity << 8) | intensity;
    }
    
    std::vector<U8> encoded = encode_trle(pixels, 32, 32, format);
    std::vector<U32> decoded = decode_trle(encoded, 32, 32, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(TRLEEncodingTest, MultipleEncodings) {
    PixelFormat format = pixel_format_rgb888();
    
    // Test several different sizes
    std::vector<std::pair<U16, U16>> sizes = {
        {16, 16},
        {32, 16},
        {16, 32},
        {20, 20},
        {48, 48}
    };
    
    for (const auto& size : sizes) {
        std::vector<U32> pixels(size.first * size.second, 0xFF00FF);
        
        std::vector<U8> encoded = encode_trle(pixels, size.first, size.second, format);
        std::vector<U32> decoded = decode_trle(encoded, size.first, size.second, format);
        
        EXPECT_EQ(decoded, pixels);
    }
}
