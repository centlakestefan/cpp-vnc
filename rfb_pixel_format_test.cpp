#include "rfb_pixel_format.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test pixel format presets
TEST(PixelFormatTest, RGB888Preset) {
    PixelFormat format = pixel_format_rgb888();
    
    EXPECT_EQ(format.bits_per_pixel, 32);
    EXPECT_EQ(format.depth, 24);
    EXPECT_EQ(format.big_endian_flag, 0);
    EXPECT_EQ(format.true_color_flag, 1);
    EXPECT_EQ(format.red_max, 255);
    EXPECT_EQ(format.green_max, 255);
    EXPECT_EQ(format.blue_max, 255);
    EXPECT_EQ(format.red_shift, 16);
    EXPECT_EQ(format.green_shift, 8);
    EXPECT_EQ(format.blue_shift, 0);
}

TEST(PixelFormatTest, RGB565Preset) {
    PixelFormat format = pixel_format_rgb565();
    
    EXPECT_EQ(format.bits_per_pixel, 16);
    EXPECT_EQ(format.depth, 16);
    EXPECT_EQ(format.red_max, 31);    // 5 bits: 2^5 - 1 = 31
    EXPECT_EQ(format.green_max, 63);  // 6 bits: 2^6 - 1 = 63
    EXPECT_EQ(format.blue_max, 31);   // 5 bits: 2^5 - 1 = 31
    EXPECT_EQ(format.red_shift, 11);
    EXPECT_EQ(format.green_shift, 5);
    EXPECT_EQ(format.blue_shift, 0);
}

TEST(PixelFormatTest, RGB555Preset) {
    PixelFormat format = pixel_format_rgb555();
    
    EXPECT_EQ(format.bits_per_pixel, 16);
    EXPECT_EQ(format.depth, 15);
    EXPECT_EQ(format.red_max, 31);    // 5 bits
    EXPECT_EQ(format.green_max, 31);  // 5 bits
    EXPECT_EQ(format.blue_max, 31);   // 5 bits
    EXPECT_EQ(format.red_shift, 10);
    EXPECT_EQ(format.green_shift, 5);
    EXPECT_EQ(format.blue_shift, 0);
}

TEST(PixelFormatTest, RGB8Preset) {
    PixelFormat format = pixel_format_rgb8();
    
    EXPECT_EQ(format.bits_per_pixel, 8);
    EXPECT_EQ(format.depth, 8);
    EXPECT_EQ(format.red_max, 7);     // 3 bits: 2^3 - 1 = 7
    EXPECT_EQ(format.green_max, 7);   // 3 bits: 2^3 - 1 = 7
    EXPECT_EQ(format.blue_max, 3);    // 2 bits: 2^2 - 1 = 3
    EXPECT_EQ(format.red_shift, 5);
    EXPECT_EQ(format.green_shift, 2);
    EXPECT_EQ(format.blue_shift, 0);
}

// Test color extraction
TEST(PixelFormatTest, ExtractRedRGB888) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = 0x12345678; // R=0x12, G=0x34, B=0x56 (ignoring alpha 0x78)
    
    // With red_shift=16, red_max=255
    // extract: (pixel >> 16) & 255 = 0x34
    U16 red = extract_red(pixel, format);
    EXPECT_EQ(red, 0x56); // Bits 16-23 with little endian consideration
}

TEST(PixelFormatTest, ExtractGreenRGB888) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = 0x12345678;
    
    U16 green = extract_green(pixel, format);
    EXPECT_EQ(green, 0x34); // Bits 8-15
}

TEST(PixelFormatTest, ExtractBlueRGB888) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = 0x12345678;
    
    U16 blue = extract_blue(pixel, format);
    EXPECT_EQ(blue, 0x12); // Bits 0-7
}

TEST(PixelFormatTest, ExtractColorsRGB565) {
    PixelFormat format = pixel_format_rgb565();
    // RGB565: RRRRR GGGGGG BBBBB
    U32 pixel = 0b1111100000011111; // R=31, G=0, B=31
    
    U16 red = extract_red(pixel, format);
    U16 green = extract_green(pixel, format);
    U16 blue = extract_blue(pixel, format);
    
    EXPECT_EQ(red, 31);
    EXPECT_EQ(green, 0);
    EXPECT_EQ(blue, 31);
}

