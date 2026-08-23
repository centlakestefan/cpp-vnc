#include "rfb_encoding_zrle.hpp"
#include "rfb_pixel_format.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>
#include <zlib.h>

using namespace rfb;

namespace {

// What Client does on the wire: strip the 4-byte length prefix and inflate.
// decodeZrle() takes the inflated tile data, not the wire bytes.
std::vector<U8> inflateZrle(const std::vector<U8>& wire) {
    if (wire.size() < 4) return {};
    const U32 length = (static_cast<U32>(wire[0]) << 24) | (static_cast<U32>(wire[1]) << 16) |
                       (static_cast<U32>(wire[2]) << 8) | static_cast<U32>(wire[3]);
    EXPECT_EQ(length + 4, wire.size());

    std::vector<U8> out;
    std::vector<U8> chunk(65536);
    z_stream zs{};
    EXPECT_EQ(inflateInit(&zs), Z_OK);
    zs.next_in = const_cast<U8*>(wire.data() + 4);
    zs.avail_in = length;
    int ret;
    do {
        zs.next_out = chunk.data();
        zs.avail_out = static_cast<uInt>(chunk.size());
        ret = inflate(&zs, Z_SYNC_FLUSH);
        EXPECT_TRUE(ret == Z_OK || ret == Z_STREAM_END || ret == Z_BUF_ERROR) << "inflate returned " << ret;
        out.insert(out.end(), chunk.begin(), chunk.begin() + (chunk.size() - zs.avail_out));
    } while (ret == Z_OK && zs.avail_in > 0);
    inflateEnd(&zs);
    return out;
}

}  // namespace

// Test ZRLE encoding with solid color (64x64 tile size)
TEST(ZRLEEncodingTest, EncodeSolidColor64x64) {
    PixelFormat format = pixelFormatRgb888();
    
    // 64x64 tile, all red (exactly one tile)
    std::vector<U32> pixels(4096, 0xFF0000);
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    // Should include 4-byte length prefix
    EXPECT_GE(encoded.size(), 4);
    
    // ZRLE with zlib compression should be very compact for solid colors
    EXPECT_LT(encoded.size(), 500);
}

TEST(ZRLEEncodingTest, EncodeSolidColor128x128) {
    PixelFormat format = pixelFormatRgb888();
    
    // 128x128 pixels = 2x2 tiles (64x64 each), all same color
    std::vector<U32> pixels(16384, 0x00FF00);
    
    std::vector<U8> encoded = encodeZrle(pixels, 128, 128, format);
    
    // Should compress extremely well with zlib
    EXPECT_GE(encoded.size(), 4);
    EXPECT_LT(encoded.size(), 1000);
}

TEST(ZRLEEncodingTest, EncodeMultipleTiles) {
    PixelFormat format = pixelFormatRgb888();
    
    // 128x64 = 2 horizontal tiles with different colors
    std::vector<U32> pixels;
    for (int i = 0; i < 4096; i++) pixels.push_back(0xFF0000); // Red tile
    for (int i = 0; i < 4096; i++) pixels.push_back(0x0000FF); // Blue tile
    
    std::vector<U8> encoded = encodeZrle(pixels, 128, 64, format);
    
    // Verify length prefix exists
    EXPECT_GE(encoded.size(), 4);
    
    // Should compress well
    EXPECT_LT(encoded.size(), 8192);
}

TEST(ZRLEEncodingTest, LengthPrefix) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels(4096, 0x808080);
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    // First 4 bytes should be length
    EXPECT_GE(encoded.size(), 4);
    
    Buffer buf(encoded);
    U32 length = buf.readU32();
    
    // Length should equal remaining data size
    EXPECT_EQ(length, encoded.size() - 4);
}

TEST(ZRLEEncodingTest, EncodeSmallRectangle) {
    PixelFormat format = pixelFormatRgb888();
    
    // 32x32 pixels - smaller than one tile
    std::vector<U32> pixels(1024, 0xFFFFFF);
    
    std::vector<U8> encoded = encodeZrle(pixels, 32, 32, format);
    
    EXPECT_GE(encoded.size(), 4);
}

TEST(ZRLEEncodingTest, EncodeCheckerboard) {
    PixelFormat format = pixelFormatRgb888();
    
    // 64x64 checkerboard (doesn't compress as well, but zlib helps)
    std::vector<U32> pixels;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            pixels.push_back((x + y) % 2 ? 0xFFFFFF : 0x000000);
        }
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    EXPECT_GE(encoded.size(), 4);
    // Even with poor pattern, zlib should help compress
    EXPECT_LT(encoded.size(), 16384); // Less than raw
}

