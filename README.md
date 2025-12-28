# Cpp-VNC

A modern, RFC 6143 compliant C++ implementation of the Remote Framebuffer (RFB) Protocol for VNC (Virtual Network Computing) client and server applications.

## Overview

Cpp-VNC is a comprehensive C++ library that implements the RFB protocol as specified in RFC 6143. It provides both client and server functionality with support for multiple encoding types, security mechanisms, and efficient framebuffer operations. The library is designed to be modular, well-tested, and easy to integrate into existing applications.

## Features

### Core Functionality
- **Complete RFB Protocol Implementation**: Full support for RFB protocol version 3.3, 3.7, and 3.8
- **Client and Server Support**: Build both VNC clients and servers using the same library
- **Cross-Platform**: Works on Windows and Linux with platform-specific optimizations

### Encoding Support
The library supports multiple encoding types for efficient framebuffer transmission:
- **Raw**: Uncompressed pixel data (baseline encoding)
- **CopyRect**: Copy rectangle from one part of framebuffer to another
- **RRE (Rise-and-Run-length Encoding)**: Efficient for solid color regions
- **Hextile**: Tile-based encoding with multiple subencoding options
- **TRLE (Tiled Run-Length Encoding)**: Run-length encoding with tile subdivision
- **ZRLE (Zlib Run-Length Encoding)**: TRLE with zlib compression for maximum efficiency

### Pseudo-Encodings
- **Cursor**: Client-side cursor handling
- **DesktopSize**: Dynamic framebuffer resizing

### Security Types
- **None**: No authentication (for trusted networks)
- **VNC Authentication**: DES-encrypted password authentication

### Pixel Format Support
- **RGB888**: 32-bit true color (8 bits per channel)
- **RGB565**: 16-bit color (5-6-5 bit distribution)
- **RGB555**: 16-bit color (5-5-5 bit distribution)
- **RGB8**: 8-bit palette-based color
- **Custom Formats**: Flexible pixel format conversion system

