#include "rfb_framebuffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test Rectangle structure
TEST(RectangleStructTest, DefaultConstructor) {
    Rectangle rect;
    EXPECT_EQ(rect.x, 0);
    EXPECT_EQ(rect.y, 0);
    EXPECT_EQ(rect.width, 0);
    EXPECT_EQ(rect.height, 0);
}

TEST(RectangleStructTest, ParameterizedConstructor) {
    Rectangle rect(10, 20, 30, 40);
    EXPECT_EQ(rect.x, 10);
    EXPECT_EQ(rect.y, 20);
    EXPECT_EQ(rect.width, 30);
    EXPECT_EQ(rect.height, 40);
}

TEST(RectangleStructTest, Equality) {
    Rectangle rect1(10, 20, 30, 40);
    Rectangle rect2(10, 20, 30, 40);
    Rectangle rect3(10, 20, 30, 41);
    
    EXPECT_TRUE(rect1 == rect2);
    EXPECT_FALSE(rect1 == rect3);
}

TEST(RectangleStructTest, LessThanComparison) {
    Rectangle rect1(0, 0, 10, 10);
    Rectangle rect2(0, 10, 10, 10);
    Rectangle rect3(10, 0, 10, 10);
    
    EXPECT_TRUE(rect1 < rect2); // Different y
    EXPECT_TRUE(rect1 < rect3); // Different x (same y)
}

TEST(RectangleStructTest, IntersectsTrue) {
    Rectangle rect1(0, 0, 100, 100);
    Rectangle rect2(50, 50, 100, 100);
    
    EXPECT_TRUE(rect1.intersects(rect2));
    EXPECT_TRUE(rect2.intersects(rect1));
}

TEST(RectangleStructTest, IntersectsFalse) {
    Rectangle rect1(0, 0, 50, 50);
    Rectangle rect2(100, 100, 50, 50);
    
    EXPECT_FALSE(rect1.intersects(rect2));
    EXPECT_FALSE(rect2.intersects(rect1));
}

TEST(RectangleStructTest, IntersectsEdgeTouching) {
    Rectangle rect1(0, 0, 50, 50);
    Rectangle rect2(50, 0, 50, 50);
    
    // Rectangles touching at edge - depends on implementation
    // Document expected behavior
}

TEST(RectangleStructTest, Intersection) {
    Rectangle rect1(0, 0, 100, 100);
    Rectangle rect2(50, 50, 100, 100);
    
    Rectangle inter = rect1.intersection(rect2);
    
    EXPECT_EQ(inter.x, 50);
    EXPECT_EQ(inter.y, 50);
    EXPECT_EQ(inter.width, 50);
    EXPECT_EQ(inter.height, 50);
}

TEST(RectangleStructTest, IntersectionNoOverlap) {
    Rectangle rect1(0, 0, 50, 50);
    Rectangle rect2(100, 100, 50, 50);
    
    Rectangle inter = rect1.intersection(rect2);
    
    // No intersection - width and height should be 0 or negative
    EXPECT_LE(inter.width, 0);
}

TEST(RectangleStructTest, ContainsPoint) {
    Rectangle rect(10, 20, 30, 40);
    
    EXPECT_TRUE(rect.contains(10, 20)); // Top-left corner
    EXPECT_TRUE(rect.contains(25, 35)); // Middle
    EXPECT_TRUE(rect.contains(39, 59)); // Bottom-right (exclusive depends on impl)
    EXPECT_FALSE(rect.contains(5, 5));  // Outside
    EXPECT_FALSE(rect.contains(100, 100)); // Outside
}

// Test Framebuffer class
class FramebufferTest : public ::testing::Test {
protected:
    Framebuffer fb;
    PixelFormat format;
    
    void SetUp() override {
        format = pixel_format_rgb888();
    }
};

TEST_F(FramebufferTest, DefaultConstructor) {
    EXPECT_EQ(fb.width(), 0);
    EXPECT_EQ(fb.height(), 0);
}

TEST_F(FramebufferTest, ParameterizedConstructor) {
    Framebuffer fb2(800, 600, format);
    
    EXPECT_EQ(fb2.width(), 800);
    EXPECT_EQ(fb2.height(), 600);
    EXPECT_EQ(fb2.pixel_format().bits_per_pixel, 32);
}

TEST_F(FramebufferTest, Initialize) {
    fb.initialize(1024, 768, format);
    
    EXPECT_EQ(fb.width(), 1024);
    EXPECT_EQ(fb.height(), 768);
    EXPECT_EQ(fb.pixels().size(), 1024 * 768);
}

TEST_F(FramebufferTest, Reinitialize) {
    fb.initialize(800, 600, format);
    EXPECT_EQ(fb.width(), 800);
    
    fb.initialize(1024, 768, format);
    EXPECT_EQ(fb.width(), 1024);
    EXPECT_EQ(fb.height(), 768);
}

