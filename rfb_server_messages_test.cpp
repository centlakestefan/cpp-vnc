#include "rfb_server_messages.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test Rectangle structure
TEST(RectangleTest, HeaderSize) {
    EXPECT_EQ(Rectangle::HEADER_SIZE, 12);
}

TEST(RectangleTest, Initialization) {
    Rectangle rect;
    rect.x_position = 10;
    rect.y_position = 20;
    rect.width = 100;
    rect.height = 200;
    rect.encoding_type = 0; // Raw
    rect.pixel_data = {1, 2, 3, 4};
    
    EXPECT_EQ(rect.x_position, 10);
    EXPECT_EQ(rect.y_position, 20);
    EXPECT_EQ(rect.width, 100);
    EXPECT_EQ(rect.height, 200);
    EXPECT_EQ(rect.encoding_type, 0);
    EXPECT_EQ(rect.pixel_data.size(), 4);
}

// Test FramebufferUpdate message
TEST(FramebufferUpdateMsgTest, Constants) {
    EXPECT_EQ(FramebufferUpdateMsg::MESSAGE_TYPE, 0);
}

TEST(FramebufferUpdateMsgTest, SizeCalculationEmpty) {
    FramebufferUpdateMsg msg;
    
    // 1 type + 1 padding + 2 count = 4 bytes (no rectangles)
    size_t size = msg.size();
    EXPECT_EQ(size, 4);
}

TEST(FramebufferUpdateMsgTest, SizeCalculationWithRectangles) {
    FramebufferUpdateMsg msg;
    
    Rectangle rect1;
    rect1.x_position = 0;
    rect1.y_position = 0;
    rect1.width = 10;
    rect1.height = 10;
    rect1.encoding_type = 0;
    rect1.pixel_data = std::vector<U8>(100, 0xFF); // 100 bytes
    
    Rectangle rect2;
    rect2.x_position = 10;
    rect2.y_position = 10;
    rect2.width = 20;
    rect2.height = 20;
    rect2.encoding_type = 1;
    rect2.pixel_data = std::vector<U8>(4, 0x00); // 4 bytes for CopyRect
    
    msg.rectangles.push_back(rect1);
    msg.rectangles.push_back(rect2);
    
    // 4 bytes header + 12 bytes rect1 header + 100 bytes rect1 data 
    //                + 12 bytes rect2 header + 4 bytes rect2 data = 132 bytes
    size_t size = msg.size();
    EXPECT_EQ(size, 132);
}

TEST(FramebufferUpdateMsgTest, SerializationEmpty) {
    FramebufferUpdateMsg msg;
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 4);
    EXPECT_EQ(data[0], 0); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 0); // Rectangle count
}

TEST(FramebufferUpdateMsgTest, SerializationSingleRectangle) {
    FramebufferUpdateMsg msg;
    
    Rectangle rect;
    rect.x_position = 50;
    rect.y_position = 100;
    rect.width = 200;
    rect.height = 150;
    rect.encoding_type = 0; // Raw
    rect.pixel_data = {0x01, 0x02, 0x03, 0x04};
    
    msg.rectangles.push_back(rect);
    
    std::vector<U8> data = serialize(msg);
    
    // 4 header + 12 rect header + 4 pixel data = 20 bytes
    EXPECT_EQ(data.size(), 20);
    EXPECT_EQ(data[0], 0); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 1); // Rectangle count
    
    // Verify rectangle header
    EXPECT_EQ(buf.read_u16(), 50);  // x_position
    EXPECT_EQ(buf.read_u16(), 100); // y_position
    EXPECT_EQ(buf.read_u16(), 200); // width
    EXPECT_EQ(buf.read_u16(), 150); // height
    EXPECT_EQ(buf.read_s32(), 0);   // encoding_type
    
    // Verify pixel data
    EXPECT_EQ(buf.read_u8(), 0x01);
    EXPECT_EQ(buf.read_u8(), 0x02);
    EXPECT_EQ(buf.read_u8(), 0x03);
    EXPECT_EQ(buf.read_u8(), 0x04);
}

