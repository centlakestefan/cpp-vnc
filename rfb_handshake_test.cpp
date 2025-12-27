#include "rfb_handshake.hpp"
#include "rfb_buffer.hpp"
#include <gtest/gtest.h>

using namespace rfb;

// Test ProtocolVersion structure
TEST(ProtocolVersionTest, Constants) {
    EXPECT_EQ(ProtocolVersion::SIZE, 12);
    EXPECT_STREQ(ProtocolVersion::FORMAT, "RFB %03d.%03d\n");
}

TEST(ProtocolVersionTest, SerializationVersion3_8) {
    ProtocolVersion version;
    version.major = 3;
    version.minor = 8;
    
    std::vector<U8> data = serialize(version);
    
    EXPECT_EQ(data.size(), 12);
    
    std::string str(data.begin(), data.end());
    EXPECT_EQ(str, "RFB 003.008\n");
}

TEST(ProtocolVersionTest, SerializationVersion3_3) {
    ProtocolVersion version;
    version.major = 3;
    version.minor = 3;
    
    std::vector<U8> data = serialize(version);
    
    EXPECT_EQ(data.size(), 12);
    
    std::string str(data.begin(), data.end());
    EXPECT_EQ(str, "RFB 003.003\n");
}

TEST(ProtocolVersionTest, ParseVersion3_8) {
    std::string str = "RFB 003.008\n";
    std::vector<U8> data(str.begin(), str.end());
    
    ProtocolVersion version = parse_protocol_version(data);
    
    EXPECT_EQ(version.major, 3);
    EXPECT_EQ(version.minor, 8);
}

TEST(ProtocolVersionTest, ParseVersion3_3) {
    std::string str = "RFB 003.003\n";
    std::vector<U8> data(str.begin(), str.end());
    
    ProtocolVersion version = parse_protocol_version(data);
    
    EXPECT_EQ(version.major, 3);
    EXPECT_EQ(version.minor, 3);
}

TEST(ProtocolVersionTest, ParseVersion3_7) {
    std::string str = "RFB 003.007\n";
    std::vector<U8> data(str.begin(), str.end());
    
    ProtocolVersion version = parse_protocol_version(data);
    
    EXPECT_EQ(version.major, 3);
    EXPECT_EQ(version.minor, 7);
}

TEST(ProtocolVersionTest, RoundTrip) {
    ProtocolVersion original;
    original.major = 3;
    original.minor = 8;
    
    std::vector<U8> data = serialize(original);
    ProtocolVersion parsed = parse_protocol_version(data);
    
    EXPECT_EQ(parsed.major, original.major);
    EXPECT_EQ(parsed.minor, original.minor);
}

// Test SecurityTypes structure
TEST(SecurityTypesTest, SerializationSingleType) {
    SecurityTypes types;
    types.types.push_back(SecurityType::None);
    
    std::vector<U8> data = serialize(types);
    
    // 1 byte count + 1 byte type = 2 bytes
    EXPECT_EQ(data.size(), 2);
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u8(), 1); // Count
    EXPECT_EQ(buf.read_u8(), static_cast<U8>(SecurityType::None));
}

TEST(SecurityTypesTest, SerializationMultipleTypes) {
    SecurityTypes types;
    types.types.push_back(SecurityType::None);
    types.types.push_back(SecurityType::VNCAuthentication);
    
    std::vector<U8> data = serialize(types);
    
    // 1 byte count + 2 bytes types = 3 bytes
    EXPECT_EQ(data.size(), 3);
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u8(), 2); // Count
    EXPECT_EQ(buf.read_u8(), static_cast<U8>(SecurityType::None));
    EXPECT_EQ(buf.read_u8(), static_cast<U8>(SecurityType::VNCAuthentication));
}

TEST(SecurityTypesTest, SerializationFailure) {
    SecurityTypes types;
    // Empty types list indicates connection failure
    types.failure_reason = "Connection refused";
    
    std::vector<U8> data = serialize(types);
    
    // 1 byte count (0) + 4 bytes length + reason text
    EXPECT_EQ(data.size(), 1 + 4 + types.failure_reason.length());
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u8(), 0); // Count = 0 indicates failure
    EXPECT_EQ(buf.read_u32(), types.failure_reason.length());
    
    std::vector<U8> reason_bytes = buf.read_bytes(types.failure_reason.length());
    std::string reason(reason_bytes.begin(), reason_bytes.end());
    EXPECT_EQ(reason, "Connection refused");
}

