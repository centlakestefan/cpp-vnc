#ifndef RFB_BUFFER_HPP
#define RFB_BUFFER_HPP

#include "rfb_types.hpp"
#include <vector>
#include <stdexcept>
#include <cstring>

namespace rfb {

class Buffer {
public:
    Buffer();
    explicit Buffer(size_t capacity);
    explicit Buffer(const std::vector<U8>& data);
    explicit Buffer(const U8* data, size_t size);
    
    // Write operations (automatically converts to network byte order)
    void write_u8(U8 value);
    void write_u16(U16 value);
    void write_u32(U32 value);
    void write_s32(S32 value);
    void write_bytes(const U8* data, size_t size);
    void write_bytes(const std::vector<U8>& data);
    
    // Read operations (automatically converts from network byte order)
    U8 read_u8();
    U16 read_u16();
    U32 read_u32();
    S32 read_s32();
    void read_bytes(U8* dest, size_t size);
    std::vector<U8> read_bytes(size_t size);
    
    // Peek operations (read without advancing position)
    U8 peek_u8() const;
    U16 peek_u16() const;
    U32 peek_u32() const;
    S32 peek_s32() const;
    
    // Position management
    size_t position() const { return read_pos_; }
    void set_position(size_t pos);
    void skip(size_t bytes);
    void reset();
    
    // Buffer state
    size_t size() const { return data_.size(); }
    size_t remaining() const { return data_.size() - read_pos_; }
    bool has_remaining(size_t bytes) const { return remaining() >= bytes; }
    bool empty() const { return data_.empty(); }
    
    // Data access
    const std::vector<U8>& data() const { return data_; }
    const U8* raw_data() const { return data_.data(); }
    U8* raw_data() { return data_.data(); }
    
    // Buffer manipulation
    void clear();
    void reserve(size_t capacity);
    void resize(size_t size);
    
private:
    std::vector<U8> data_;
    size_t read_pos_;
    
    void check_read_bounds(size_t bytes) const;
};

// Utility functions for byte order conversion
namespace byte_order {
    U16 to_network_u16(U16 value);
    U32 to_network_u32(U32 value);
    S32 to_network_s32(S32 value);
    
    U16 from_network_u16(U16 value);
    U32 from_network_u32(U32 value);
    S32 from_network_s32(S32 value);
}

}

#endif