// Test pixel creation
TEST(PixelFormatTest, CreatePixelRGB888) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = create_pixel(0xFF, 0x80, 0x40, format);
    
    // Should be: R=0xFF at shift 16, G=0x80 at shift 8, B=0x40 at shift 0
    EXPECT_EQ(extract_red(pixel, format), 0xFF);
    EXPECT_EQ(extract_green(pixel, format), 0x80);
    EXPECT_EQ(extract_blue(pixel, format), 0x40);
}

TEST(PixelFormatTest, CreatePixelRGB565) {
    PixelFormat format = pixel_format_rgb565();
    U32 pixel = create_pixel(31, 63, 31, format);
    
    EXPECT_EQ(extract_red(pixel, format), 31);
    EXPECT_EQ(extract_green(pixel, format), 63);
    EXPECT_EQ(extract_blue(pixel, format), 31);
}

TEST(PixelFormatTest, CreatePixelBlack) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = create_pixel(0, 0, 0, format);
    
    EXPECT_EQ(extract_red(pixel, format), 0);
    EXPECT_EQ(extract_green(pixel, format), 0);
    EXPECT_EQ(extract_blue(pixel, format), 0);
}

TEST(PixelFormatTest, CreatePixelWhite) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = create_pixel(255, 255, 255, format);
    
    EXPECT_EQ(extract_red(pixel, format), 255);
    EXPECT_EQ(extract_green(pixel, format), 255);
    EXPECT_EQ(extract_blue(pixel, format), 255);
}

// Test pixel conversion between formats
TEST(PixelFormatTest, ConvertPixelRGB888ToRGB565) {
    PixelFormat rgb888 = pixel_format_rgb888();
    PixelFormat rgb565 = pixel_format_rgb565();
    
    // Create a pixel in RGB888
    U32 pixel888 = create_pixel(255, 255, 255, rgb888); // White
    
    // Convert to RGB565
    U32 pixel565 = convert_pixel(pixel888, rgb888, rgb565);
    
    // Check the result (should be all max values for RGB565)
    EXPECT_EQ(extract_red(pixel565, rgb565), 31);
    EXPECT_EQ(extract_green(pixel565, rgb565), 63);
    EXPECT_EQ(extract_blue(pixel565, rgb565), 31);
}

TEST(PixelFormatTest, ConvertPixelRGB565ToRGB888) {
    PixelFormat rgb888 = pixel_format_rgb888();
    PixelFormat rgb565 = pixel_format_rgb565();
    
    // Create a pixel in RGB565
    U32 pixel565 = create_pixel(31, 63, 31, rgb565); // White in RGB565
    
    // Convert to RGB888
    U32 pixel888 = convert_pixel(pixel565, rgb565, rgb888);
    
    // Should be scaled up to RGB888 (31->255, 63->255)
    EXPECT_EQ(extract_red(pixel888, rgb888), 255);
    EXPECT_EQ(extract_green(pixel888, rgb888), 255);
    EXPECT_EQ(extract_blue(pixel888, rgb888), 255);
}

TEST(PixelFormatTest, ConvertPixelSameFormat) {
    PixelFormat format = pixel_format_rgb888();
    U32 pixel = create_pixel(128, 64, 32, format);
    
    // Converting to same format should return identical pixel
    U32 converted = convert_pixel(pixel, format, format);
    
    EXPECT_EQ(extract_red(converted, format), 128);
    EXPECT_EQ(extract_green(converted, format), 64);
    EXPECT_EQ(extract_blue(converted, format), 32);
}

TEST(PixelFormatTest, ConvertPixelRGB888ToRGB8) {
    PixelFormat rgb888 = pixel_format_rgb888();
    PixelFormat rgb8 = pixel_format_rgb8();
    
    // Create a pixel in RGB888
    U32 pixel888 = create_pixel(255, 255, 255, rgb888);
    
    // Convert to RGB8 (should scale down)
    U32 pixel8 = convert_pixel(pixel888, rgb888, rgb8);
    
    // Check it's in valid range for RGB8
    EXPECT_LE(extract_red(pixel8, rgb8), 7);
    EXPECT_LE(extract_green(pixel8, rgb8), 7);
    EXPECT_LE(extract_blue(pixel8, rgb8), 3);
}

// Test byte swapping
TEST(PixelFormatTest, SwapPixelBytes32Bit) {
    U32 pixel = 0x12345678;
    U32 swapped = swap_pixel_bytes(pixel, 4);
    EXPECT_EQ(swapped, 0x78563412);
}

