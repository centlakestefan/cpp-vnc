#include "rfb_buffer.hpp"

namespace rfb {

// Byte order conversion utilities
namespace byte_order {
    U16 to_network_u16(U16 value) {
        return ((value & 0xFF00) >> 8) | ((value & 0x00FF) << 8);
    }
    
    U32 to_network_u32(U32 value) {
        return ((value & 0xFF000000) >> 24) |
               ((value & 0x00FF0000) >> 8)  |
               ((value & 0x0000FF00) << 8)  |
               ((value & 0x000000FF) << 24);
    }
    
    S32 to_network_s32(S32 value) {
        U32 uval = static_cast<U32>(value);
        return static_cast<S32>(to_network_u32(uval));
    }
    
    U16 from_network_u16(U16 value) {
        return to_network_u16(value); // Same operation for conversion both ways
    }
    
    U32 from_network_u32(U32 value) {
        return to_network_u32(value); // Same operation for conversion both ways
    }
    
    S32 from_network_s32(S32 value) {
        return to_network_s32(value); // Same operation for conversion both ways
    }
}

// Buffer implementation
Buffer::Buffer() : m_readPos(0) {
}

Buffer::Buffer(size_t capacity) : m_data(), m_readPos(0) {
    m_data.reserve(capacity);
}

Buffer::Buffer(const std::vector<U8>& data) : m_data(data), m_readPos(0) {
}

Buffer::Buffer(const U8* data, size_t size) : m_data(data, data + size), m_readPos(0) {
}

void Buffer::write_u8(U8 value) {
    m_data.push_back(value);
}

void Buffer::write_u16(U16 value) {
    U16 network_value = byte_order::to_network_u16(value);
    const U8* bytes = reinterpret_cast<const U8*>(&network_value);
    m_data.insert(m_data.end(), bytes, bytes + sizeof(U16));
}

void Buffer::write_u32(U32 value) {
    U32 network_value = byte_order::to_network_u32(value);
    const U8* bytes = reinterpret_cast<const U8*>(&network_value);
    m_data.insert(m_data.end(), bytes, bytes + sizeof(U32));
}

void Buffer::write_s32(S32 value) {
    S32 network_value = byte_order::to_network_s32(value);
    const U8* bytes = reinterpret_cast<const U8*>(&network_value);
    m_data.insert(m_data.end(), bytes, bytes + sizeof(S32));
}

void Buffer::write_bytes(const U8* data, size_t size) {
    m_data.insert(m_data.end(), data, data + size);
}

void Buffer::write_bytes(const std::vector<U8>& data) {
    m_data.insert(m_data.end(), data.begin(), data.end());
}

void Buffer::check_read_bounds(size_t bytes) const {
    if (!has_remaining(bytes)) {
        throw std::out_of_range("Buffer read out of bounds");
    }
}

U8 Buffer::read_u8() {
    check_read_bounds(sizeof(U8));
    return m_data[m_readPos++];
}

U16 Buffer::read_u16() {
    check_read_bounds(sizeof(U16));
    U16 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(U16));
    m_readPos += sizeof(U16);
    return byte_order::from_network_u16(network_value);
}

U32 Buffer::read_u32() {
    check_read_bounds(sizeof(U32));
    U32 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(U32));
    m_readPos += sizeof(U32);
    return byte_order::from_network_u32(network_value);
}

S32 Buffer::read_s32() {
    check_read_bounds(sizeof(S32));
    S32 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(S32));
    m_readPos += sizeof(S32);
    return byte_order::from_network_s32(network_value);
}

void Buffer::read_bytes(U8* dest, size_t size) {
    check_read_bounds(size);
    std::memcpy(dest, &m_data[m_readPos], size);
    m_readPos += size;
}

std::vector<U8> Buffer::read_bytes(size_t size) {
    check_read_bounds(size);
    std::vector<U8> result(m_data.begin() + m_readPos, m_data.begin() + m_readPos + size);
    m_readPos += size;
    return result;
}

U8 Buffer::peek_u8() const {
    check_read_bounds(sizeof(U8));
    return m_data[m_readPos];
}

U16 Buffer::peek_u16() const {
    check_read_bounds(sizeof(U16));
    U16 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(U16));
    return byte_order::from_network_u16(network_value);
}

U32 Buffer::peek_u32() const {
    check_read_bounds(sizeof(U32));
    U32 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(U32));
    return byte_order::from_network_u32(network_value);
}

S32 Buffer::peek_s32() const {
    check_read_bounds(sizeof(S32));
    S32 network_value;
    std::memcpy(&network_value, &m_data[m_readPos], sizeof(S32));
    return byte_order::from_network_s32(network_value);
}

void Buffer::set_position(size_t pos) {
    if (pos > m_data.size()) {
        throw std::out_of_range("Buffer position out of bounds");
    }
    m_readPos = pos;
}

void Buffer::skip(size_t bytes) {
    check_read_bounds(bytes);
    m_readPos += bytes;
}

void Buffer::reset() {
    m_readPos = 0;
}

void Buffer::clear() {
    m_data.clear();
    m_readPos = 0;
}

void Buffer::reserve(size_t capacity) {
    m_data.reserve(capacity);
}

void Buffer::resize(size_t size) {
    m_data.resize(size);
    if (m_readPos > size) {
        m_readPos = size;
    }
}

}
