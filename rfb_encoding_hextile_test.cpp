#include "rfb_encoding_hextile.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test Hextile constants
TEST(HextileEncodingTest, SubencodingMaskConstants) {
    EXPECT_EQ(HEXTILE_RAW, 1);
    EXPECT_EQ(HEXTILE_BACKGROUND_SPECIFIED, 2);
    EXPECT_EQ(HEXTILE_FOREGROUND_SPECIFIED, 4);
    EXPECT_EQ(HEXTILE_ANY_SUBRECTS, 8);
    EXPECT_EQ(HEXTILE_SUBRECTS_COLORED, 16);
}

// Test Hextile encoding with solid color (single tile)
TEST(HextileEncodingTest, EncodeSolidColor16x16) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x16 tile, all red (exactly one tile)
    std::vector<U32> pixels(256, 0xFF0000);
    
    std::vector<U8> encoded = encode_hextile(pixels, 16, 16, format);
    
    // Should be compact (just background, no subrects)
    EXPECT_LT(encoded.size(), 100);
}

TEST(HextileEncodingTest, EncodeSolidColor32x32) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x32 pixels = 2x2 tiles, all same color
    std::vector<U32> pixels(1024, 0x00FF00);
    
    std::vector<U8> encoded = encode_hextile(pixels, 32, 32, format);
    
    // Should compress well - same background for all tiles
    EXPECT_LT(encoded.size(), 200);
}

TEST(HextileEncodingTest, EncodeMultipleTiles) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x16 = 2 horizontal tiles
    // First tile red, second tile blue
    std::vector<U32> pixels;
    for (int i = 0; i < 256; i++) pixels.push_back(0xFF0000); // Red tile
    for (int i = 0; i < 256; i++) pixels.push_back(0x0000FF); // Blue tile
    
    std::vector<U8> encoded = encode_hextile(pixels, 32, 16, format);
    
    // Should encode two different tiles
    EXPECT_GT(encoded.size(), 10);
    EXPECT_LT(encoded.size(), 1024); // Much less than raw
}

TEST(HextileEncodingTest, EncodeNonTileAligned) {
    PixelFormat format = pixel_format_rgb888();
    
    // 20x20 pixels - not aligned to 16x16 tiles
    // Will need partial tiles on edges
    std::vector<U32> pixels(400, 0x808080);
    
    std::vector<U8> encoded = encode_hextile(pixels, 20, 20, format);
    
    // Should handle partial tiles correctly
    EXPECT_GT(encoded.size(), 0);
}

TEST(HextileEncodingTest, EncodeSmallRectangle) {
    PixelFormat format = pixel_format_rgb888();
    
    // 8x8 pixels - smaller than one tile
    std::vector<U32> pixels(64, 0xFFFFFF);
    
    std::vector<U8> encoded = encode_hextile(pixels, 8, 8, format);
    
    EXPECT_GT(encoded.size(), 0);
}

// Test Hextile decoding
TEST(HextileEncodingTest, DecodeSolidTile) {
    PixelFormat format = pixel_format_rgb888();
    
    // Manually create Hextile data for one solid red tile
    Buffer buf;
    
    // Subencoding: background specified
    buf.write_u8(HEXTILE_BACKGROUND_SPECIFIED);
    
    // Background pixel (red)
    buf.write_u32(0xFF0000);
    
    std::vector<U32> decoded = decode_hextile(buf.data(), 16, 16, format);
    
    EXPECT_EQ(decoded.size(), 256);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0xFF0000);
    }
}

TEST(HextileEncodingTest, DecodeRawTile) {
    PixelFormat format = pixel_format_rgb888();
    
    // Create Hextile data with RAW subencoding
    Buffer buf;
    
    // Subencoding: raw
    buf.write_u8(HEXTILE_RAW);
    
    // Raw pixel data (16x16 pixels)
    for (int i = 0; i < 256; i++) {
        buf.write_u32(0x0000FF); // All blue
    }
    
    std::vector<U32> decoded = decode_hextile(buf.data(), 16, 16, format);
    
    EXPECT_EQ(decoded.size(), 256);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0x0000FF);
    }
}