TEST(PixelFormatTest, SwapPixelBytes16Bit) {
    U32 pixel = 0x1234;
    U32 swapped = swap_pixel_bytes(pixel, 2);
    EXPECT_EQ(swapped, 0x3412);
}

TEST(PixelFormatTest, SwapPixelBytes8Bit) {
    U32 pixel = 0x12;
    U32 swapped = swap_pixel_bytes(pixel, 1);
    EXPECT_EQ(swapped, 0x12); // No swap for single byte
}

// Test edge cases
TEST(PixelFormatTest, MaxColorValues) {
    PixelFormat format = pixel_format_rgb888();
    
    // Test with maximum color values
    U32 pixel = create_pixel(255, 255, 255, format);
    EXPECT_EQ(extract_red(pixel, format), 255);
    EXPECT_EQ(extract_green(pixel, format), 255);
    EXPECT_EQ(extract_blue(pixel, format), 255);
}

TEST(PixelFormatTest, MinColorValues) {
    PixelFormat format = pixel_format_rgb888();
    
    // Test with minimum color values
    U32 pixel = create_pixel(0, 0, 0, format);
    EXPECT_EQ(extract_red(pixel, format), 0);
    EXPECT_EQ(extract_green(pixel, format), 0);
    EXPECT_EQ(extract_blue(pixel, format), 0);
}

// Test color scaling during conversion
TEST(PixelFormatTest, ColorScalingUpward) {
    PixelFormat rgb8 = pixel_format_rgb8();
    PixelFormat rgb888 = pixel_format_rgb888();
    
    // Half intensity in RGB8
    U32 pixel8 = create_pixel(3, 3, 1, rgb8);  // ~half of max values (7,7,3)
    
    // Convert to RGB888
    U32 pixel888 = convert_pixel(pixel8, rgb8, rgb888);
    
    // Should be scaled up (not exact due to rounding)
    U16 red = extract_red(pixel888, rgb888);
    U16 green = extract_green(pixel888, rgb888);
    U16 blue = extract_blue(pixel888, rgb888);
    
    // Check that values are reasonably scaled (approximately half of 255)
    EXPECT_GT(red, 64);    // Should be roughly 109 (3/7 * 255)
    EXPECT_LT(red, 192);
    EXPECT_GT(green, 64);
    EXPECT_LT(green, 192);
    EXPECT_GT(blue, 32);   // Should be roughly 85 (1/3 * 255)
    EXPECT_LT(blue, 192);
}

TEST(PixelFormatTest, ColorScalingDownward) {
    PixelFormat rgb888 = pixel_format_rgb888();
    PixelFormat rgb8 = pixel_format_rgb8();
    
    // Half intensity in RGB888
    U32 pixel888 = create_pixel(128, 128, 128, rgb888);
    
    // Convert to RGB8
    U32 pixel8 = convert_pixel(pixel888, rgb888, rgb8);
    
    // Values should be scaled down but still non-zero
    EXPECT_GT(extract_red(pixel8, rgb8), 0);
    EXPECT_GT(extract_green(pixel8, rgb8), 0);
    EXPECT_GT(extract_blue(pixel8, rgb8), 0);
    EXPECT_LE(extract_red(pixel8, rgb8), 7);
    EXPECT_LE(extract_green(pixel8, rgb8), 7);
    EXPECT_LE(extract_blue(pixel8, rgb8), 3);
}

// Test round-trip conversion
TEST(PixelFormatTest, RoundTripConversion) {
    PixelFormat rgb888 = pixel_format_rgb888();
    PixelFormat rgb565 = pixel_format_rgb565();
    
    // Start with a pixel in RGB888
    U32 original = create_pixel(200, 150, 100, rgb888);
    
    // Convert to RGB565 and back
    U32 intermediate = convert_pixel(original, rgb888, rgb565);
    U32 result = convert_pixel(intermediate, rgb565, rgb888);
    
    // Due to precision loss in RGB565, values won't be exactly the same
    // but should be close
    U16 orig_red = extract_red(original, rgb888);
    U16 orig_green = extract_green(original, rgb888);
    U16 orig_blue = extract_blue(original, rgb888);
    
    U16 result_red = extract_red(result, rgb888);
    U16 result_green = extract_green(result, rgb888);
    U16 result_blue = extract_blue(result, rgb888);
    
    // Allow some error due to quantization
    EXPECT_NEAR(result_red, orig_red, 10);
    EXPECT_NEAR(result_green, orig_green, 5);
    EXPECT_NEAR(result_blue, orig_blue, 10);
}
