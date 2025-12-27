#include "rfb_framebuffer.hpp"
#include <stdexcept>
#include <algorithm>
#include <cstring>

namespace rfb {

// Rectangle implementation

bool Rectangle::intersects(const Rectangle& other) const {
    return !(x >= other.x + other.width || 
             x + width <= other.x ||
             y >= other.y + other.height || 
             y + height <= other.y);
}

Rectangle Rectangle::intersection(const Rectangle& other) const {
    if (!intersects(other)) {
        return Rectangle(0, 0, 0, 0);
    }
    
    U16 left = std::max(x, other.x);
    U16 top = std::max(y, other.y);
    U16 right = std::min(static_cast<U16>(x + width), static_cast<U16>(other.x + other.width));
    U16 bottom = std::min(static_cast<U16>(y + height), static_cast<U16>(other.y + other.height));
    
    return Rectangle(left, top, right - left, bottom - top);
}

bool Rectangle::contains(U16 px, U16 py) const {
    return px >= x && px < x + width && py >= y && py < y + height;
}

// Framebuffer implementation

Framebuffer::Framebuffer() 
    : m_width(0), m_height(0), m_format() {
}

Framebuffer::Framebuffer(U16 width, U16 height, const PixelFormat& format)
    : m_width(width), m_height(height), m_format(format) {
    m_pixels.resize(static_cast<size_t>(width) * height, 0);
}

void Framebuffer::initialize(U16 width, U16 height, const PixelFormat& format) {
    m_width = width;
    m_height = height;
    m_format = format;
    m_pixels.resize(static_cast<size_t>(width) * height, 0);
    m_dirtyRegions.clear();
}

void Framebuffer::check_bounds(U16 x, U16 y) const {
    if (x >= width_ || y >= height_) {
        throw std::out_of_range("Pixel coordinates out of bounds");
    }
}

void Framebuffer::check_rectangle_bounds(U16 x, U16 y, U16 w, U16 h) const {
    if (x + w > width_ || y + h > height_) {
        throw std::out_of_range("Rectangle out of bounds");
    }
}

U32 Framebuffer::get_pixel(U16 x, U16 y) const {
    check_bounds(x, y);
    return pixels_[pixel_index(x, y)];
}

void Framebuffer::set_pixel(U16 x, U16 y, U32 pixel) {
    check_bounds(x, y);
    pixels_[pixel_index(x, y)] = pixel;
}

std::vector<U32> Framebuffer::get_rectangle(U16 x, U16 y, U16 w, U16 h) const {
    check_rectangle_bounds(x, y, w, h);
    
    std::vector<U32> result;
    result.reserve(static_cast<size_t>(w) * h);
    
    for (U16 row = 0; row < h; ++row) {
        size_t start_idx = pixel_index(x, y + row);
        result.insert(result.end(), 
                     pixels_.begin() + start_idx, 
                     pixels_.begin() + start_idx + w);
    }
    
    return result;
}

void Framebuffer::set_rectangle(U16 x, U16 y, U16 w, U16 h, const std::vector<U32>& pixels) {
    check_rectangle_bounds(x, y, w, h);
    
    if (pixels.size() != static_cast<size_t>(w) * h) {
        throw std::invalid_argument("Pixel data size does not match rectangle dimensions");
    }
    
    size_t src_idx = 0;
    for (U16 row = 0; row < h; ++row) {
        size_t dst_idx = pixel_index(x, y + row);
        std::copy(pixels.begin() + src_idx, 
                 pixels.begin() + src_idx + w,
                 pixels_.begin() + dst_idx);
        src_idx += w;
    }
}

void Framebuffer::copy_rectangle(U16 src_x, U16 src_y, U16 dst_x, U16 dst_y, U16 w, U16 h) {
    check_rectangle_bounds(src_x, src_y, w, h);
    check_rectangle_bounds(dst_x, dst_y, w, h);
    
    // Get source pixels first to handle overlapping regions
    std::vector<U32> temp = get_rectangle(src_x, src_y, w, h);
    set_rectangle(dst_x, dst_y, w, h, temp);
}

void Framebuffer::fill_rectangle(U16 x, U16 y, U16 w, U16 h, U32 color) {
    check_rectangle_bounds(x, y, w, h);
    
    for (U16 row = 0; row < h; ++row) {
        size_t start_idx = pixel_index(x, y + row);
        std::fill(pixels_.begin() + start_idx,
                 pixels_.begin() + start_idx + w,
                 color);
    }
}

void Framebuffer::mark_dirty(U16 x, U16 y, U16 w, U16 h) {
    mark_dirty(Rectangle(x, y, w, h));
}

void Framebuffer::mark_dirty(const Rectangle& rect) {
    // Validate rectangle
    if (rect.x + rect.width > width_ || rect.y + rect.height > height_) {
        throw std::out_of_range("Dirty region out of bounds");
    }
    
    // Simple implementation: just add the rectangle
    // A more sophisticated implementation could merge overlapping rectangles
    dirty_regions_.insert(rect);
}

void Framebuffer::mark_all_dirty() {
    dirty_regions_.clear();
    dirty_regions_.insert(Rectangle(0, 0, width_, height_));
}

void Framebuffer::clear_dirty_regions() {
    dirty_regions_.clear();
}

void Framebuffer::clear(U32 color) {
    std::fill(pixels_.begin(), pixels_.end(), color);
}

void Framebuffer::resize(U16 new_width, U16 new_height) {
    width_ = new_width;
    height_ = new_height;
    pixels_.clear();
    pixels_.resize(static_cast<size_t>(width_) * height_, 0);
    dirty_regions_.clear();
}

}