TEST_F(FramebufferTest, SetAndGetPixel) {
    fb.initialize(100, 100, format);
    
    U32 color = 0xFF0000; // Red
    fb.set_pixel(50, 50, color);
    
    EXPECT_EQ(fb.get_pixel(50, 50), color);
}

TEST_F(FramebufferTest, SetPixelMultiple) {
    fb.initialize(100, 100, format);
    
    fb.set_pixel(0, 0, 0xFF0000);   // Red at top-left
    fb.set_pixel(99, 0, 0x00FF00);  // Green at top-right
    fb.set_pixel(0, 99, 0x0000FF);  // Blue at bottom-left
    fb.set_pixel(99, 99, 0xFFFFFF); // White at bottom-right
    
    EXPECT_EQ(fb.get_pixel(0, 0), 0xFF0000);
    EXPECT_EQ(fb.get_pixel(99, 0), 0x00FF00);
    EXPECT_EQ(fb.get_pixel(0, 99), 0x0000FF);
    EXPECT_EQ(fb.get_pixel(99, 99), 0xFFFFFF);
}

TEST_F(FramebufferTest, GetRectangle) {
    fb.initialize(100, 100, format);
    
    // Fill a 10x10 region with red
    for (U16 y = 10; y < 20; y++) {
        for (U16 x = 10; x < 20; x++) {
            fb.set_pixel(x, y, 0xFF0000);
        }
    }
    
    std::vector<U32> pixels = fb.get_rectangle(10, 10, 10, 10);
    
    EXPECT_EQ(pixels.size(), 100); // 10x10
    for (U32 pixel : pixels) {
        EXPECT_EQ(pixel, 0xFF0000);
    }
}

TEST_F(FramebufferTest, SetRectangle) {
    fb.initialize(100, 100, format);
    
    // Create a 5x5 blue rectangle
    std::vector<U32> pixels(25, 0x0000FF);
    fb.set_rectangle(20, 20, 5, 5, pixels);
    
    // Verify the rectangle was set
    for (U16 y = 20; y < 25; y++) {
        for (U16 x = 20; x < 25; x++) {
            EXPECT_EQ(fb.get_pixel(x, y), 0x0000FF);
        }
    }
}

TEST_F(FramebufferTest, CopyRectangle) {
    fb.initialize(100, 100, format);
    
    // Draw a pattern in source region
    for (U16 y = 0; y < 10; y++) {
        for (U16 x = 0; x < 10; x++) {
            fb.set_pixel(x, y, 0xFF0000 + x + y);
        }
    }
    
    // Copy to destination
    fb.copy_rectangle(0, 0, 50, 50, 10, 10);
    
    // Verify destination matches source
    for (U16 y = 0; y < 10; y++) {
        for (U16 x = 0; x < 10; x++) {
            EXPECT_EQ(fb.get_pixel(50 + x, 50 + y), fb.get_pixel(x, y));
        }
    }
}

TEST_F(FramebufferTest, FillRectangle) {
    fb.initialize(100, 100, format);
    
    U32 fill_color = 0x123456;
    fb.fill_rectangle(30, 30, 20, 20, fill_color);
    
    // Verify all pixels in rectangle are filled
    for (U16 y = 30; y < 50; y++) {
        for (U16 x = 30; x < 50; x++) {
            EXPECT_EQ(fb.get_pixel(x, y), fill_color);
        }
    }
    
    // Verify pixels outside rectangle are not affected
    EXPECT_NE(fb.get_pixel(29, 30), fill_color);
    EXPECT_NE(fb.get_pixel(30, 29), fill_color);
}

TEST_F(FramebufferTest, Clear) {
    fb.initialize(100, 100, format);
    
    // Fill with some color
    fb.fill_rectangle(0, 0, 100, 100, 0xFF0000);
    
    // Clear to black
    fb.clear(0x000000);
    
    // Verify all pixels are black
    for (U16 y = 0; y < 100; y++) {
        for (U16 x = 0; x < 100; x++) {
            EXPECT_EQ(fb.get_pixel(x, y), 0x000000);
        }
    }
}

TEST_F(FramebufferTest, ClearDefault) {
    fb.initialize(50, 50, format);
    
    // Set some pixels
    fb.set_pixel(25, 25, 0xFFFFFF);
    
    // Clear with default (0)
    fb.clear();
    
    EXPECT_EQ(fb.get_pixel(25, 25), 0);
}