TEST(FramebufferUpdateMsgTest, SerializationMultipleRectangles) {
    FramebufferUpdateMsg msg;
    
    Rectangle rect1;
    rect1.x_position = 0;
    rect1.y_position = 0;
    rect1.width = 10;
    rect1.height = 10;
    rect1.encoding_type = 0;
    rect1.pixel_data = {0xAA};
    
    Rectangle rect2;
    rect2.x_position = 10;
    rect2.y_position = 10;
    rect2.width = 20;
    rect2.height = 20;
    rect2.encoding_type = 1;
    rect2.pixel_data = {0xBB};
    
    Rectangle rect3;
    rect3.x_position = 30;
    rect3.y_position = 30;
    rect3.width = 5;
    rect3.height = 5;
    rect3.encoding_type = 2;
    rect3.pixel_data = {0xCC};
    
    msg.rectangles.push_back(rect1);
    msg.rectangles.push_back(rect2);
    msg.rectangles.push_back(rect3);
    
    std::vector<U8> data = serialize(msg);
    
    // 4 header + 3 * (12 rect header + 1 pixel data) = 43 bytes
    EXPECT_EQ(data.size(), 43);
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 3); // Rectangle count
    
    // Verify first rectangle
    EXPECT_EQ(buf.read_u16(), 0);
    EXPECT_EQ(buf.read_u16(), 0);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_s32(), 0);
    EXPECT_EQ(buf.read_u8(), 0xAA);
    
    // Verify second rectangle
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 20);
    EXPECT_EQ(buf.read_u16(), 20);
    EXPECT_EQ(buf.read_s32(), 1);
    EXPECT_EQ(buf.read_u8(), 0xBB);
    
    // Verify third rectangle
    EXPECT_EQ(buf.read_u16(), 30);
    EXPECT_EQ(buf.read_u16(), 30);
    EXPECT_EQ(buf.read_u16(), 5);
    EXPECT_EQ(buf.read_u16(), 5);
    EXPECT_EQ(buf.read_s32(), 2);
    EXPECT_EQ(buf.read_u8(), 0xCC);
}

// Test RGBColor structure
TEST(RGBColorTest, SizeConstant) {
    EXPECT_EQ(RGBColor::SIZE, 6);
}

TEST(RGBColorTest, Initialization) {
    RGBColor color;
    color.red = 0xFFFF;
    color.green = 0x8000;
    color.blue = 0x0000;
    
    EXPECT_EQ(color.red, 0xFFFF);
    EXPECT_EQ(color.green, 0x8000);
    EXPECT_EQ(color.blue, 0x0000);
}

// Test SetColorMapEntries message
TEST(SetColorMapEntriesMsgTest, Constants) {
    EXPECT_EQ(SetColorMapEntriesMsg::MESSAGE_TYPE, 1);
}

TEST(SetColorMapEntriesMsgTest, SizeCalculation) {
    SetColorMapEntriesMsg msg;
    msg.first_color = 0;
    
    RGBColor color1 = {0xFFFF, 0x0000, 0x0000};
    RGBColor color2 = {0x0000, 0xFFFF, 0x0000};
    RGBColor color3 = {0x0000, 0x0000, 0xFFFF};
    
    msg.colors.push_back(color1);
    msg.colors.push_back(color2);
    msg.colors.push_back(color3);
    
    // 1 type + 1 padding + 2 first_color + 2 count + 3*6 colors = 24 bytes
    EXPECT_EQ(msg.size(), 24);
}

TEST(SetColorMapEntriesMsgTest, SerializationEmpty) {
    SetColorMapEntriesMsg msg;
    msg.first_color = 10;
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 1 padding + 2 first_color + 2 count + 0 colors = 6 bytes
    EXPECT_EQ(data.size(), 6);
    EXPECT_EQ(data[0], 1); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 10); // first_color
    EXPECT_EQ(buf.read_u16(), 0);  // count
}