TEST(SecurityTypesTest, ParseSingleType) {
    Buffer buf;
    buf.write_u8(1); // Count
    buf.write_u8(static_cast<U8>(SecurityType::None));
    
    SecurityTypes types = parse_security_types(buf.data());
    
    EXPECT_EQ(types.types.size(), 1);
    EXPECT_EQ(types.types[0], SecurityType::None);
    EXPECT_TRUE(types.failure_reason.empty());
}

TEST(SecurityTypesTest, ParseMultipleTypes) {
    Buffer buf;
    buf.write_u8(2); // Count
    buf.write_u8(static_cast<U8>(SecurityType::None));
    buf.write_u8(static_cast<U8>(SecurityType::VNCAuthentication));
    
    SecurityTypes types = parse_security_types(buf.data());
    
    EXPECT_EQ(types.types.size(), 2);
    EXPECT_EQ(types.types[0], SecurityType::None);
    EXPECT_EQ(types.types[1], SecurityType::VNCAuthentication);
}

TEST(SecurityTypesTest, ParseFailure) {
    std::string reason = "Too many connections";
    
    Buffer buf;
    buf.write_u8(0); // Count = 0 (failure)
    buf.write_u32(reason.length());
    buf.write_bytes(reinterpret_cast<const U8*>(reason.data()), reason.length());
    
    SecurityTypes types = parse_security_types(buf.data());
    
    EXPECT_EQ(types.types.size(), 0);
    EXPECT_EQ(types.failure_reason, reason);
}

// Test SecurityTypeSelection
TEST(SecurityTypeSelectionTest, Serialization) {
    SecurityTypeSelection selection;
    selection.type = SecurityType::VNCAuthentication;
    
    std::vector<U8> data = serialize(selection);
    
    EXPECT_EQ(data.size(), 1);
    EXPECT_EQ(data[0], static_cast<U8>(SecurityType::VNCAuthentication));
}

TEST(SecurityTypeSelectionTest, Parse) {
    Buffer buf;
    buf.write_u8(static_cast<U8>(SecurityType::None));
    
    SecurityTypeSelection selection = parse_security_type_selection(buf.data());
    
    EXPECT_EQ(selection.type, SecurityType::None);
}

TEST(SecurityTypeSelectionTest, RoundTrip) {
    SecurityTypeSelection original;
    original.type = SecurityType::VNCAuthentication;
    
    std::vector<U8> data = serialize(original);
    SecurityTypeSelection parsed = parse_security_type_selection(data);
    
    EXPECT_EQ(parsed.type, original.type);
}

// Test SecurityResult
TEST(SecurityResultTest, SerializationSuccess) {
    SecurityResult result;
    result.status = 0; // Success
    
    std::vector<U8> data = serialize(result);
    
    // 4 bytes status only (no reason on success)
    EXPECT_EQ(data.size(), 4);
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u32(), 0);
}

TEST(SecurityResultTest, SerializationFailure) {
    SecurityResult result;
    result.status = 1; // Failure
    result.reason = "Authentication failed";
    
    std::vector<U8> data = serialize(result);
    
    // 4 bytes status + 4 bytes length + reason text
    EXPECT_EQ(data.size(), 4 + 4 + result.reason.length());
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u32(), 1);
    EXPECT_EQ(buf.read_u32(), result.reason.length());
    
    std::vector<U8> reason_bytes = buf.read_bytes(result.reason.length());
    std::string reason(reason_bytes.begin(), reason_bytes.end());
    EXPECT_EQ(reason, "Authentication failed");
}

TEST(SecurityResultTest, ParseSuccess) {
    Buffer buf;
    buf.write_u32(0); // Success
    
    SecurityResult result = parse_security_result(buf.data());
    
    EXPECT_EQ(result.status, 0);
    EXPECT_TRUE(result.reason.empty());
}

TEST(SecurityResultTest, ParseFailure) {
    std::string reason = "Invalid password";
    
    Buffer buf;
    buf.write_u32(1); // Failure
    buf.write_u32(reason.length());
    buf.write_bytes(reinterpret_cast<const U8*>(reason.data()), reason.length());
    
    SecurityResult result = parse_security_result(buf.data());
    
    EXPECT_EQ(result.status, 1);
    EXPECT_EQ(result.reason, reason);
}

