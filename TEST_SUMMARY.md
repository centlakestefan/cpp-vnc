# RFB Protocol Library - Test Suite

## Overview
Comprehensive test suite for the RFB (Remote Framebuffer) Protocol library implementation. The tests cover all core components including message handling, encoding/decoding, security, framebuffer operations, and full client-server integration scenarios.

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

### 14. Client Tests (`rfb_client_test.cpp`)
An in-process fake RFB 3.8 server (raw sockets, so it can misbehave) drives `rfb::Client`:
- Handshake initialises `framebuffer()` to the advertised size
- Raw rectangles, CopyRect and DesktopSize are composited into the framebuffer
- Out-of-bounds rectangles are clipped, not fatal
- `setPixelFormat()` switches the decoder and converts existing pixels
- Disconnect detection: clean FIN, abortive RST (fails without the `POLLHUP` fix), and a silent-but-alive peer that must *not* be declared dead

**Total Tests: 10 test cases**

### 15. WebSocket Transport (`rfb_websocket_test.cpp`)
- Construction, state, move semantics, factory
- URL parsing, including rejection of whitespace/control characters and verify-by-default for `wss://`
- HTTP upgrade against a loopback fake server: `Sec-WebSocket-Protocol: binary` is offered, `Sec-Websocket-Accept` matches case-insensitively, a wrong accept value and a zero-byte close are both reported

**Total Tests: 16 test cases**

### 16. Integration Tests (`rfb_integration_test.cpp`)
Comprehensive integration tests for client-server communication:

#### Connection and Handshake Tests:
- Basic connection without authentication
- Connection with VNC authentication
- Failed authentication with wrong password
- Different framebuffer sizes
- Rapid connect/disconnect cycles
- Session management and cleanup

#### Message Communication Tests:
- SetPixelFormat message exchange
- SetEncodings message exchange
- FramebufferUpdateRequest and response (incremental and non-incremental)
- KeyEvent handling
- PointerEvent handling
- ClientCutText handling
- ServerCutText to client
- Bell message

#### Multi-Client Tests:
- Multiple clients connecting simultaneously
- Server broadcast to multiple clients
- Client disconnection handling
- Session cleanup after disconnection

#### Error Handling Tests:
- Invalid connection attempts
- Server shutdown while clients connected
- Connection error detection

**Total Tests: 20 integration test cases**

## Integration Test Details

The integration test suite provides end-to-end testing of the RFB protocol implementation:

1. **BasicConnectionNoAuth**: Tests basic TCP connection and handshake without authentication, verifies server info exchange.

2. **ConnectionWithVNCAuth**: Tests complete handshake with VNC password authentication.

3. **FailedAuthentication**: Verifies proper handling of incorrect password during authentication.

4. **SetPixelFormat**: Tests client changing pixel format and server receiving the change.

5. **SetEncodings**: Tests client setting supported encodings and server receiving the list.

6. **FramebufferUpdateRequest**: Tests client requesting framebuffer updates and receiving raw encoded data.

7. **KeyEvent**: Tests client sending keyboard events to server.

8. **PointerEvent**: Tests client sending mouse/pointer events to server.

9. **ClientCutText**: Tests clipboard text from client to server.

10. **ServerCutText**: Tests clipboard text from server to client.

11. **BellMessage**: Tests bell/beep notification from server to client.

12. **MultipleClients**: Tests multiple clients connecting to the same server simultaneously.

13. **ClientDisconnection**: Tests proper handling of client disconnection and callback notification.

14. **ServerBroadcast**: Tests server broadcasting messages to all connected clients.

15. **ErrorHandlingInvalidConnection**: Tests error handling for connection to non-existent server.

16. **IncrementalVsNonIncrementalUpdates**: Tests distinction between incremental and full framebuffer update requests.

17. **DifferentFramebufferSizes**: Tests server with non-standard framebuffer dimensions.

18. **RapidConnectDisconnect**: Tests server stability under rapid connect/disconnect cycles.

19. **ServerShutdownWithClients**: Tests proper cleanup when server shuts down with active clients.

20. **SessionManagement**: Tests server's ability to track and manage multiple client sessions.

Each integration test uses real network connections (localhost) and spawns server threads to simulate realistic usage scenarios.

## Test Execution

```bash
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build --output-on-failure      # everything (397 cases)
ctest --test-dir build -R ClientTest            # one suite by gtest name
ctest --test-dir build -E Integration           # exclude the integration suite
./build/rfb_websocket_test --gtest_filter='*Handshake*'
```

## Test Framework

All tests use Google Test (gtest) framework with the following structure:
- Test fixtures for setup/teardown when needed
- Clear test naming (Component_Operation_Scenario)
- Comprehensive assertions
- Edge case coverage
- Unit tests for individual components
- Integration tests for end-to-end scenarios
- Multi-threaded testing for concurrent client connections

## Coverage Summary

**Total Test Files: 14**
**Total Test Cases: ~445+**

### Component Coverage:
✅ Buffer Operations - Complete
✅ Pixel Formats - Complete  
✅ All Message Types - Complete
✅ All Encodings (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE) - Complete
✅ Handshake Protocol - Complete
✅ Security Types (None, VNC Authentication) - Complete
✅ Framebuffer Operations - Complete
✅ Client-Server Integration - Complete

### Test Categories:
- Unit tests: Basic functionality testing of individual components
- Integration tests: Full client-server communication scenarios
- Edge case tests: Boundary conditions and unusual inputs
- Error handling tests: Invalid inputs and error scenarios
- Round-trip tests: Encode/decode consistency verification
- Compression tests: Encoding efficiency validation
- Multi-client tests: Concurrent connection handling
- Authentication tests: Security handshake verification

## Notes

- All tests use the Google Test framework with gtest_main
- Tests are designed to be independent and can run in any order
- Each test file focuses on a single component or integration scenario
- Network byte order (big-endian) is verified in applicable tests
- RFC 6143 compliance is validated where applicable
- Integration tests use real TCP connections on localhost with unique ports per test
- Multi-threaded testing ensures thread safety of server implementation
- Tests clean up resources properly to avoid port conflicts
