#include "rfb_messages.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test SetPixelFormat message
TEST(SetPixelFormatMsgTest, Constants) {
    EXPECT_EQ(SetPixelFormatMsg::MESSAGE_TYPE, 0);
    EXPECT_EQ(SetPixelFormatMsg::SIZE, 20);
}

TEST(SetPixelFormatMsgTest, Serialization) {
    SetPixelFormatMsg msg;
    msg.pixel_format = pixel_format_rgb888();
    
    std::vector<U8> data = serialize(msg);
    
    // Should be 20 bytes: 1 type + 3 padding + 16 pixel format
    EXPECT_EQ(data.size(), 20);
    EXPECT_EQ(data[0], 0); // Message type
    
    // Check pixel format fields are present
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u8(), 32); // bits_per_pixel
    EXPECT_EQ(buf.read_u8(), 24); // depth
}

// Test SetEncodings message
TEST(SetEncodingsMsgTest, Constants) {
    EXPECT_EQ(SetEncodingsMsg::MESSAGE_TYPE, 2);
}

TEST(SetEncodingsMsgTest, SizeCalculation) {
    SetEncodingsMsg msg;
    msg.encodings = {0, 1, 2};
    
    // 1 byte type + 1 byte padding + 2 bytes count + 3*4 bytes encodings = 16 bytes
    EXPECT_EQ(msg.size(), 16);
}

TEST(SetEncodingsMsgTest, SerializationEmpty) {
    SetEncodingsMsg msg;
    // Empty encodings list
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 1 padding + 2 count + 0 encodings = 4 bytes
    EXPECT_EQ(data.size(), 4);
    EXPECT_EQ(data[0], 2); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 0); // Count should be 0
}

TEST(SetEncodingsMsgTest, SerializationWithEncodings) {
    SetEncodingsMsg msg;
    msg.encodings = {0, 1, 2, 5, 16, -239};
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 1 padding + 2 count + 6*4 encodings = 28 bytes
    EXPECT_EQ(data.size(), 28);
    EXPECT_EQ(data[0], 2); // Message type
    
    Buffer buf(data);
    buf.skip(2); // Skip type and padding
    EXPECT_EQ(buf.read_u16(), 6); // Count
    
    // Verify encodings
    EXPECT_EQ(buf.read_s32(), 0);
    EXPECT_EQ(buf.read_s32(), 1);
    EXPECT_EQ(buf.read_s32(), 2);
    EXPECT_EQ(buf.read_s32(), 5);
    EXPECT_EQ(buf.read_s32(), 16);
    EXPECT_EQ(buf.read_s32(), -239);
}

// Test FramebufferUpdateRequest message
TEST(FramebufferUpdateRequestMsgTest, Constants) {
    EXPECT_EQ(FramebufferUpdateRequestMsg::MESSAGE_TYPE, 3);
    EXPECT_EQ(FramebufferUpdateRequestMsg::SIZE, 10);
}

TEST(FramebufferUpdateRequestMsgTest, Serialization) {
    FramebufferUpdateRequestMsg msg;
    msg.incremental = 1;
    msg.x_position = 100;
    msg.y_position = 200;
    msg.width = 640;
    msg.height = 480;
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 10);
    EXPECT_EQ(data[0], 3); // Message type
    
    Buffer buf(data);
    buf.skip(1); // Skip type
    EXPECT_EQ(buf.read_u8(), 1);   // incremental
    EXPECT_EQ(buf.read_u16(), 100); // x_position
    EXPECT_EQ(buf.read_u16(), 200); // y_position
    EXPECT_EQ(buf.read_u16(), 640); // width
    EXPECT_EQ(buf.read_u16(), 480); // height
}

TEST(FramebufferUpdateRequestMsgTest, IncrementalFlag) {
    FramebufferUpdateRequestMsg msg1;
    msg1.incremental = 0;
    msg1.x_position = 0;
    msg1.y_position = 0;
    msg1.width = 800;
    msg1.height = 600;
    
    std::vector<U8> data1 = serialize(msg1);
    EXPECT_EQ(data1[1], 0); // Non-incremental
    
    FramebufferUpdateRequestMsg msg2;
    msg2.incremental = 1;
    msg2.x_position = 0;
    msg2.y_position = 0;
    msg2.width = 800;
    msg2.height = 600;
    
    std::vector<U8> data2 = serialize(msg2);
    EXPECT_EQ(data2[1], 1); // Incremental
}

