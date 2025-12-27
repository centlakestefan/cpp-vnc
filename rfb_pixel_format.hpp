#ifndef RFB_PIXEL_FORMAT_HPP
#define RFB_PIXEL_FORMAT_HPP

#include "rfb_types.hpp"

namespace rfb {

// Helper functions for PixelFormat operations

// Extract color components from a pixel value
U16 extract_red(U32 pixel, const PixelFormat& format);
U16 extract_green(U32 pixel, const PixelFormat& format);
U16 extract_blue(U32 pixel, const PixelFormat& format);

// Create a pixel value from color components
U32 create_pixel(U16 red, U16 green, U16 blue, const PixelFormat& format);

// Convert pixel between formats
U32 convert_pixel(U32 pixel, const PixelFormat& from, const PixelFormat& to);

// Common pixel format presets
PixelFormat pixel_format_rgb888();    // 32-bit RGB888
PixelFormat pixel_format_rgb565();    // 16-bit RGB565
PixelFormat pixel_format_rgb555();    // 16-bit RGB555
PixelFormat pixel_format_rgb8();      // 8-bit RGB332

// Byte order conversion for pixel values
U32 swap_pixel_bytes(U32 pixel, U8 bytes_per_pixel);

}

#endif