// Test ClientInit
TEST(ClientInitTest, Constants) {
    EXPECT_EQ(ClientInit::SIZE, 1);
}

TEST(ClientInitTest, SerializationShared) {
    ClientInit init;
    init.shared_flag = 1;
    
    std::vector<U8> data = serialize(init);
    
    EXPECT_EQ(data.size(), 1);
    EXPECT_EQ(data[0], 1);
}

TEST(ClientInitTest, SerializationExclusive) {
    ClientInit init;
    init.shared_flag = 0;
    
    std::vector<U8> data = serialize(init);
    
    EXPECT_EQ(data.size(), 1);
    EXPECT_EQ(data[0], 0);
}

TEST(ClientInitTest, ParseShared) {
    Buffer buf;
    buf.write_u8(1);
    
    ClientInit init = parse_client_init(buf.data());
    
    EXPECT_EQ(init.shared_flag, 1);
}

TEST(ClientInitTest, ParseExclusive) {
    Buffer buf;
    buf.write_u8(0);
    
    ClientInit init = parse_client_init(buf.data());
    
    EXPECT_EQ(init.shared_flag, 0);
}

// Test ServerInit
TEST(ServerInitTest, SizeCalculation) {
    ServerInit init;
    init.framebuffer_width = 1024;
    init.framebuffer_height = 768;
    init.pixel_format = pixel_format_rgb888();
    init.name = "Test VNC Server";
    
    // 2 + 2 + 16 + 4 + name.length()
    size_t expected = 2 + 2 + 16 + 4 + init.name.length();
    EXPECT_EQ(init.size(), expected);
}

TEST(ServerInitTest, Serialization) {
    ServerInit init;
    init.framebuffer_width = 800;
    init.framebuffer_height = 600;
    init.pixel_format = pixel_format_rgb888();
    init.name = "My Server";
    
    std::vector<U8> data = serialize(init);
    
    EXPECT_EQ(data.size(), init.size());
    
    Buffer buf(data);
    EXPECT_EQ(buf.read_u16(), 800); // width
    EXPECT_EQ(buf.read_u16(), 600); // height
    
    // Pixel format
    EXPECT_EQ(buf.read_u8(), 32); // bits_per_pixel
    EXPECT_EQ(buf.read_u8(), 24); // depth
    buf.skip(14); // Skip rest of pixel format
    
    // Name
    EXPECT_EQ(buf.read_u32(), 9); // name length
    std::vector<U8> name_bytes = buf.read_bytes(9);
    std::string name(name_bytes.begin(), name_bytes.end());
    EXPECT_EQ(name, "My Server");
}

TEST(ServerInitTest, Parse) {
    Buffer buf;
    buf.write_u16(1920);
    buf.write_u16(1080);
    
    // Write pixel format
    PixelFormat format = pixel_format_rgb565();
    buf.write_u8(format.bits_per_pixel);
    buf.write_u8(format.depth);
    buf.write_u8(format.big_endian_flag);
    buf.write_u8(format.true_color_flag);
    buf.write_u16(format.red_max);
    buf.write_u16(format.green_max);
    buf.write_u16(format.blue_max);
    buf.write_u8(format.red_shift);
    buf.write_u8(format.green_shift);
    buf.write_u8(format.blue_shift);
    buf.write_bytes(format.padding, 3);
    
    // Write name
    std::string name = "Test Display";
    buf.write_u32(name.length());
    buf.write_bytes(reinterpret_cast<const U8*>(name.data()), name.length());
    
    ServerInit init = parse_server_init(buf.data());
    
    EXPECT_EQ(init.framebuffer_width, 1920);
    EXPECT_EQ(init.framebuffer_height, 1080);
    EXPECT_EQ(init.pixel_format.bits_per_pixel, 16);
    EXPECT_EQ(init.pixel_format.depth, 16);
    EXPECT_EQ(init.name, "Test Display");
}

TEST(ServerInitTest, RoundTrip) {
    ServerInit original;
    original.framebuffer_width = 1280;
    original.framebuffer_height = 720;
    original.pixel_format = pixel_format_rgb888();
    original.name = "Round Trip Test";
    
    std::vector<U8> data = serialize(original);
    ServerInit parsed = parse_server_init(data);
    
    EXPECT_EQ(parsed.framebuffer_width, original.framebuffer_width);
    EXPECT_EQ(parsed.framebuffer_height, original.framebuffer_height);
    EXPECT_EQ(parsed.pixel_format.bits_per_pixel, original.pixel_format.bits_per_pixel);
    EXPECT_EQ(parsed.pixel_format.depth, original.pixel_format.depth);
    EXPECT_EQ(parsed.name, original.name);
}