### Additional Features
- **Framebuffer Management**: Efficient dirty region tracking and updates
- **Event Handling**: Keyboard, mouse/pointer, and clipboard events
- **Callback Architecture**: Event-driven design with customizable callbacks
- **Network Abstraction**: Clean separation of protocol logic and transport layer
- **Transport Layer Options**: 
  - TCP: Direct TCP socket connections
  - WebSocket: RFC 6455 WebSocket protocol with HTTP/1.1 upgrade
  - TLS/SSL: Secure connections for WebSocket transport (wss://)
- **Buffer Management**: Efficient buffer operations with automatic resizing
- **Thread Safety**: Server supports multiple concurrent client connections

## Project Structure

```
cpp-vnc/
├── rfb_types.hpp              # Core type definitions and enums
├── rfb_buffer.[hpp|cpp]       # Buffer operations for reading/writing protocol data
├── rfb_pixel_format.[hpp|cpp] # Pixel format definitions and conversions
├── rfb_transport.hpp          # Transport layer abstraction
├── rfb_connection.[hpp|cpp]   # TCP connection implementation
├── rfb_websocket.[hpp|cpp]    # WebSocket transport implementation
├── rfb_handshake.[hpp|cpp]    # Protocol handshake messages
├── rfb_security.[hpp|cpp]     # Security type implementations
├── rfb_messages.[hpp|cpp]     # Client-to-server messages
├── rfb_server_messages.[hpp|cpp] # Server-to-client messages
├── rfb_framebuffer.[hpp|cpp]  # Framebuffer management with dirty regions
├── rfb_encoding_*.hpp         # Encoding implementations (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE)
├── rfb_pseudo_encodings.[hpp|cpp] # Pseudo-encoding support
├── rfb_encoding_manager.[hpp|cpp] # Encoding selection and management
├── rfb_client.[hpp|cpp]       # VNC client implementation
├── rfb_server.[hpp|cpp]       # VNC server implementation
├── main.cpp                   # Client example application
├── server_example.cpp         # Server example application
├── *_test.cpp                 # Unit and integration tests
├── BUILD.bazel                # Build configuration
├── MODULE.bazel               # Bazel module dependencies
└── rfc6143.txt               # RFC 6143 specification reference
```

## Requirements

### Build Tools
- **Bazel**: Modern build system (tested with Bazel 7+)
- **C++17 Compiler**: 
  - GCC 7+ (Linux)
  - MSVC 2017+ (Windows)
  - Clang 5+ (macOS/Linux)

### Dependencies
All dependencies are managed automatically by Bazel:
- **OpenSSL 3.5.4**: For DES encryption in VNC authentication and TLS/SSL support for secure WebSocket connections
- **zlib 1.3.1**: For ZRLE compression
- **Google Test 1.17.0**: For unit and integration tests

### Platform-Specific
- **Windows**: Windows Sockets 2 (ws2_32.lib), Cryptography API (crypt32.lib)
- **Linux**: Standard POSIX sockets

## Building

### Clone the Repository
```bash
git clone https://gitlab.centlake.local/es/cpp-vnc.git
cd cpp-vnc
```

### Build All Targets
```bash
# Build everything
bazel build //...

# Build specific targets
bazel build //:cpp-vnc          # Client example
bazel build //:vnc-server       # Server example
```

### Platform-Specific Builds

#### Windows
```bash
bazel build --config windows_dbg //:cpp-vnc
```

#### Linux
```bash
bazel build //:cpp-vnc
```

### Build Outputs
- **Client**: `bazel-bin/cpp-vnc` (or `cpp-vnc.exe` on Windows)
- **Server**: `bazel-bin/vnc-server` (or `vnc-server.exe` on Windows)

## Usage

### Running the Client Example

The client example connects to a VNC server and processes framebuffer updates.

```bash
# Connect to localhost:5900 (display 0)
./bazel-bin/cpp-vnc

# Connect to specific host and display
./bazel-bin/cpp-vnc 192.168.1.100 1

# Connect with password
./bazel-bin/cpp-vnc 192.168.1.100 1 mypassword

# Show help
./bazel-bin/cpp-vnc --help
```

**Features demonstrated:**
- Protocol handshake and authentication
- Setting preferred encodings
- Requesting framebuffer updates
- Processing server messages
- Sending keyboard and pointer events
- Clipboard (cut text) operations

### Running the Server Example

The server example creates a VNC server with an animated test pattern.

```bash
# Start server on port 5900 (display 0)
./bazel-bin/vnc-server

# Start server on specific display
./bazel-bin/vnc-server 1

# Start server with password
./bazel-bin/vnc-server 1 mypassword

# Show help
./bazel-bin/vnc-server --help
```

**Features demonstrated:**
- Server initialization and configuration
- Accepting client connections
- Handling multiple concurrent clients
- Processing client messages (keyboard, pointer, clipboard)
- Sending framebuffer updates
- Interactive drawing (click to draw circles)
- Animated content

### Basic Client Integration

```cpp
#include "rfb_client.hpp"

int main() {
    rfb::Client client;
    
    // Setup callbacks
    rfb::ClientCallbacks callbacks;
    callbacks.on_connected = [](const rfb::ServerInit& info) {
        std::cout << "Connected to " << info.name << std::endl;
    };
    callbacks.on_framebuffer_update = [](const rfb::FramebufferUpdateMsg& update) {
        // Process framebuffer update
    };
    client.set_callbacks(callbacks);
    
    // Connect to server
    client.connect("localhost", 0, "password");
    
    // Set encodings
    std::vector<rfb::S32> encodings = {
        static_cast<rfb::S32>(rfb::EncodingType::ZRLE),
        static_cast<rfb::S32>(rfb::EncodingType::Raw)
    };
    client.set_encodings(encodings);
    
    // Request framebuffer update
    const auto& info = client.server_info();
    client.request_framebuffer_update(0, 0, info.framebuffer_width, 
                                     info.framebuffer_height, false);
    
    // Process messages
    while (client.is_connected()) {
        client.process_message();
    }
    
    return 0;
}
```

### Basic Server Integration

```cpp
#include "rfb_server.hpp"
#include "rfb_framebuffer.hpp"

int main() {
    rfb::Server server;
    rfb::Framebuffer framebuffer;
    
    // Configure server
    server.set_framebuffer_size(1024, 768);
    server.set_pixel_format(rfb::pixel_format_rgb888());
    server.set_name("My VNC Server");
    server.set_password("mypassword");
    
    // Initialize framebuffer
    framebuffer.initialize(1024, 768, rfb::pixel_format_rgb888());
    
    // Setup callbacks
    rfb::ServerCallbacks callbacks;
    callbacks.on_client_connected = [](rfb::ServerSession* session) {
        std::cout << "Client connected" << std::endl;
    };
    callbacks.on_framebuffer_update_request = [&](rfb::ServerSession* session,
                                                   rfb::U16 x, rfb::U16 y,
                                                   rfb::U16 w, rfb::U16 h,
                                                   bool incremental) {
        // Send framebuffer update to client
    };
    server.set_callbacks(callbacks);
    
    // Start server on display 0 (port 5900)
    server.start(0);
    
    // Main loop
    while (server.is_running()) {
        server.accept_client();
        server.process_messages();
    }
    
    return 0;
}
```

### Using WebSocket Transport

The library supports WebSocket connections in addition to direct TCP connections, enabling browser-based VNC clients and traversal through HTTP-aware firewalls.

#### WebSocket Client Example

```cpp
#include "rfb_transport.hpp"
#include "rfb_client.hpp"

int main() {
    // Create WebSocket transport
    auto ws_transport = rfb::create_transport(rfb::TransportType::WEBSOCKET);
    
    // Connect to WebSocket-enabled VNC server
    ws_transport->connect("vnc.example.com", 5900);
    
    // Use with RFB client (pass transport to client constructor if supported)
    // Or use transport directly for custom implementations
    
    return 0;
}
```

#### WebSocket Server Example

```cpp
#include "rfb_transport.hpp"

int main() {
    // Create WebSocket transport for server
    auto ws_transport = rfb::create_transport(rfb::TransportType::WEBSOCKET);
    
    // Listen on port 5900
    ws_transport->listen(5900);
    
    // Accept WebSocket connections
    while (true) {
        auto client = ws_transport->accept();
        // Handle client connection
        // Note: WebSocket handshake is automatically performed
    }
    
    return 0;
}
```

#### WebSocket Protocol Features

- **HTTP/1.1 Upgrade**: Automatic upgrade from HTTP to WebSocket
- **Binary Frames**: RFB data transmitted in WebSocket binary frames
- **Masking**: Client-to-server frames are properly masked per RFC 6455
- **Control Frames**: Automatic handling of Ping/Pong and Close frames
- **Compatible API**: Same interface as TCP transport for easy switching
- **TLS/SSL Support**: Secure WebSocket connections (wss://) with OpenSSL

#### WebSocket with TLS (wss://)

The WebSocket transport supports TLS encryption for secure connections:

**Client Example:**
```cpp
#include "rfb_websocket.hpp"

int main() {
    rfb::WebSocketTransport ws_transport;
    
    // Enable TLS
    ws_transport.enableTLS(true);
    
    // Optional: Disable certificate verification (not recommended for production)
    ws_transport.setTLSVerify(false);
    
    // Connect using wss:// URL (TLS enabled automatically)
    ws_transport.connect("wss://secure.vnc.example.com:5900/websockify");
    
    // Or explicitly enable TLS and connect
    ws_transport.enableTLS(true);
    ws_transport.connect("secure.vnc.example.com", 5900);
    
    return 0;
}
```

**Server Example:**
```cpp
#include "rfb_websocket.hpp"

int main() {
    rfb::WebSocketTransport ws_server;
    
    // Enable TLS for server
    ws_server.enableTLS(true);
    
    // Set certificate and private key
    ws_server.setTLSCertificate("/path/to/cert.pem", "/path/to/key.pem");
    
    // Listen on port 5900
    ws_server.listen(5900);
    
    // Accept secure WebSocket connections
    while (true) {
        auto client = ws_server.accept();
        // Handle secure client connection
    }
    
    return 0;
}
```

**TLS Configuration Options:**
- `enableTLS(bool)`: Enable or disable TLS
- `setTLSCertificate(cert_path, key_path)`: Set server certificate and private key (required for server mode)
- `setTLSVerify(bool)`: Enable or disable certificate verification (client mode)
- `isTLSEnabled()`: Check if TLS is enabled

**URL Protocol Detection:**
- `ws://`: Standard WebSocket (port 80 default)
- `wss://`: Secure WebSocket with TLS (port 443 default)



The project includes comprehensive test coverage with over 445 test cases covering all components.

### Run All Tests
```bash
bazel test //...
```

### Run Specific Test Suites
```bash
# Unit tests
bazel test //:rfb_buffer_test
bazel test //:rfb_pixel_format_test
bazel test //:rfb_messages_test
bazel test //:rfb_encoding_raw_test
bazel test //:rfb_encoding_zrle_test
bazel test //:rfb_websocket_test

# Integration tests
bazel test //:rfb_integration_test
```

### Test Categories

#### Unit Tests (~425 tests)
- **Buffer Operations**: Read/write operations, byte order conversion
- **Pixel Formats**: Format conversion, color extraction
- **Protocol Messages**: Message serialization/parsing
- **Handshake**: Protocol version negotiation, security handshake
- **Security**: VNC authentication, DES encryption
- **Encodings**: All encoding types (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE)
- **Framebuffer**: Pixel operations, dirty region tracking
- **Transport**: TCP and WebSocket transport implementations

#### Integration Tests (~20 tests)
- **Connection**: Handshake with/without authentication
- **Message Exchange**: Full client-server communication
- **Multiple Clients**: Concurrent client connections
- **Error Handling**: Connection failures, authentication errors
- **Session Management**: Client disconnection, server shutdown

See [TEST_SUMMARY.md](TEST_SUMMARY.md) for detailed test documentation.

## Architecture

### Protocol Flow

#### Client Connection
1. **TCP Connection**: Client connects to server on port 5900 + display number
2. **Protocol Version**: Exchange RFB protocol version (3.3, 3.7, or 3.8)
3. **Security**: Negotiate and perform authentication
4. **Initialization**: Exchange client init and server init messages
5. **Operation**: Message exchange (framebuffer updates, events, etc.)

#### Server Operation
1. **Listen**: Server listens on specified port
2. **Accept**: Accept incoming client connections
3. **Handshake**: Perform protocol handshake with each client
4. **Session Management**: Track multiple client sessions
5. **Message Processing**: Handle client messages and send updates

### Key Design Patterns

- **Callback Architecture**: Event-driven design allows flexible integration
- **RAII**: Automatic resource management (connections, buffers)
- **Strategy Pattern**: Encoding and security type selection
- **Factory Pattern**: Security handler creation
- **Observer Pattern**: Server session callbacks

### Thread Safety

- **Server**: Designed for single-threaded operation per server instance
- **Multiple Clients**: Server manages multiple sessions in single thread
- **Thread-Safe Components**: Buffer and pixel format operations are thread-safe

## API Reference

### Core Classes

#### `rfb::Client`
VNC client implementation.

**Methods:**
- `connect(host, display, password)`: Connect to VNC server
- `disconnect()`: Close connection
- `set_callbacks(callbacks)`: Set event callbacks
- `set_pixel_format(format)`: Request pixel format change
- `set_encodings(encodings)`: Set supported encodings
- `request_framebuffer_update(x, y, w, h, incremental)`: Request update
- `send_key_event(key, down)`: Send keyboard event
- `send_pointer_event(button_mask, x, y)`: Send mouse event
- `send_cut_text(text)`: Send clipboard text
- `process_message()`: Process one message (non-blocking)
- `run_event_loop()`: Run message loop (blocking)

#### `rfb::Server`
VNC server implementation.

**Methods:**
- `set_framebuffer_size(width, height)`: Configure framebuffer dimensions
- `set_pixel_format(format)`: Set server pixel format
- `set_name(name)`: Set server name
- `set_password(password)`: Enable VNC authentication
- `start(display)`: Start listening on display port
- `stop()`: Stop server
- `set_callbacks(callbacks)`: Set event callbacks
- `accept_client()`: Accept pending client (non-blocking)
- `process_messages()`: Process messages from all clients
- `run_event_loop()`: Run accept/process loop (blocking)
- `broadcast_framebuffer_update(msg)`: Send update to all clients

#### `rfb::ServerSession`
Represents a single client session on the server.

**Methods:**
- `is_connected()`: Check if session is active
- `disconnect()`: Close session
- `send_framebuffer_update(msg)`: Send update to this client
- `send_bell()`: Send bell notification
- `send_cut_text(text)`: Send clipboard text
- `process_message()`: Process one message from this client

#### `rfb::Framebuffer`
Framebuffer with dirty region tracking.

**Methods:**
- `initialize(width, height, format)`: Initialize framebuffer
- `set_pixel(x, y, color)`: Set single pixel
- `get_pixel(x, y)`: Get single pixel
- `fill_rectangle(x, y, w, h, color)`: Fill region with color
- `get_rectangle(x, y, w, h)`: Get pixel data from region
- `mark_dirty(x, y, w, h)`: Mark region as dirty
- `get_dirty_regions()`: Get all dirty regions
- `clear_dirty_regions()`: Clear dirty tracking

### Callback Structures

#### `ClientCallbacks`
```cpp
struct ClientCallbacks {
    std::function<void(const ServerInit&)> on_connected;
    std::function<void(const FramebufferUpdateMsg&)> on_framebuffer_update;
    std::function<void(const SetColorMapEntriesMsg&)> on_color_map_entries;
    std::function<void()> on_bell;
    std::function<void(const std::string&)> on_server_cut_text;
    std::function<void()> on_disconnected;
    std::function<void(const std::string&)> on_error;
};
```

#### `ServerCallbacks`
```cpp
struct ServerCallbacks {
    std::function<void(ServerSession*)> on_client_connected;
    std::function<void(ServerSession*)> on_client_disconnected;
    std::function<void(ServerSession*, const PixelFormat&)> on_set_pixel_format;
    std::function<void(ServerSession*, const std::vector<S32>&)> on_set_encodings;
    std::function<void(ServerSession*, U16, U16, U16, U16, bool)> on_framebuffer_update_request;
    std::function<void(ServerSession*, U32, bool)> on_key_event;
    std::function<void(ServerSession*, U8, U16, U16)> on_pointer_event;
    std::function<void(ServerSession*, const std::string&)> on_client_cut_text;
    std::function<void(const std::string&)> on_error;
};
```

## Performance Considerations

### Encoding Selection
Choose encodings based on your use case:
- **ZRLE**: Best compression, highest CPU usage (recommended for slow networks)
- **TRLE**: Good compression, moderate CPU usage
- **Hextile**: Balanced compression and speed
- **RRE**: Fast encoding, good for simple graphics
- **CopyRect**: Extremely efficient for scrolling/moving windows
- **Raw**: Fastest encoding, no compression (use on fast networks)

### Network Optimization
- Use incremental updates when possible
- Request only visible regions
- Enable multiple encodings (client selects best for each rectangle)
- Consider client-side cursor rendering (cursor pseudo-encoding)

### Memory Usage
- Framebuffer memory: width × height × bytes_per_pixel
- Buffer sizes are dynamically managed
- Dirty region tracking minimizes data transfer

## Limitations and Known Issues

- **Tight Encoding**: Not yet implemented (planned for future release)
- **JPEG Encoding**: Not yet implemented
- **Extended Security Types**: Only None and VNC Auth currently supported
- **Clipboard Extended Formats**: Only text/plain supported
- **IPv6**: Not yet supported

## Contributing

This is an internal project. For bug reports or feature requests, please create an issue in GitLab.

### Development Guidelines
- Follow the coding standards in [cpp-coding-standard-prompt.md](cpp-coding-standard-prompt.md)
- Write tests for all new features
- Maintain RFC 6143 compliance
- Document public APIs
- Run all tests before submitting merge requests

## References

- **RFC 6143**: The Remote Framebuffer Protocol (included as `rfc6143.txt`)
- **VNC Protocol**: https://github.com/rfbproto/rfbproto
- **RealVNC**: https://www.realvnc.com/
- **TigerVNC**: https://tigervnc.org/

## License

Internal project - License TBD

## Version

Current Version: 0.1.0

## Authors

- Development Team at Centlake

## Project Status

Active development. Core functionality complete. See [CHANGELOG](CHANGELOG.md) for version history.

## Support

For support, please contact the development team through GitLab issues.