TEST(SetColorMapEntriesMsgTest, SerializationWithColors) {
    SetColorMapEntriesMsg msg;
    msg.first_color = 5;
    
    RGBColor red = {0xFFFF, 0x0000, 0x0000};
    RGBColor green = {0x0000, 0xFFFF, 0x0000};
    RGBColor blue = {0x0000, 0x0000, 0xFFFF};
    
    msg.colors.push_back(red);
    msg.colors.push_back(green);
    msg.colors.push_back(blue);
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 1 padding + 2 first_color + 2 count + 3*6 colors = 24 bytes
    EXPECT_EQ(data.size(), 24);
    EXPECT_EQ(data[0], 1); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 5); // first_color
    EXPECT_EQ(buf.read_u16(), 3); // count
    
    // Verify red color
    EXPECT_EQ(buf.read_u16(), 0xFFFF);
    EXPECT_EQ(buf.read_u16(), 0x0000);
    EXPECT_EQ(buf.read_u16(), 0x0000);
    
    // Verify green color
    EXPECT_EQ(buf.read_u16(), 0x0000);
    EXPECT_EQ(buf.read_u16(), 0xFFFF);
    EXPECT_EQ(buf.read_u16(), 0x0000);
    
    // Verify blue color
    EXPECT_EQ(buf.read_u16(), 0x0000);
    EXPECT_EQ(buf.read_u16(), 0x0000);
    EXPECT_EQ(buf.read_u16(), 0xFFFF);
}

// Test Bell message
TEST(BellMsgTest, Constants) {
    EXPECT_EQ(BellMsg::MESSAGE_TYPE, 2);
    EXPECT_EQ(BellMsg::SIZE, 1);
}

TEST(BellMsgTest, Serialization) {
    BellMsg msg;
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 1);
    EXPECT_EQ(data[0], 2); // Message type
}

// Test ServerCutText message
TEST(ServerCutTextMsgTest, Constants) {
    EXPECT_EQ(ServerCutTextMsg::MESSAGE_TYPE, 3);
}

TEST(ServerCutTextMsgTest, SizeCalculation) {
    ServerCutTextMsg msg;
    msg.text = "Hello";
    
    // 1 type + 3 padding + 4 length + 5 text = 13 bytes
    EXPECT_EQ(msg.size(), 13);
}

TEST(ServerCutTextMsgTest, SerializationEmpty) {
    ServerCutTextMsg msg;
    msg.text = "";
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 0 text = 8 bytes
    EXPECT_EQ(data.size(), 8);
    EXPECT_EQ(data[0], 3); // Message type
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 0); // Length should be 0
}

TEST(ServerCutTextMsgTest, SerializationWithText) {
    ServerCutTextMsg msg;
    msg.text = "Server clipboard content";
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 24 text = 32 bytes
    EXPECT_EQ(data.size(), 32);
    EXPECT_EQ(data[0], 3); // Message type
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 24); // Length
    
    // Verify text content
    std::vector<U8> text_bytes = buf.read_bytes(24);
    std::string text(text_bytes.begin(), text_bytes.end());
    EXPECT_EQ(text, "Server clipboard content");
}

TEST(ServerCutTextMsgTest, SerializationLongText) {
    ServerCutTextMsg msg;
    msg.text = std::string(2000, 'X'); // 2000 'X' characters
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 2000 text = 2008 bytes
    EXPECT_EQ(data.size(), 2008);
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 2000); // Length
}

