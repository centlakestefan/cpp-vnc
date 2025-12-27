#include "rfb_pixel_format.hpp"

namespace rfb {

U16 extract_red(U32 pixel, const PixelFormat& format) {
    if (!format.true_color_flag) {
        return 0;
    }
    return (pixel >> format.red_shift) & format.red_max;
}

U16 extract_green(U32 pixel, const PixelFormat& format) {
    if (!format.true_color_flag) {
        return 0;
    }
    return (pixel >> format.green_shift) & format.green_max;
}

U16 extract_blue(U32 pixel, const PixelFormat& format) {
    if (!format.true_color_flag) {
        return 0;
    }
    return (pixel >> format.blue_shift) & format.blue_max;
}

U32 create_pixel(U16 red, U16 green, U16 blue, const PixelFormat& format) {
    if (!format.true_color_flag) {
        return 0;
    }
    
    // Clamp values to max
    if (red > format.red_max) red = format.red_max;
    if (green > format.green_max) green = format.green_max;
    if (blue > format.blue_max) blue = format.blue_max;
    
    U32 pixel = 0;
    pixel |= (static_cast<U32>(red) << format.red_shift);
    pixel |= (static_cast<U32>(green) << format.green_shift);
    pixel |= (static_cast<U32>(blue) << format.blue_shift);
    
    return pixel;
}

U32 convert_pixel(U32 pixel, const PixelFormat& from, const PixelFormat& to) {
    // Extract color components from source format
    U16 red = extract_red(pixel, from);
    U16 green = extract_green(pixel, from);
    U16 blue = extract_blue(pixel, from);
    
    // Scale color components to target format
    if (from.red_max != to.red_max && from.red_max > 0) {
        red = (red * to.red_max) / from.red_max;
    }
    if (from.green_max != to.green_max && from.green_max > 0) {
        green = (green * to.green_max) / from.green_max;
    }
    if (from.blue_max != to.blue_max && from.blue_max > 0) {
        blue = (blue * to.blue_max) / from.blue_max;
    }
    
    // Create pixel in target format
    return create_pixel(red, green, blue, to);
}

PixelFormat pixel_format_rgb888() {
    PixelFormat format{};
    format.bits_per_pixel = 32;
    format.depth = 24;
    format.big_endian_flag = 0;
    format.true_color_flag = 1;
    format.red_max = 255;
    format.green_max = 255;
    format.blue_max = 255;
    format.red_shift = 16;
    format.green_shift = 8;
    format.blue_shift = 0;
    format.padding[0] = 0;
    format.padding[1] = 0;
    format.padding[2] = 0;
    return format;
}

PixelFormat pixel_format_rgb565() {
    PixelFormat format{};
    format.bits_per_pixel = 16;
    format.depth = 16;
    format.big_endian_flag = 0;
    format.true_color_flag = 1;
    format.red_max = 31;
    format.green_max = 63;
    format.blue_max = 31;
    format.red_shift = 11;
    format.green_shift = 5;
    format.blue_shift = 0;
    format.padding[0] = 0;
    format.padding[1] = 0;
    format.padding[2] = 0;
    return format;
}

PixelFormat pixel_format_rgb555() {
    PixelFormat format{};
    format.bits_per_pixel = 16;
    format.depth = 15;
    format.big_endian_flag = 0;
    format.true_color_flag = 1;
    format.red_max = 31;
    format.green_max = 31;
    format.blue_max = 31;
    format.red_shift = 10;
    format.green_shift = 5;
    format.blue_shift = 0;
    format.padding[0] = 0;
    format.padding[1] = 0;
    format.padding[2] = 0;
    return format;
}

PixelFormat pixel_format_rgb8() {
    PixelFormat format{};
    format.bits_per_pixel = 8;
    format.depth = 8;
    format.big_endian_flag = 0;
    format.true_color_flag = 1;
    format.red_max = 7;
    format.green_max = 7;
    format.blue_max = 3;
    format.red_shift = 5;
    format.green_shift = 2;
    format.blue_shift = 0;
    format.padding[0] = 0;
    format.padding[1] = 0;
    format.padding[2] = 0;
    return format;
}

U32 swap_pixel_bytes(U32 pixel, U8 bytes_per_pixel) {
    switch (bytes_per_pixel) {
        case 1:
            return pixel;
        case 2:
            return ((pixel & 0xFF) << 8) | ((pixel >> 8) & 0xFF);
        case 4:
            return ((pixel & 0xFF) << 24) | 
                   ((pixel & 0xFF00) << 8) |
                   ((pixel >> 8) & 0xFF00) |
                   ((pixel >> 24) & 0xFF);
        default:
            return pixel;
    }
}

}