// Test round-trip encoding/decoding
TEST(HextileEncodingTest, RoundTripSolidColor) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> original(256, 0x123456);
    
    std::vector<U8> encoded = encode_hextile(original, 16, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(HextileEncodingTest, RoundTripMultipleTiles) {
    PixelFormat format = pixel_format_rgb888();
    
    // 32x32 = 4 tiles in 2x2 arrangement
    std::vector<U32> original;
    for (int ty = 0; ty < 2; ty++) {
        for (int row = 0; row < 16; row++) {
            for (int tx = 0; tx < 2; tx++) {
                U32 color = (tx + ty * 2) * 0x111111;
                for (int col = 0; col < 16; col++) {
                    original.push_back(color);
                }
            }
        }
    }
    
    std::vector<U8> encoded = encode_hextile(original, 32, 32, format);
    std::vector<U32> decoded = decode_hextile(encoded, 32, 32, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(HextileEncodingTest, RoundTripNonAligned) {
    PixelFormat format = pixel_format_rgb888();
    
    // 20x20 - partial tiles
    std::vector<U32> original;
    for (int y = 0; y < 20; y++) {
        for (int x = 0; x < 20; x++) {
            original.push_back((x + y) * 0x111111);
        }
    }
    
    std::vector<U8> encoded = encode_hextile(original, 20, 20, format);
    std::vector<U32> decoded = decode_hextile(encoded, 20, 20, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(HextileEncodingTest, RoundTripSmallRectangle) {
    PixelFormat format = pixel_format_rgb888();
    
    // 8x8 - smaller than one tile
    std::vector<U32> original;
    for (int i = 0; i < 64; i++) {
        original.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_hextile(original, 8, 8, format);
    std::vector<U32> decoded = decode_hextile(encoded, 8, 8, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(HextileEncodingTest, RoundTripCheckerboard) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x16 checkerboard pattern
    std::vector<U32> original;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            original.push_back((x + y) % 2 ? 0xFFFFFF : 0x000000);
        }
    }
    
    std::vector<U8> encoded = encode_hextile(original, 16, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(HextileEncodingTest, RoundTripRGB565) {
    PixelFormat format = pixel_format_rgb565();
    
    // 16x16 in RGB565 format
    std::vector<U32> original;
    for (int i = 0; i < 256; i++) {
        U16 r = (i % 32);
        U16 g = ((i / 2) % 64);
        U16 b = (i % 32);
        original.push_back(create_pixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encode_hextile(original, 16, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

// Test compression efficiency
TEST(HextileEncodingTest, CompressionSolidColor) {
    PixelFormat format = pixel_format_rgb888();
    
    // Large solid color area
    std::vector<U32> pixels(1024, 0xFF0000); // 32x32 pixels
    
    std::vector<U8> encoded = encode_hextile(pixels, 32, 32, format);
    
    // Should compress very well
    // Raw would be 4096 bytes, Hextile should be much less
    EXPECT_LT(encoded.size(), 500);
}

TEST(HextileEncodingTest, CompressionVsRaw) {
    PixelFormat format = pixel_format_rgb888();
    
    // Pattern with some repetition (should compress)
    std::vector<U32> pixels;
    for (int tile = 0; tile < 4; tile++) {
        for (int i = 0; i < 256; i++) {
            pixels.push_back(tile * 0x111111);
        }
    }
    
    std::vector<U8> hextile = encode_hextile(pixels, 32, 32, format);
    
    // Raw encoding would be 4096 bytes
    // Hextile should be significantly smaller
    EXPECT_LT(hextile.size(), 2000);
}

// Test edge cases
TEST(HextileEncodingTest, SinglePixel) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels = {0xFF0000};
    
    std::vector<U8> encoded = encode_hextile(pixels, 1, 1, format);
    std::vector<U32> decoded = decode_hextile(encoded, 1, 1, format);
    
    EXPECT_EQ(decoded.size(), 1);
    EXPECT_EQ(decoded[0], 0xFF0000);
}

TEST(HextileEncodingTest, SingleRow) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 20; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_hextile(pixels, 20, 1, format);
    std::vector<U32> decoded = decode_hextile(encoded, 20, 1, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, SingleColumn) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 20; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_hextile(pixels, 1, 20, format);
    std::vector<U32> decoded = decode_hextile(encoded, 1, 20, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, ExactlyOneTile) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(256, 0x808080);
    
    std::vector<U8> encoded = encode_hextile(pixels, 16, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, LargeRectangle) {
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
    
    std::vector<U8> encoded = encode_hextile(pixels, 64, 64, format);
    std::vector<U32> decoded = decode_hextile(encoded, 64, 64, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, AllDifferentPixels) {
    PixelFormat format = pixel_format_rgb888();
    
    // Worst case: every pixel different (won't compress well)
    std::vector<U32> pixels;
    for (U32 i = 0; i < 256; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encode_hextile(pixels, 16, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 16, format);
    
    EXPECT_EQ(decoded, pixels);
}

// Test tile boundary handling
TEST(HextileEncodingTest, TileBoundaryHorizontal) {
    PixelFormat format = pixel_format_rgb888();
    
    // 17x16 - crosses tile boundary horizontally
    std::vector<U32> pixels(17 * 16, 0xABCDEF);
    
    std::vector<U8> encoded = encode_hextile(pixels, 17, 16, format);
    std::vector<U32> decoded = decode_hextile(encoded, 17, 16, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, TileBoundaryVertical) {
    PixelFormat format = pixel_format_rgb888();
    
    // 16x17 - crosses tile boundary vertically
    std::vector<U32> pixels(16 * 17, 0x123456);
    
    std::vector<U8> encoded = encode_hextile(pixels, 16, 17, format);
    std::vector<U32> decoded = decode_hextile(encoded, 16, 17, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, TileBoundaryBoth) {
    PixelFormat format = pixel_format_rgb888();
    
    // 17x17 - crosses tile boundary in both directions
    std::vector<U32> pixels(17 * 17, 0xFEDCBA);
    
    std::vector<U8> encoded = encode_hextile(pixels, 17, 17, format);
    std::vector<U32> decoded = decode_hextile(encoded, 17, 17, format);
    
    EXPECT_EQ(decoded, pixels);
}

// Integration tests
TEST(HextileEncodingTest, GradientAcrossTiles) {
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
    
    std::vector<U8> encoded = encode_hextile(pixels, 32, 32, format);
    std::vector<U32> decoded = decode_hextile(encoded, 32, 32, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(HextileEncodingTest, MultipleEncodings) {
    PixelFormat format = pixel_format_rgb888();
    
    // Encode several different rectangles
    std::vector<std::pair<U16, U16>> sizes = {
        {16, 16},
        {32, 16},
        {16, 32},
        {20, 20},
        {48, 48}
    };
    
    for (const auto& size : sizes) {
        std::vector<U32> pixels(size.first * size.second, 0xFF00FF);
        
        std::vector<U8> encoded = encode_hextile(pixels, size.first, size.second, format);
        std::vector<U32> decoded = decode_hextile(encoded, size.first, size.second, format);
        
        EXPECT_EQ(decoded, pixels);
    }
}

TEST(HextileEncodingTest, ConsistencyCheck) {
    PixelFormat format = pixel_format_rgb888();
    std::vector<U32> pixels(256, 0x808080);
    
    // Encode multiple times
    std::vector<U8> encoded1 = encode_hextile(pixels, 16, 16, format);
    std::vector<U8> encoded2 = encode_hextile(pixels, 16, 16, format);
    std::vector<U8> encoded3 = encode_hextile(pixels, 16, 16, format);
    
    // All encodings should be identical
    EXPECT_EQ(encoded1, encoded2);
    EXPECT_EQ(encoded2, encoded3);
}