// Integration tests
TEST(ServerMessagesIntegrationTest, FramebufferUpdateWithDifferentEncodings) {
    FramebufferUpdateMsg msg;
    
    // Raw encoding rectangle
    Rectangle raw_rect;
    raw_rect.x_position = 0;
    raw_rect.y_position = 0;
    raw_rect.width = 10;
    raw_rect.height = 10;
    raw_rect.encoding_type = 0;
    raw_rect.pixel_data = std::vector<U8>(400, 0xFF); // 10*10*4 bytes for RGB32
    
    // CopyRect encoding rectangle
    Rectangle copyrect;
    copyrect.x_position = 10;
    copyrect.y_position = 10;
    copyrect.width = 20;
    copyrect.height = 20;
    copyrect.encoding_type = 1;
    copyrect.pixel_data = {0x00, 0x05, 0x00, 0x0A}; // src_x=5, src_y=10
    
    msg.rectangles.push_back(raw_rect);
    msg.rectangles.push_back(copyrect);
    
    std::vector<U8> data = serialize(msg);
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u8(), 0); // Message type
    buf.skip(1); // Padding
    EXPECT_EQ(buf.read_u16(), 2); // Rectangle count
    
    // First rectangle (Raw)
    EXPECT_EQ(buf.read_u16(), 0);
    EXPECT_EQ(buf.read_u16(), 0);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_s32(), 0);
    buf.skip(400); // Skip pixel data
    
    // Second rectangle (CopyRect)
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 10);
    EXPECT_EQ(buf.read_u16(), 20);
    EXPECT_EQ(buf.read_u16(), 20);
    EXPECT_EQ(buf.read_s32(), 1);
}

TEST(ServerMessagesIntegrationTest, MessageSequence) {
    std::vector<U8> all_data;
    
    // FramebufferUpdate
    FramebufferUpdateMsg msg1;
    Rectangle rect;
    rect.x_position = 0;
    rect.y_position = 0;
    rect.width = 1;
    rect.height = 1;
    rect.encoding_type = 0;
    rect.pixel_data = {0x12, 0x34, 0x56, 0x78};
    msg1.rectangles.push_back(rect);
    std::vector<U8> data1 = serialize(msg1);
    all_data.insert(all_data.end(), data1.begin(), data1.end());
    
    // Bell
    BellMsg msg2;
    std::vector<U8> data2 = serialize(msg2);
    all_data.insert(all_data.end(), data2.begin(), data2.end());
    
    // ServerCutText
    ServerCutTextMsg msg3;
    msg3.text = "Test";
    std::vector<U8> data3 = serialize(msg3);
    all_data.insert(all_data.end(), data3.begin(), data3.end());
    
    // Verify message types in sequence
    EXPECT_EQ(all_data[0], 0);  // FramebufferUpdate
    size_t bell_pos = data1.size();
    EXPECT_EQ(all_data[bell_pos], 2); // Bell
    size_t cuttext_pos = bell_pos + data2.size();
    EXPECT_EQ(all_data[cuttext_pos], 3); // ServerCutText
}

TEST(ServerMessagesIntegrationTest, PseudoEncodingRectangles) {
    FramebufferUpdateMsg msg;
    
    // Cursor pseudo-encoding (encoding type -239)
    Rectangle cursor_rect;
    cursor_rect.x_position = 0;
    cursor_rect.y_position = 0;
    cursor_rect.width = 16;
    cursor_rect.height = 16;
    cursor_rect.encoding_type = -239;
    cursor_rect.pixel_data = std::vector<U8>(128, 0x00); // Cursor data
    
    // DesktopSize pseudo-encoding (encoding type -223)
    Rectangle desktop_rect;
    desktop_rect.x_position = 0;
    desktop_rect.y_position = 0;
    desktop_rect.width = 1024;
    desktop_rect.height = 768;
    desktop_rect.encoding_type = -223;
    desktop_rect.pixel_data = {}; // No pixel data for DesktopSize
    
    msg.rectangles.push_back(cursor_rect);
    msg.rectangles.push_back(desktop_rect);
    
    std::vector<U8> data = serialize(msg);
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 2); // Rectangle count
    
    // Cursor rectangle
    buf.skip(8); // Skip position and size
    EXPECT_EQ(buf.read_s32(), -239); // Cursor pseudo-encoding
    
    buf.skip(128); // Skip cursor data
    
    // Desktop size rectangle
    buf.skip(4); // Skip position
    EXPECT_EQ(buf.read_u16(), 1024); // New width
    EXPECT_EQ(buf.read_u16(), 768);  // New height
    EXPECT_EQ(buf.read_s32(), -223); // DesktopSize pseudo-encoding
}
