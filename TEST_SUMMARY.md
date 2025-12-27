# RFB Protocol Library - Unit Test Suite

## Overview
Comprehensive unit test suite for the RFB (Remote Framebuffer) Protocol library implementation. The tests cover all core components including message handling, encoding/decoding, security, and framebuffer operations.

## Test Coverage

### 1. Buffer Operations (`rfb_buffer_test.cpp`)
- Constructor tests (default, with capacity, with data)
- Write operations (U8, U16, U32, S32, bytes)
- Read operations (U8, U16, U32, S32, bytes)
- Peek operations (non-advancing reads)
- Position management (set, skip, reset)
- Buffer state queries (size, remaining, empty)
- Buffer manipulation (clear, reserve, resize)
- Error handling (out of bounds access)
- Byte order conversion utilities
- Data access methods

**Total Tests: ~50 test cases**

### 2. Pixel Format Operations (`rfb_pixel_format_test.cpp`)
- Pixel format presets (RGB888, RGB565, RGB555, RGB8)
- Color extraction (red, green, blue components)
- Pixel creation from components
- Pixel conversion between formats
- Byte swapping for different pixel sizes
- Edge cases (max/min color values)
- Color scaling (upward/downward)
- Round-trip conversion tests

**Total Tests: ~30 test cases**

### 3. Client-to-Server Messages (`rfb_messages_test.cpp`)
- SetPixelFormat message serialization
- SetEncodings message (empty and with encodings)
- FramebufferUpdateRequest message
- KeyEvent message (key down/up)
- PointerEvent message (buttons and coordinates)
- ClientCutText message (empty, with text, UTF-8)
- Integration tests (message sequences)

**Total Tests: ~25 test cases**

### 4. Server-to-Client Messages (`rfb_server_messages_test.cpp`)
- Rectangle structure
- FramebufferUpdate message (empty, single, multiple rectangles)
- SetColorMapEntries message
- Bell message
- ServerCutText message
- Integration tests (different encodings, sequences)
- Pseudo-encoding support

**Total Tests: ~30 test cases**

### 5. Handshake Protocol (`rfb_handshake_test.cpp`)
- ProtocolVersion serialization/parsing (3.3, 3.7, 3.8)
- SecurityTypes serialization/parsing
- SecurityTypeSelection
- SecurityResult (success and failure)
- ClientInit message
- ServerInit message
- Full handshake sequence integration test
- Failed handshake scenarios

**Total Tests: ~35 test cases**

### 6. Security Types (`rfb_security_test.cpp`)
- SecurityNone handler (challenge, verify, process)
- SecurityVNCAuth handler
  - Challenge generation
  - Response verification (correct/incorrect password)
  - DES encryption
  - Edge cases (empty password, long password, special characters)
- Security handler factory
- Complete authentication flows
- Multiple authentication attempts

**Total Tests: ~30 test cases**

### 7. Framebuffer Operations (`rfb_framebuffer_test.cpp`)
- Rectangle structure (intersection, contains, equality)
- Framebuffer initialization and construction
- Pixel get/set operations
- Rectangle operations (get, set, copy, fill)
- Dirty region tracking
- Clear and resize operations
- Direct pixel buffer access
- Boundary checking and error handling
- Large framebuffer support
- Integration tests (complex patterns, overlapping rectangles)

**Total Tests: ~50 test cases**

### 8. Raw Encoding (`rfb_encoding_raw_test.cpp`)
- Encoding various sizes and pixel formats
- Decoding
- Round-trip tests (RGB888, RGB565, RGB8)
- Large framebuffers
- Edge cases (single pixel, row, column)
- Black/white pixels
- Encoding consistency
- Row-major order verification

**Total Tests: ~25 test cases**

### 9. CopyRect Encoding (`rfb_encoding_copyrect_test.cpp`)
- Basic encoding/decoding
- Various coordinate combinations
- Round-trip tests
- Network byte order verification
- Edge cases
- Buffer integration
- Comparison with raw encoding size

**Total Tests: ~20 test cases**

### 10. RRE Encoding (`rfb_encoding_rre_test.cpp`)
- Solid color encoding
- Multiple subrectangles
- Encoding/decoding
- Round-trip tests (various formats)
- Compression efficiency tests
- Edge cases (single pixel, row, column)
- Large rectangles
- Integration tests (patterns, gradients)

**Total Tests: ~30 test cases**

### 11. Hextile Encoding (`rfb_encoding_hextile_test.cpp`)
- Subencoding mask constants
- Solid color tiles
- Multiple tiles
- Non-tile-aligned rectangles
- Raw tile encoding
- Round-trip tests (various sizes and formats)
- Compression efficiency
- Tile boundary handling
- Integration tests (gradients, multiple encodings)

**Total Tests: ~35 test cases**

### 12. TRLE Encoding (`rfb_encoding_trle_test.cpp`)
- Solid color tiles (16x16)
- Multiple tiles
- Two-color patterns (palette encoding)
- Run-length encoding
- Round-trip tests (various formats)
- Compression efficiency
- Edge cases
- Large rectangles
- Complex patterns
- Encoding consistency

**Total Tests: ~30 test cases**

### 13. ZRLE Encoding (`rfb_encoding_zrle_test.cpp`)
- Solid color tiles (64x64)
- Length prefix verification
- Checkerboard patterns
- Round-trip tests (various formats)
- Compression with zlib
- Edge cases
- Large rectangles
- Comparison with raw encoding
- Zlib compression effectiveness
- Integration tests (complex scenes)

**Total Tests: ~35 test cases**

## Test Execution

To run all tests:
```bash
bazel test //...
```

To run a specific test suite:
```bash
bazel test //:rfb_buffer_test
bazel test //:rfb_pixel_format_test
bazel test //:rfb_messages_test
# ... etc
```

## Test Framework

All tests use Google Test (gtest) framework with the following structure:
- Test fixtures for setup/teardown when needed
- Clear test naming (Component_Operation_Scenario)
- Comprehensive assertions
- Edge case coverage
- Integration tests for complex scenarios

## Coverage Summary

**Total Test Files: 13**
**Total Test Cases: ~425+**

### Component Coverage:
✅ Buffer Operations - Complete
✅ Pixel Formats - Complete  
✅ All Message Types - Complete
✅ All Encodings (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE) - Complete
✅ Handshake Protocol - Complete
✅ Security Types (None, VNC Authentication) - Complete
✅ Framebuffer Operations - Complete

### Test Categories:
- Unit tests: Basic functionality
- Integration tests: Component interactions
- Edge case tests: Boundary conditions
- Error handling tests: Invalid inputs
- Round-trip tests: Encode/decode consistency
- Compression tests: Encoding efficiency

## Notes

- All tests use the Google Test framework with gtest_main
- Tests are designed to be independent and can run in any order
- Each test file focuses on a single component
- Network byte order (big-endian) is verified in applicable tests
- RFC 6143 compliance is validated where applicable