// Test ZRLE decoding
TEST(ZRLEEncodingTest, DecodeSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    
    // Encode and decode solid color
    std::vector<U32> original(4096, 0xFF0000);
    
    std::vector<U8> encoded = encodeZrle(original, 64, 64, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 64, 64, format);
    
    EXPECT_EQ(decoded.size(), 4096);
    for (U32 pixel : decoded) {
        EXPECT_EQ(pixel, 0xFF0000);
    }
}

// Test round-trip encoding/decoding
TEST(ZRLEEncodingTest, RoundTripSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> original(4096, 0x123456);
    
    std::vector<U8> encoded = encodeZrle(original, 64, 64, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 64, 64, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(ZRLEEncodingTest, RoundTripMultipleTiles) {
    PixelFormat format = pixelFormatRgb888();
    
    // 128x128 = 4 tiles (2x2) with different colors
    std::vector<U32> original;
    for (int tile = 0; tile < 4; tile++) {
        U32 color = tile * 0x111111;
        for (int i = 0; i < 4096; i++) {
            original.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encodeZrle(original, 128, 128, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 128, 128, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(ZRLEEncodingTest, RoundTripNonAligned) {
    PixelFormat format = pixelFormatRgb888();
    
    // 80x80 - partial tiles (64x64 tiles)
    std::vector<U32> original;
    for (int y = 0; y < 80; y++) {
        for (int x = 0; x < 80; x++) {
            original.push_back(((x + y) * 0x111111) & 0xFFFFFF);  // 24-bit: depth-24 formats drop higher bits
        }
    }
    
    std::vector<U8> encoded = encodeZrle(original, 80, 80, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 80, 80, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(ZRLEEncodingTest, RoundTripCheckerboard) {
    PixelFormat format = pixelFormatRgb888();
    
    // 64x64 checkerboard pattern
    std::vector<U32> original;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            original.push_back((x + y) % 2 ? 0xFFFFFF : 0x000000);
        }
    }
    
    std::vector<U8> encoded = encodeZrle(original, 64, 64, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 64, 64, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(ZRLEEncodingTest, RoundTripRGB565) {
    PixelFormat format = pixelFormatRgb565();
    
    // 64x64 in RGB565 format
    std::vector<U32> original;
    for (int i = 0; i < 4096; i++) {
        U16 r = (i % 32);
        U16 g = ((i / 2) % 64);
        U16 b = (i % 32);
        original.push_back(createPixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encodeZrle(original, 64, 64, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 64, 64, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

TEST(ZRLEEncodingTest, RoundTripRGB8) {
    PixelFormat format = pixelFormatRgb8();
    
    // 64x64 in RGB8 format
    std::vector<U32> original;
    for (int i = 0; i < 4096; i++) {
        U16 r = (i % 8);
        U16 g = ((i / 8) % 8);
        U16 b = (i / 64) % 4;
        original.push_back(createPixel(r, g, b, format));
    }
    
    std::vector<U8> encoded = encodeZrle(original, 64, 64, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 64, 64, format);
    
    EXPECT_EQ(decoded.size(), original.size());
    for (size_t i = 0; i < original.size(); i++) {
        EXPECT_EQ(decoded[i], original[i]);
    }
}

// Test compression efficiency
TEST(ZRLEEncodingTest, CompressionSolidColor) {
    PixelFormat format = pixelFormatRgb888();
    
    // Large solid color area
    std::vector<U32> pixels(16384, 0xFF0000); // 128x128 pixels
    
    std::vector<U8> encoded = encodeZrle(pixels, 128, 128, format);
    
    // Raw would be 65536 bytes (16384 * 4)
    // ZRLE with zlib should compress to a tiny fraction
    EXPECT_LT(encoded.size(), 1000);
}

TEST(ZRLEEncodingTest, CompressionRepeatingPattern) {
    PixelFormat format = pixelFormatRgb888();
    
    // Repeating pattern (compresses well with zlib)
    std::vector<U32> pixels;
    U32 pattern[] = {0xFF0000, 0x00FF00, 0x0000FF, 0xFFFF00};
    for (int i = 0; i < 4096; i++) {
        pixels.push_back(pattern[i % 4]);
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    // Should compress very well
    EXPECT_LT(encoded.size(), 4096);
}

TEST(ZRLEEncodingTest, CompressionGradient) {
    PixelFormat format = pixelFormatRgb888();
    
    // Gradient (might not compress as well)
    std::vector<U32> pixels;
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            U8 intensity = (x + y) * 2;
            U32 color = (intensity << 16) | (intensity << 8) | intensity;
            pixels.push_back(color);
        }
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    // Zlib should still provide some compression
    EXPECT_LT(encoded.size(), 16384);
}

// Test edge cases
TEST(ZRLEEncodingTest, SinglePixel) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels = {0xFF0000};
    
    std::vector<U8> encoded = encodeZrle(pixels, 1, 1, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 1, 1, format);
    
    EXPECT_EQ(decoded.size(), 1);
    EXPECT_EQ(decoded[0], 0xFF0000);
}

TEST(ZRLEEncodingTest, SingleRow) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 80; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 80, 1, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 80, 1, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(ZRLEEncodingTest, SingleColumn) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels;
    for (int i = 0; i < 80; i++) {
        pixels.push_back(i * 0x010101);
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 1, 80, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 1, 80, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(ZRLEEncodingTest, LargeRectangle) {
    PixelFormat format = pixelFormatRgb888();
    
    // 256x256 = 4x4 grid of 64x64 tiles
    std::vector<U32> pixels;
    for (int ty = 0; ty < 4; ty++) {
        for (int row = 0; row < 64; row++) {
            for (int tx = 0; tx < 4; tx++) {
                U32 color = (tx + ty * 4) * 0x111111;
                for (int col = 0; col < 64; col++) {
                    pixels.push_back(color);
                }
            }
        }
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 256, 256, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 256, 256, format);
    
    EXPECT_EQ(decoded, pixels);
}

// Test comparison with raw encoding
TEST(ZRLEEncodingTest, VsRawEncoding) {
    PixelFormat format = pixelFormatRgb888();
    
    // Solid color should show massive compression advantage
    std::vector<U32> solid(4096, 0xFF0000);
    
    std::vector<U8> zrle = encodeZrle(solid, 64, 64, format);
    size_t raw_size = 4096 * 4; // 16384 bytes
    
    // ZRLE should be at least 10x smaller
    EXPECT_LT(zrle.size(), raw_size / 10);
}

// Test consistency
TEST(ZRLEEncodingTest, EncodingConsistency) {
    PixelFormat format = pixelFormatRgb888();
    std::vector<U32> pixels(4096, 0x808080);
    
    // Encode multiple times
    std::vector<U8> encoded1 = encodeZrle(pixels, 64, 64, format);
    std::vector<U8> encoded2 = encodeZrle(pixels, 64, 64, format);
    std::vector<U8> encoded3 = encodeZrle(pixels, 64, 64, format);
    
    // All encodings should be identical
    EXPECT_EQ(encoded1, encoded2);
    EXPECT_EQ(encoded2, encoded3);
}

// Integration tests
TEST(ZRLEEncodingTest, ComplexScene) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create a complex scene with various regions
    std::vector<U32> pixels(16384, 0x000000); // 128x128
    
    // Solid region
    for (int i = 0; i < 4096; i++) {
        pixels[i] = 0xFF0000;
    }
    
    // Pattern region
    for (int i = 4096; i < 8192; i++) {
        pixels[i] = (i % 2) ? 0x00FF00 : 0x0000FF;
    }
    
    // Gradient region
    for (int i = 8192; i < 12288; i++) {
        U8 intensity = (i - 8192) / 16;
        pixels[i] = (intensity << 16) | (intensity << 8) | intensity;
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 128, 128, format);
    std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), 128, 128, format);
    
    EXPECT_EQ(decoded, pixels);
}

TEST(ZRLEEncodingTest, MultipleEncodings) {
    PixelFormat format = pixelFormatRgb888();
    
    // Test several different sizes
    std::vector<std::pair<U16, U16>> sizes = {
        {64, 64},
        {128, 64},
        {64, 128},
        {80, 80},
        {192, 192}
    };
    
    for (const auto& size : sizes) {
        std::vector<U32> pixels(size.first * size.second, 0xFF00FF);
        
        std::vector<U8> encoded = encodeZrle(pixels, size.first, size.second, format);
        std::vector<U32> decoded = decodeZrle(inflateZrle(encoded), size.first, size.second, format);
        
        EXPECT_EQ(decoded, pixels);
    }
}

// Test zlib compression effectiveness
TEST(ZRLEEncodingTest, ZlibCompressionBenefit) {
    PixelFormat format = pixelFormatRgb888();
    
    // Create a highly compressible pattern
    std::vector<U32> pixels;
    for (int i = 0; i < 4096; i++) {
        pixels.push_back(0xFF0000); // All same color
    }
    
    std::vector<U8> encoded = encodeZrle(pixels, 64, 64, format);
    
    // Should be extremely small due to zlib compression
    // Length prefix (4) + compressed data (should be < 100)
    EXPECT_LT(encoded.size(), 150);
}