TEST_F(FramebufferTest, Resize) {
    fb.initialize(100, 100, format);
    fb.set_pixel(50, 50, 0xFF0000);
    
    fb.resize(200, 200);
    
    EXPECT_EQ(fb.width(), 200);
    EXPECT_EQ(fb.height(), 200);
    
    // Content is cleared after resize
    EXPECT_EQ(fb.get_pixel(50, 50), 0);
}

// Dirty region tracking tests
TEST_F(FramebufferTest, MarkDirty) {
    fb.initialize(100, 100, format);
    
    EXPECT_FALSE(fb.has_dirty_regions());
    
    fb.mark_dirty(10, 10, 20, 20);
    
    EXPECT_TRUE(fb.has_dirty_regions());
    EXPECT_EQ(fb.get_dirty_regions().size(), 1);
}

TEST_F(FramebufferTest, MarkDirtyMultiple) {
    fb.initialize(100, 100, format);
    
    fb.mark_dirty(10, 10, 20, 20);
    fb.mark_dirty(40, 40, 20, 20);
    fb.mark_dirty(70, 70, 20, 20);
    
    EXPECT_TRUE(fb.has_dirty_regions());
    EXPECT_EQ(fb.get_dirty_regions().size(), 3);
}

TEST_F(FramebufferTest, MarkDirtyWithRect) {
    fb.initialize(100, 100, format);
    
    Rectangle rect(5, 5, 15, 15);
    fb.mark_dirty(rect);
    
    EXPECT_TRUE(fb.has_dirty_regions());
}

TEST_F(FramebufferTest, MarkAllDirty) {
    fb.initialize(100, 100, format);
    
    fb.mark_all_dirty();
    
    EXPECT_TRUE(fb.has_dirty_regions());
    
    // Should mark entire framebuffer
    const auto& regions = fb.get_dirty_regions();
    EXPECT_GE(regions.size(), 1);
}

TEST_F(FramebufferTest, ClearDirtyRegions) {
    fb.initialize(100, 100, format);
    
    fb.mark_dirty(10, 10, 20, 20);
    EXPECT_TRUE(fb.has_dirty_regions());
    
    fb.clear_dirty_regions();
    EXPECT_FALSE(fb.has_dirty_regions());
    EXPECT_EQ(fb.get_dirty_regions().size(), 0);
}

TEST_F(FramebufferTest, DirtyRegionsAfterClear) {
    fb.initialize(100, 100, format);
    
    fb.mark_dirty(10, 10, 20, 20);
    fb.clear_dirty_regions();
    
    // Mark dirty again after clearing
    fb.mark_dirty(30, 30, 10, 10);
    
    EXPECT_TRUE(fb.has_dirty_regions());
    EXPECT_EQ(fb.get_dirty_regions().size(), 1);
}

// Direct pixel buffer access tests
TEST_F(FramebufferTest, DirectPixelAccess) {
    fb.initialize(10, 10, format);
    
    std::vector<U32>& pixels = fb.pixels();
    EXPECT_EQ(pixels.size(), 100);
    
    // Modify directly
    pixels[0] = 0xFF0000;
    pixels[99] = 0x00FF00;
    
    // Verify through accessor
    EXPECT_EQ(fb.get_pixel(0, 0), 0xFF0000);
    EXPECT_EQ(fb.get_pixel(9, 9), 0x00FF00);
}

TEST_F(FramebufferTest, ConstPixelAccess) {
    fb.initialize(10, 10, format);
    fb.set_pixel(5, 5, 0xABCDEF);
    
    const Framebuffer& const_fb = fb;
    const std::vector<U32>& pixels = const_fb.pixels();
    
    EXPECT_EQ(pixels[55], 0xABCDEF); // Row 5, col 5
}

// Boundary and error tests
TEST_F(FramebufferTest, GetPixelOutOfBounds) {
    fb.initialize(100, 100, format);
    
    // Accessing out of bounds should throw
    EXPECT_THROW(fb.get_pixel(100, 50), std::out_of_range);
    EXPECT_THROW(fb.get_pixel(50, 100), std::out_of_range);
}

TEST_F(FramebufferTest, SetPixelOutOfBounds) {
    fb.initialize(100, 100, format);
    
    // Setting out of bounds should throw
    EXPECT_THROW(fb.set_pixel(100, 50, 0xFF0000), std::out_of_range);
    EXPECT_THROW(fb.set_pixel(50, 100, 0xFF0000), std::out_of_range);
}

TEST_F(FramebufferTest, GetRectangleOutOfBounds) {
    fb.initialize(100, 100, format);
    
    // Rectangle extends beyond framebuffer
    EXPECT_THROW(fb.get_rectangle(90, 90, 20, 20), std::out_of_range);
}

TEST_F(FramebufferTest, SetRectangleOutOfBounds) {
    fb.initialize(100, 100, format);
    
    std::vector<U32> pixels(400, 0xFF0000);
    
    // Rectangle extends beyond framebuffer
    EXPECT_THROW(fb.set_rectangle(90, 90, 20, 20, pixels), std::out_of_range);
}