// Test KeyEvent message
TEST(KeyEventMsgTest, Constants) {
    EXPECT_EQ(KeyEventMsg::MESSAGE_TYPE, 4);
    EXPECT_EQ(KeyEventMsg::SIZE, 8);
}

TEST(KeyEventMsgTest, SerializationKeyDown) {
    KeyEventMsg msg;
    msg.down_flag = 1;
    msg.key = 0x61; // 'a' key
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 8);
    EXPECT_EQ(data[0], 4); // Message type
    EXPECT_EQ(data[1], 1); // down_flag
    
    Buffer buf(data);
    buf.skip(4); // Skip type, down_flag, and 2 bytes padding
    EXPECT_EQ(buf.read_u32(), 0x61); // key
}

TEST(KeyEventMsgTest, SerializationKeyUp) {
    KeyEventMsg msg;
    msg.down_flag = 0;
    msg.key = 0xFF0D; // Enter key (XK_Return)
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 8);
    EXPECT_EQ(data[0], 4); // Message type
    EXPECT_EQ(data[1], 0); // down_flag
    
    Buffer buf(data);
    buf.skip(4); // Skip type, down_flag, and padding
    EXPECT_EQ(buf.read_u32(), 0xFF0D); // key
}

// Test PointerEvent message
TEST(PointerEventMsgTest, Constants) {
    EXPECT_EQ(PointerEventMsg::MESSAGE_TYPE, 5);
    EXPECT_EQ(PointerEventMsg::SIZE, 6);
}

TEST(PointerEventMsgTest, SerializationNoButtons) {
    PointerEventMsg msg;
    msg.button_mask = 0;
    msg.x_position = 320;
    msg.y_position = 240;
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 6);
    EXPECT_EQ(data[0], 5); // Message type
    EXPECT_EQ(data[1], 0); // button_mask
    
    Buffer buf(data);
    buf.skip(2); // Skip type and button_mask
    EXPECT_EQ(buf.read_u16(), 320); // x_position
    EXPECT_EQ(buf.read_u16(), 240); // y_position
}

TEST(PointerEventMsgTest, SerializationWithButtons) {
    PointerEventMsg msg;
    msg.button_mask = 0b00000011; // Left and right buttons
    msg.x_position = 100;
    msg.y_position = 200;
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data.size(), 6);
    EXPECT_EQ(data[0], 5); // Message type
    EXPECT_EQ(data[1], 0b00000011); // button_mask
}

TEST(PointerEventMsgTest, ButtonMaskBits) {
    // Test different button combinations
    PointerEventMsg msg;
    msg.x_position = 0;
    msg.y_position = 0;
    
    // Left button (bit 0)
    msg.button_mask = 0b00000001;
    std::vector<U8> data = serialize(msg);
    EXPECT_EQ(data[1], 0b00000001);
    
    // Middle button (bit 1)
    msg.button_mask = 0b00000010;
    data = serialize(msg);
    EXPECT_EQ(data[1], 0b00000010);
    
    // Right button (bit 2)
    msg.button_mask = 0b00000100;
    data = serialize(msg);
    EXPECT_EQ(data[1], 0b00000100);
    
    // All buttons
    msg.button_mask = 0b00000111;
    data = serialize(msg);
    EXPECT_EQ(data[1], 0b00000111);
}

// Test ClientCutText message
TEST(ClientCutTextMsgTest, Constants) {
    EXPECT_EQ(ClientCutTextMsg::MESSAGE_TYPE, 6);
}

TEST(ClientCutTextMsgTest, SizeCalculation) {
    ClientCutTextMsg msg;
    msg.text = "Hello";
    
    // 1 type + 3 padding + 4 length + 5 text = 13 bytes
    EXPECT_EQ(msg.size(), 13);
}

TEST(ClientCutTextMsgTest, SerializationEmpty) {
    ClientCutTextMsg msg;
    msg.text = "";
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 0 text = 8 bytes
    EXPECT_EQ(data.size(), 8);
    EXPECT_EQ(data[0], 6); // Message type
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 0); // Length should be 0
}

