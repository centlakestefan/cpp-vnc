# cpp-vnc

[![CI](https://github.com/centlakestefan/cpp-vnc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/centlakestefan/cpp-vnc/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![RFC 6143](https://img.shields.io/badge/RFC-6143-lightgrey.svg)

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
 - WebSocket: RFC 6455 WebSocket protocol with HTTP/1.1 upgrade (`Sec-WebSocket-Protocol: binary`)
 - TLS/SSL: Secure connections for WebSocket transport (wss://), certificates verified by default
- **Composite Framebuffer**: the client applies every rectangle (incl. CopyRect, DesktopSize) so the whole screen is always available
- **Hypervisor Consoles**: acquire a console ticket from vCenter/ESXi (WebMKS) or Proxmox VE and open the VM console as RFB over wss://
- **Buffer Management**: Efficient buffer operations with automatic resizing
- **Thread Safety**: Server supports multiple concurrent client connections

## Project Structure

```
cpp-vnc/
├── src/                       # the library (one include directory)
│   ├── rfb_types.hpp              # Core type definitions and enums
│   ├── rfb_buffer.[hpp|cpp]       # Buffer operations for reading/writing protocol data
│   ├── rfb_pixel_format.[hpp|cpp] # Pixel format definitions and conversions
│   ├── rfb_transport.hpp          # Transport layer abstraction
│   ├── rfb_connection.[hpp|cpp]   # TCP connection implementation
│   ├── rfb_websocket.[hpp|cpp]    # WebSocket transport implementation
│   ├── rfb_handshake.[hpp|cpp]    # Protocol handshake messages
│   ├── rfb_security.[hpp|cpp]     # Security type implementations
│   ├── rfb_messages.[hpp|cpp]     # Client-to-server messages
│   ├── rfb_server_messages.[hpp|cpp] # Server-to-client messages
│   ├── rfb_framebuffer.[hpp|cpp]  # Framebuffer management with dirty regions
│   ├── rfb_encoding_*.hpp         # Encoding implementations (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE)
│   ├── rfb_pseudo_encodings.[hpp|cpp] # Pseudo-encoding support
│   ├── rfb_encoding_manager.[hpp|cpp] # Encoding selection and management
│   ├── rfb_client.[hpp|cpp]       # VNC client implementation (keeps a composite Framebuffer)
│   ├── rfb_server.[hpp|cpp]       # VNC server implementation
│   ├── rfb_vmware_console.[hpp|cpp] # VMware WebMKS console ticket acquisition (optional)
│   └── rfb_proxmox_console.[hpp|cpp] # Proxmox VE console ticket acquisition (optional)
├── tests/*_test.cpp           # Unit and integration tests (gtest)
├── examples/
│   ├── vnc_client.cpp         # Client example application
│   ├── vnc_server.cpp         # Server example application
│   └── vnc_smoketest.cpp      # Connect (TCP/WebSocket/VMware), capture, write PNG
├── tools/fake-rfb.ps1         # Stub RFB server that drops connections on purpose
├── third_party/stb_image_write.h
├── CMakeLists.txt             # Build configuration
└── rfc6143.txt                # RFC 6143 specification reference
```

## Requirements

### Build Tools
- **CMake 3.16+** and a generator (Ninja recommended)
- **C++17 compiler**: GCC 7+ / MinGW-w64, Clang 5+, MSVC 2017+

### Dependencies
- **OpenSSL 3.x** (`find_package(OpenSSL)`): DES for VNC authentication, SHA-1 for the WebSocket handshake, TLS for `wss://`
- **zlib** (`find_package(ZLIB)`): ZRLE
- Fetched automatically at configure time (FetchContent):
 - **GoogleTest 1.17.0** - tests (`CPP_VNC_BUILD_TESTS`, default ON)
 - **cpp-httplib 0.15.3** and **nlohmann/json 3.11.3** - the console helpers only (`CPP_VNC_BUILD_CONSOLE`, default ON)

On Windows with Strawberry Perl's MinGW toolchain both OpenSSL and zlib are already on the path; with MSVC use vcpkg or point `OPENSSL_ROOT_DIR` / `ZLIB_ROOT` at an install.

## Building

```bash
git clone https://github.com/centlakestefan/cpp-vnc.git
cd cpp-vnc
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Options:

| Option | Default | Effect |
| --- | --- | --- |
| `CPP_VNC_BUILD_TESTS` | ON | Build the gtest suite and register it with CTest |
| `CPP_VNC_BUILD_EXAMPLES` | ON | Build `vnc-client`, `vnc-server`, `vnc-smoketest` |
| `CPP_VNC_BUILD_CONSOLE` | ON | Build `rfb_console` (VMware WebMKS and Proxmox ticket acquisition) |

Targets:

| Target | What it is |
| --- | --- |
| `rfb` (`cpp-vnc::rfb`) | The library: client, server, transports, encodings |
| `rfb_console` (`cpp-vnc::rfb_console`) | Hypervisor console access: `rfb_vmware_console.hpp`, `rfb_proxmox_console.hpp` |
| `vnc-client` | Example client: connects, dumps updates, saves screenshots |
| `vnc-server` | Example server with an animated test pattern |
| `vnc-smoketest` | Connect (TCP, WebSocket or VMware VM console), capture, write a PNG |

To use the library from another CMake project, `add_subdirectory(cpp-vnc)` (or FetchContent it) and link `cpp-vnc::rfb`. Headers live in `src/` and are included by bare name (`#include "rfb_client.hpp"`).

## Usage

### vnc-smoketest

The quickest way to prove the whole stack against a real server - transport, TLS, handshake, decoders, framebuffer compositing - from the command line:

```bash
# Plain VNC
./build/vnc-smoketest --host 192.168.1.100 --display 1 --password secret --out screen.png

# RFB over WebSocket (wss:// verifies the certificate by default)
./build/vnc-smoketest --url wss://host:443/path --ca-file my-ca.pem

# VMware VM console via vCenter/ESXi (acquires a WebMKS ticket, then connects)
export VCENTER_PASSWORD=...
./build/vnc-smoketest --vcenter vcsa.example --user administrator@vsphere.local \
    --vm "My VM" --resolution 1280x800 --out screen.png -v

# Proxmox VE VM console (API token, or --user root@pam with $PROXMOX_PASSWORD)
./build/vnc-smoketest --proxmox pve.example --token 'root@pam!tapto=0f2c...' \
    --vm "My VM" --ca-file pve-root-ca.pem --out screen.png -v

# Force a single decoder to isolate a rendering question
./build/vnc-smoketest --host h --encodings raw
```

Use `--insecure` only for lab hosts with self-signed certificates.

### Running the Client Example

```bash
./build/vnc-client                         # localhost, display 0
./build/vnc-client 192.168.1.100 1 mypass  # host, display, password
./build/vnc-client localhost 0 "" --encodings=raw,zrle
./build/vnc-client --help
```

### Running the Server Example

```bash
./build/vnc-server          # display 0 (port 5900)
./build/vnc-server 1 mypass # display 1 with a password
```

### Basic Client Integration

`rfb::Client` keeps a composite of the whole screen itself: every decoded rectangle, CopyRect and DesktopSize is applied to `client.framebuffer()` before `onFramebufferUpdate` fires, so an application only has to read pixels when it wants to render.

```cpp
#include "rfb_client.hpp"
#include "rfb_pixel_format.hpp"

int main() {
    rfb::Client client;                       // or rfb::Client(rfb::TransportType::WEBSOCKET)

    rfb::ClientCallbacks callbacks;
    callbacks.onConnected = [](const rfb::ServerInit& info) {
        std::cout << "Connected to " << info.name << " ("
                  << info.framebufferWidth << "x" << info.framebufferHeight << ")\n";
    };
    callbacks.onFramebufferUpdate = [&](const rfb::FramebufferUpdateMsg&) {
        const rfb::Framebuffer& fb = client.framebuffer();   // already up to date
        // ... blit fb.pixels() (in fb.pixelFormat()) to the screen ...
        client.framebuffer().clearDirtyRegions();
    };
    callbacks.onDesktopResize = [](rfb::U16 w, rfb::U16 h) { /* resize the window */ };
    callbacks.onError = [](const std::string& e) { std::cerr << e << "\n"; };
    client.setCallbacks(callbacks);

    client.connect("192.168.1.100", 1, "password");   // display 1 = port 5901
    client.setEncodings({
        static_cast<rfb::S32>(rfb::EncodingType::ZRLE),
        static_cast<rfb::S32>(rfb::EncodingType::Hextile),
        static_cast<rfb::S32>(rfb::EncodingType::CopyRect),
        static_cast<rfb::S32>(rfb::EncodingType::Raw),
        static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo)});
    client.requestFramebufferUpdate(0, 0, client.serverInfo().framebufferWidth,
                                    client.serverInfo().framebufferHeight, false);

    while (client.isConnected()) {
        if (!client.processMessage()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
```

`setPixelFormat()` switches the decoder and the framebuffer to the new format in the same call; send it before the first `requestFramebufferUpdate()` as the RFC recommends.

### WebSocket and TLS

Pass a `ws://` or `wss://` URL as the host:

```cpp
rfb::Client client(rfb::TransportType::WEBSOCKET);
client.setTLSCAFile("corp-ca.pem");   // optional: trust a private CA as well as the system store
// client.setTLSVerify(false);        // lab hosts with self-signed certificates only
client.connect("wss://esxi.example:443/ticket/" + ticket, 0, "");
```

Certificates are **verified by default** (chain against the platform store - the Windows ROOT store is imported automatically - plus hostname check). The upgrade request offers `Sec-WebSocket-Protocol: binary`, which VMware WebMKS requires.

### VMware VM consoles

`rfb_vmware_console.hpp` does the vSphere API work (REST login, VM lookup by name, SOAP `AcquireTicket`) and returns the `wss://` URL for the VM's WebMKS console:

```cpp
#include "rfb_vmware_console.hpp"

rfb::vmware::VCenterCredentials creds;
creds.host = "vcsa.example";
creds.username = "administrator@vsphere.local";
creds.password = std::getenv("VCENTER_PASSWORD");
// creds.caFile = "corp-ca.pem";  creds.insecure = true;  creds.verbose = true;

// Optional: ask the guest (via VMware Tools) for a screen size first.
rfb::vmware::setScreenResolution(creds, "My VM", 1280, 800);

rfb::vmware::ConsoleTicket ticket = rfb::vmware::acquireConsoleTicket(creds, "My VM");
rfb::Client client(rfb::TransportType::WEBSOCKET);
client.connect(ticket.websocketUrl(), 0, "");   // tickets expire in minutes: connect immediately
```

### Proxmox VE consoles

`rfb_proxmox_console.hpp` (`rfb::proxmox`) does the same for Proxmox: authenticate with an API token (preferred) or username/password, resolve a guest by name across the cluster, request a `vncproxy` ticket, and hand back the `wss://...vncwebsocket` URL plus the auth header the WebSocket upgrade must carry:

```cpp
#include "rfb_proxmox_console.hpp"

rfb::proxmox::Credentials creds;
creds.host = "pve.example";                 // port 8006
creds.apiToken = "root@pam!tapto=0f2c...";  // or creds.username / creds.password
creds.caFile = "pve-root-ca.pem";           // /etc/pve/pve-root-ca.pem on the node

rfb::proxmox::VmRef vm = rfb::proxmox::findVm(creds, "My VM");   // or {"pve", 100, /*lxc=*/false}
rfb::proxmox::ConsoleTicket ticket = rfb::proxmox::acquireConsoleTicket(creds, vm);

rfb::Client client(rfb::TransportType::WEBSOCKET);
client.setTLSCAFile(creds.caFile);
client.setExtraHeaders(ticket.upgradeHeaders());          // PVEAuthCookie or Authorization
client.connect(ticket.websocketUrl(), 0, ticket.rfbPassword());
```

The RFB layer uses standard VNC Authentication with the `vncproxy` ticket as the password.

### Basic Server Integration

```cpp
#include "rfb_server.hpp"
#include "rfb_framebuffer.hpp"

int main() {
    rfb::Server server;
    rfb::Framebuffer framebuffer;
    
    // Configure server
    server.setFramebufferSize(1024, 768);
    server.setPixelFormat(rfb::pixelFormatRgb888());
    server.setName("My VNC Server");
    server.setPassword("mypassword");
    
    // Initialize framebuffer
    framebuffer.initialize(1024, 768, rfb::pixelFormatRgb888());
    
    // Setup callbacks
    rfb::ServerCallbacks callbacks;
    callbacks.onClientConnected = [](rfb::ServerSession* session) {
        std::cout << "Client connected" << std::endl;
    };
    callbacks.onFramebufferUpdateRequest = [&](rfb::ServerSession* session,
                                                   rfb::U16 x, rfb::U16 y,
                                                   rfb::U16 w, rfb::U16 h,
                                                   bool incremental) {
        // Send framebuffer update to client
    };
    server.setCallbacks(callbacks);
    
    // Start server on display 0 (port 5900)
    server.start(0);
    
    // Main loop
    while (server.isRunning()) {
        server.acceptClient();
        server.processMessages();
    }
    
    return 0;
}
```

## Testing

Over 390 test cases run under CTest:

```bash
ctest --test-dir build --output-on-failure
ctest --test-dir build -R ClientTest        # one suite
./build/rfb_client_test --gtest_filter='*Abortive*'
```

`rfb_client_test` drives `rfb::Client` against an in-process fake RFB server, including the three disconnect shapes (FIN, RST, silent) that `tools/fake-rfb.ps1` reproduces by hand against a running binary.

### Test Categories

#### Unit Tests (~425 tests)
- **Buffer Operations**: Read/write operations, byte order conversion
- **Pixel Formats**: Format conversion, color extraction
- **Protocol Messages**: Message serialization/parsing
- **Handshake**: Protocol version negotiation, security handshake
- **Security**: VNC authentication, DES encryption
- **Encodings**: All encoding types (Raw, CopyRect, RRE, Hextile, TRLE, ZRLE)
- **Framebuffer**: Pixel operations, dirty region tracking
- **Transport**: TCP and WebSocket transport implementations, WebSocket upgrade against a fake server
- **Client**: framebuffer compositing, SetPixelFormat sync, disconnect detection (fake RFB server)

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
- `setCallbacks(callbacks)`: Set event callbacks
- `setPixelFormat(format)`: Request pixel format change (decoder and framebuffer switch with it)
- `framebuffer()`: The composite screen, kept current by the client
- `setTLSVerify(bool)` / `setTLSCAFile(path)`: TLS policy for wss:// (verified by default)
- `setEncodings(encodings)`: Set supported encodings
- `requestFramebufferUpdate(x, y, w, h, incremental)`: Request update
- `sendKeyEvent(key, down)`: Send keyboard event
- `sendPointerEvent(button_mask, x, y)`: Send mouse event
- `sendCutText(text)`: Send clipboard text
- `processMessage()`: Process one message (non-blocking)
- `runEventLoop()`: Run message loop (blocking)

#### `rfb::Server`
VNC server implementation.

**Methods:**
- `setFramebufferSize(width, height)`: Configure framebuffer dimensions
- `setPixelFormat(format)`: Set server pixel format
- `setName(name)`: Set server name
- `setPassword(password)`: Enable VNC authentication
- `start(display)`: Start listening on display port
- `stop()`: Stop server
- `setCallbacks(callbacks)`: Set event callbacks
- `acceptClient()`: Accept pending client (non-blocking)
- `processMessages()`: Process messages from all clients
- `runEventLoop()`: Run accept/process loop (blocking)
- `broadcastFramebufferUpdate(msg)`: Send update to all clients

#### `rfb::ServerSession`
Represents a single client session on the server.

**Methods:**
- `isConnected()`: Check if session is active
- `disconnect()`: Close session
- `sendFramebufferUpdate(msg)`: Send update to this client
- `sendBell()`: Send bell notification
- `sendCutText(text)`: Send clipboard text
- `processMessage()`: Process one message from this client

#### `rfb::Framebuffer`
Framebuffer with dirty region tracking.

**Methods:**
- `initialize(width, height, format)`: Initialize framebuffer
- `setPixel(x, y, color)`: Set single pixel
- `getPixel(x, y)`: Get single pixel
- `fillRectangle(x, y, w, h, color)`: Fill region with color
- `getRectangle(x, y, w, h)`: Get pixel data from region
- `markDirty(x, y, w, h)`: Mark region as dirty
- `getDirtyRegions()`: Get all dirty regions
- `clearDirtyRegions()`: Clear dirty tracking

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
- **Server-side ZRLE**: `encodeZrle()` starts a fresh zlib stream per rectangle; RFC 6143 requires one stream per connection, so real clients will fail on the second ZRLE rectangle. The client side is correct.
- **Palette (colour-map) servers**: the client tracks `SetColorMapEntries` but the framebuffer holds raw indices; request a true-colour format with `setPixelFormat()`

## Contributing

Bug reports and pull requests are welcome on GitHub.

- Write tests for new features (`tests/`); the suite must stay green on Windows and Linux
- Maintain RFC 6143 compliance
- Document public APIs in the headers
- Keep the library free of `#ifdef` platform code outside `rfb_platform*.hpp`

## References

- **RFC 6143**: The Remote Framebuffer Protocol (included as `rfc6143.txt`)
- **VNC Protocol**: https://github.com/rfbproto/rfbproto
- **RealVNC**: https://www.realvnc.com/
- **TigerVNC**: https://tigervnc.org/

## License

Apache License 2.0 - see [LICENSE](LICENSE).

Bundled third-party code: `third_party/stb_image_write.h` (public domain / MIT, Sean Barrett), `rfc6143.txt` (IETF Trust).

## Version

Current Version: 0.2.0 - see [CHANGELOG.md](CHANGELOG.md)

## Authors

Centlake Software AB