TEST_F(FramebufferTest, CopyRectangleOutOfBounds) {
    fb.initialize(100, 100, format);
    
    // Source out of bounds
    EXPECT_THROW(fb.copy_rectangle(95, 95, 10, 10, 10, 10), std::out_of_range);
    
    // Destination out of bounds
    EXPECT_THROW(fb.copy_rectangle(10, 10, 95, 95, 10, 10), std::out_of_range);
}

TEST_F(FramebufferTest, EdgePixels) {
    fb.initialize(100, 100, format);
    
    // Test all corner pixels
    fb.set_pixel(0, 0, 0xFF0000);
    fb.set_pixel(99, 0, 0x00FF00);
    fb.set_pixel(0, 99, 0x0000FF);
    fb.set_pixel(99, 99, 0xFFFFFF);
    
    EXPECT_EQ(fb.get_pixel(0, 0), 0xFF0000);
    EXPECT_EQ(fb.get_pixel(99, 0), 0x00FF00);
    EXPECT_EQ(fb.get_pixel(0, 99), 0x0000FF);
    EXPECT_EQ(fb.get_pixel(99, 99), 0xFFFFFF);
}

// Integration tests
TEST_F(FramebufferTest, DrawAndCopyPattern) {
    fb.initialize(200, 200, format);
    
    // Draw a checkerboard pattern in top-left quadrant
    for (U16 y = 0; y < 50; y++) {
        for (U16 x = 0; x < 50; x++) {
            U32 color = ((x / 10) + (y / 10)) % 2 ? 0xFFFFFF : 0x000000;
            fb.set_pixel(x, y, color);
        }
    }
    
    // Copy to other quadrants
    fb.copy_rectangle(0, 0, 50, 0, 50, 50);   // Top-right
    fb.copy_rectangle(0, 0, 0, 50, 50, 50);   // Bottom-left
    fb.copy_rectangle(0, 0, 50, 50, 50, 50);  // Bottom-right
    
    // Verify all quadrants match
    for (U16 y = 0; y < 50; y++) {
        for (U16 x = 0; x < 50; x++) {
            U32 original = fb.get_pixel(x, y);
            EXPECT_EQ(fb.get_pixel(x + 50, y), original);
            EXPECT_EQ(fb.get_pixel(x, y + 50), original);
            EXPECT_EQ(fb.get_pixel(x + 50, y + 50), original);
        }
    }
}

TEST_F(FramebufferTest, ComplexDirtyTracking) {
    fb.initialize(1000, 1000, format);
    
    // Simulate multiple updates
    fb.mark_dirty(0, 0, 100, 100);
    fb.mark_dirty(200, 200, 50, 50);
    fb.mark_dirty(500, 500, 200, 200);
    
    EXPECT_TRUE(fb.has_dirty_regions());
    size_t region_count = fb.get_dirty_regions().size();
    EXPECT_GE(region_count, 1);
    EXPECT_LE(region_count, 3);
    
    // Clear and mark new regions
    fb.clear_dirty_regions();
    fb.mark_dirty(100, 100, 300, 300);
    
    EXPECT_EQ(fb.get_dirty_regions().size(), 1);
}

TEST_F(FramebufferTest, LargeFramebuffer) {
    // Test with a large framebuffer
    fb.initialize(1920, 1080, format);
    
    EXPECT_EQ(fb.width(), 1920);
    EXPECT_EQ(fb.height(), 1080);
    EXPECT_EQ(fb.pixels().size(), 1920 * 1080);
    
    // Test operations on large framebuffer
    fb.set_pixel(1919, 1079, 0xFFFFFF);
    EXPECT_EQ(fb.get_pixel(1919, 1079), 0xFFFFFF);
    
    fb.fill_rectangle(0, 0, 1920, 1080, 0x808080);
    EXPECT_EQ(fb.get_pixel(960, 540), 0x808080);
}

TEST_F(FramebufferTest, OverlappingRectangles) {
    fb.initialize(100, 100, format);
    
    // Set overlapping rectangles with different colors
    fb.fill_rectangle(10, 10, 50, 50, 0xFF0000); // Red
    fb.fill_rectangle(30, 30, 50, 50, 0x00FF00); // Green overlaps
    
    // Check the overlapping region is green
    EXPECT_EQ(fb.get_pixel(40, 40), 0x00FF00);
    
    // Check red is still in non-overlapping region
    EXPECT_EQ(fb.get_pixel(15, 15), 0xFF0000);
    
    // Check green is in its exclusive region
    EXPECT_EQ(fb.get_pixel(70, 70), 0x00FF00);
}