// Integration test: Full handshake sequence
TEST(HandshakeIntegrationTest, FullHandshakeSequence) {
    std::vector<U8> all_data;
    
    // 1. Server sends ProtocolVersion
    ProtocolVersion server_version;
    server_version.major = 3;
    server_version.minor = 8;
    std::vector<U8> data1 = serialize(server_version);
    all_data.insert(all_data.end(), data1.begin(), data1.end());
    
    // 2. Client sends ProtocolVersion
    ProtocolVersion client_version;
    client_version.major = 3;
    client_version.minor = 8;
    std::vector<U8> data2 = serialize(client_version);
    all_data.insert(all_data.end(), data2.begin(), data2.end());
    
    // 3. Server sends SecurityTypes
    SecurityTypes types;
    types.types.push_back(SecurityType::None);
    types.types.push_back(SecurityType::VNCAuthentication);
    std::vector<U8> data3 = serialize(types);
    all_data.insert(all_data.end(), data3.begin(), data3.end());
    
    // 4. Client sends SecurityTypeSelection
    SecurityTypeSelection selection;
    selection.type = SecurityType::None;
    std::vector<U8> data4 = serialize(selection);
    all_data.insert(all_data.end(), data4.begin(), data4.end());
    
    // 5. Server sends SecurityResult
    SecurityResult result;
    result.status = 0; // Success
    std::vector<U8> data5 = serialize(result);
    all_data.insert(all_data.end(), data5.begin(), data5.end());
    
    // 6. Client sends ClientInit
    ClientInit client_init;
    client_init.shared_flag = 1;
    std::vector<U8> data6 = serialize(client_init);
    all_data.insert(all_data.end(), data6.begin(), data6.end());
    
    // 7. Server sends ServerInit
    ServerInit server_init;
    server_init.framebuffer_width = 1024;
    server_init.framebuffer_height = 768;
    server_init.pixel_format = pixel_format_rgb888();
    server_init.name = "VNC Server";
    std::vector<U8> data7 = serialize(server_init);
    all_data.insert(all_data.end(), data7.begin(), data7.end());
    
    // Verify the complete handshake data
    EXPECT_GT(all_data.size(), 0);
    
    // Parse back and verify
    size_t pos = 0;
    
    // Parse server version
    std::vector<U8> sv_data(all_data.begin() + pos, all_data.begin() + pos + 12);
    ProtocolVersion sv = parse_protocol_version(sv_data);
    EXPECT_EQ(sv.major, 3);
    EXPECT_EQ(sv.minor, 8);
    pos += 12;
    
    // Parse client version
    std::vector<U8> cv_data(all_data.begin() + pos, all_data.begin() + pos + 12);
    ProtocolVersion cv = parse_protocol_version(cv_data);
    EXPECT_EQ(cv.major, 3);
    EXPECT_EQ(cv.minor, 8);
    pos += 12;
}

TEST(HandshakeIntegrationTest, FailedHandshake) {
    // Simulate a failed handshake due to connection rejection
    
    // 1. Server sends ProtocolVersion
    ProtocolVersion version;
    version.major = 3;
    version.minor = 8;
    std::vector<U8> data1 = serialize(version);
    
    // 2. Server immediately sends failure
    SecurityTypes types;
    types.failure_reason = "Server is full";
    std::vector<U8> data2 = serialize(types);
    
    // Parse the failure
    SecurityTypes parsed = parse_security_types(data2);
    EXPECT_EQ(parsed.types.size(), 0);
    EXPECT_EQ(parsed.failure_reason, "Server is full");
}

TEST(HandshakeIntegrationTest, AuthenticationFailed) {
    // Simulate failed authentication
    
    // Server sends SecurityResult with failure
    SecurityResult result;
    result.status = 1;
    result.reason = "Invalid credentials";
    
    std::vector<U8> data = serialize(result);
    SecurityResult parsed = parse_security_result(data);
    
    EXPECT_EQ(parsed.status, 1);
    EXPECT_EQ(parsed.reason, "Invalid credentials");
}
