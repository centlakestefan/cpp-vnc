#ifndef RFB_FRAMEBUFFER_HPP
#define RFB_FRAMEBUFFER_HPP

#include "rfb_types.hpp"
#include <vector>
#include <set>

namespace rfb {

// Rectangle structure for region tracking
struct Rectangle {
    U16 x;
    U16 y;
    U16 width;
    U16 height;
    
    Rectangle() : x(0), y(0), width(0), height(0) {}
    Rectangle(U16 x_, U16 y_, U16 w, U16 h) : x(x_), y(y_), width(w), height(h) {}
    
    bool operator<(const Rectangle& other) const {
        if (y != other.y) return y < other.y;
        if (x != other.x) return x < other.x;
        if (height != other.height) return height < other.height;
        return width < other.width;
    }
    
    bool operator==(const Rectangle& other) const {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }
    
    // Check if this rectangle intersects with another
    bool intersects(const Rectangle& other) const;
    
    // Get the intersection of two rectangles
    Rectangle intersection(const Rectangle& other) const;
    
    // Check if a point is inside the rectangle
    bool contains(U16 px, U16 py) const;
};

// Framebuffer class for storing pixel data
class Framebuffer {
public:
    // Constructors
    Framebuffer();
    Framebuffer(U16 width, U16 height, const PixelFormat& format);
    
    // Initialize or reinitialize the framebuffer
    void initialize(U16 width, U16 height, const PixelFormat& format);
    
    // Dimensions
    U16 width() const { return width_; }
    U16 height() const { return height_; }
    const PixelFormat& pixel_format() const { return format_; }
    
    // Pixel access - single pixel operations
    // Coordinates are (x, y) where (0, 0) is top-left
    U32 get_pixel(U16 x, U16 y) const;
    void set_pixel(U16 x, U16 y, U32 pixel);
    
    // Direct access to pixel buffer (row-major order)
    const std::vector<U32>& pixels() const { return pixels_; }
    std::vector<U32>& pixels() { return pixels_; }
    
    // Rectangle operations - copy rectangle data
    // Get pixels from a rectangle region
    std::vector<U32> get_rectangle(U16 x, U16 y, U16 w, U16 h) const;
    
    // Set pixels in a rectangle region
    void set_rectangle(U16 x, U16 y, U16 w, U16 h, const std::vector<U32>& pixels);
    
    // Copy rectangle from one location to another within the framebuffer
    void copy_rectangle(U16 src_x, U16 src_y, U16 dst_x, U16 dst_y, U16 w, U16 h);
    
    // Fill rectangle with a single color
    void fill_rectangle(U16 x, U16 y, U16 w, U16 h, U32 color);
    
    // Dirty region tracking for efficient updates
    // Mark a region as dirty (needs to be sent to clients)
    void mark_dirty(U16 x, U16 y, U16 w, U16 h);
    void mark_dirty(const Rectangle& rect);
    
    // Mark entire framebuffer as dirty
    void mark_all_dirty();
    
    // Get all dirty regions
    const std::set<Rectangle>& get_dirty_regions() const { return dirty_regions_; }
    
    // Clear all dirty regions
    void clear_dirty_regions();
    
    // Check if there are any dirty regions
    bool has_dirty_regions() const { return !dirty_regions_.empty(); }
    
    // Clear framebuffer to a single color
    void clear(U32 color = 0);
    
    // Resize the framebuffer (clears content)
    void resize(U16 new_width, U16 new_height);
    
private:
    U16 width_;
    U16 height_;
    PixelFormat format_;
    std::vector<U32> pixels_;  // Pixel data in row-major order
    std::set<Rectangle> dirty_regions_;
    
    // Helper to check bounds
    void check_bounds(U16 x, U16 y) const;
    void check_rectangle_bounds(U16 x, U16 y, U16 w, U16 h) const;
    
    // Helper to calculate pixel index
    size_t pixel_index(U16 x, U16 y) const {
        return static_cast<size_t>(y) * width_ + x;
    }
};

}

#endif