TEST(ClientCutTextMsgTest, SerializationWithText) {
    ClientCutTextMsg msg;
    msg.text = "Hello, VNC!";
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 11 text = 19 bytes
    EXPECT_EQ(data.size(), 19);
    EXPECT_EQ(data[0], 6); // Message type
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 11); // Length
    
    // Verify text content
    std::vector<U8> text_bytes = buf.read_bytes(11);
    std::string text(text_bytes.begin(), text_bytes.end());
    EXPECT_EQ(text, "Hello, VNC!");
}

TEST(ClientCutTextMsgTest, SerializationLongText) {
    ClientCutTextMsg msg;
    msg.text = std::string(1000, 'A'); // 1000 'A' characters
    
    std::vector<U8> data = serialize(msg);
    
    // 1 type + 3 padding + 4 length + 1000 text = 1008 bytes
    EXPECT_EQ(data.size(), 1008);
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    EXPECT_EQ(buf.read_u32(), 1000); // Length
}

TEST(ClientCutTextMsgTest, SerializationUTF8) {
    ClientCutTextMsg msg;
    msg.text = "Hello 世界"; // Mixed ASCII and UTF-8
    
    std::vector<U8> data = serialize(msg);
    
    EXPECT_EQ(data[0], 6); // Message type
    
    Buffer buf(data);
    buf.skip(4); // Skip type and padding
    U32 length = buf.read_u32();
    
    // Length should match the byte length of UTF-8 string
    EXPECT_EQ(length, msg.text.length());
    
    // Verify text content
    std::vector<U8> text_bytes = buf.read_bytes(length);
    std::string text(text_bytes.begin(), text_bytes.end());
    EXPECT_EQ(text, msg.text);
}

// Integration tests - serialize and verify complete messages
TEST(MessagesIntegrationTest, SetPixelFormatComplete) {
    SetPixelFormatMsg msg;
    msg.pixel_format = pixel_format_rgb565();
    
    std::vector<U8> data = serialize(msg);
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u8(), 0); // Type
    buf.skip(3); // Padding
    
    // Verify pixel format
    EXPECT_EQ(buf.read_u8(), 16); // bits_per_pixel
    EXPECT_EQ(buf.read_u8(), 16); // depth
    U8 big_endian = buf.read_u8();
    U8 true_color = buf.read_u8();
    EXPECT_EQ(true_color, 1);
    EXPECT_EQ(buf.read_u16(), 31); // red_max
    EXPECT_EQ(buf.read_u16(), 63); // green_max
    EXPECT_EQ(buf.read_u16(), 31); // blue_max
}

TEST(MessagesIntegrationTest, MultipleMessagesSequence) {
    // Test that we can serialize multiple messages correctly
    std::vector<U8> all_data;
    
    // SetPixelFormat
    SetPixelFormatMsg msg1;
    msg1.pixel_format = pixel_format_rgb888();
    std::vector<U8> data1 = serialize(msg1);
    all_data.insert(all_data.end(), data1.begin(), data1.end());
    
    // FramebufferUpdateRequest
    FramebufferUpdateRequestMsg msg2;
    msg2.incremental = 0;
    msg2.x_position = 0;
    msg2.y_position = 0;
    msg2.width = 1024;
    msg2.height = 768;
    std::vector<U8> data2 = serialize(msg2);
    all_data.insert(all_data.end(), data2.begin(), data2.end());
    
    // KeyEvent
    KeyEventMsg msg3;
    msg3.down_flag = 1;
    msg3.key = 65; // 'A'
    std::vector<U8> data3 = serialize(msg3);
    all_data.insert(all_data.end(), data3.begin(), data3.end());
    
    // Total size should be 20 + 10 + 8 = 38 bytes
    EXPECT_EQ(all_data.size(), 38);
    
    // Verify message types in sequence
    EXPECT_EQ(all_data[0], 0);  // SetPixelFormat
    EXPECT_EQ(all_data[20], 3); // FramebufferUpdateRequest
    EXPECT_EQ(all_data[30], 4); // KeyEvent
}
