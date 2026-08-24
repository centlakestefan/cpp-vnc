# Changelog

## 0.3.0 - 2026-08-24

### Added
- **Proxmox VE console support.** `rfb_proxmox_console.hpp` (`rfb::proxmox`): API token or username/password login (a bare username gets the pam realm), guest lookup by name across the cluster, node auto-discovery, `vncproxy` ticket, and the `wss://.../vncwebsocket` URL plus the auth header the WebSocket upgrade must carry. Wire-verified against a real node: both auth paths, qemu and lxc consoles, and vncterm honouring `setPixelFormat(RGB888)` from its 8bpp palette default. Each lxc connection is its own tty session by design - there is no shared container framebuffer.
- `Transport::setExtraHeaders()` / `Client::setExtraHeaders()`: additional HTTP headers on the WebSocket upgrade request (Proxmox needs `Cookie: PVEAuthCookie=...` or `Authorization: PVEAPIToken=...`). Header values are validated against control characters.
- `vnc-smoketest`: `--proxmox`, `--vmid`, `--node`, `--lxc`, `--token`; `--enter` taps Return for text consoles that draw nothing until a key arrives; `-v` prints per-rectangle decode diagnostics (encoding, wire bytes, decoded and non-zero pixel counts).

### Changed
- The console helper target is `rfb_console` (`cpp-vnc::rfb_console`, option `CPP_VNC_BUILD_CONSOLE`), holding both the VMware and Proxmox helpers.
- `vnc-smoketest`: explicit `--user`/`--token` beat `$PROXMOX_TOKEN`/`$PROXMOX_USER` from the environment.

## 0.2.0 - 2026-08-22

Consolidates the fixes and test code that accumulated in the two consumers
of this library (`testvnc`, `tapto-vnc`) back into the library.

### Build
- **Bazel replaced by CMake.** `cmake -S . -B build && cmake --build build && ctest --test-dir build`.
  OpenSSL and zlib via `find_package`; GoogleTest, cpp-httplib and nlohmann/json via FetchContent.
  Library target `cpp-vnc::rfb`; optional `cpp-vnc::rfb_console`.
- Examples moved to `examples/` (`vnc_client.cpp`, `vnc_server.cpp`, new `vnc_smoketest.cpp`);
  `stb_image_write.h` to `third_party/`.
- MinGW builds link the GCC runtime statically.
- CI (GitHub Actions, Linux + Windows) runs the whole test suite; previously only the client was built.

### Fixed (upstreamed from tapto-vnc's vendored copy)
- `rfb_handshake.cpp`: `serialize(ProtocolVersion)` wrote 13 bytes into a 12-byte vector (one-byte heap overflow on every connection).
- `rfb_connection.cpp`, `rfb_websocket.cpp`: `hasDataAvailable()` honours `POLLHUP`/`POLLERR`. On Windows a reset socket never sets `POLLIN`, so a dead console looked idle until the next send failed.
- `rfb_client.cpp`: the readiness poll in `processMessage()` runs inside the `try`, so a poll failure is reported through `onError`/`onDisconnected` like any other connection fault.
- `rfb_websocket.cpp`: upgrade request sends `Sec-WebSocket-Protocol: binary` (VMware WebMKS closes the connection with zero bytes without it); `Sec-WebSocket-Accept` matched case-insensitively with whitespace trimmed (VCSA 8.0 spells it `Sec-Websocket-Accept`); failure message includes the server's response.
- `rfb_encoding_hextile.cpp`: subrectangles clipped in x and y separately so an over-wide subrect cannot wrap onto the next row.
- `rfb_platform_impl.hpp`: `get_error_string()` handles `FormatMessage` returning nothing and strips the trailing `.\r\n`.

### Fixed (issues tapto-vnc documented but worked around)
- `Client::setPixelFormat()` now updates the format the decoder uses and converts the framebuffer; previously it sent the message and kept decoding in the old format, corrupting every subsequent rectangle.
- `WebSocketTransport::parseUrl()` rejects URLs containing whitespace or control characters instead of writing them into the HTTP request.
- **`wss://` certificates are verified by default.** The `m_tlsVerify = false; // testing` hack is gone. Verification checks the chain against the platform store (the Windows ROOT store is imported via CryptoAPI) plus the hostname (`SSL_set1_host`). Opt out per connection with `Client::setTLSVerify(false)`; add a private CA with `Client::setTLSCAFile(path)`. A verification failure names the OpenSSL reason and both remedies.

### Fixed (found while bringing the test suite back)
- ODR violation: `rfb::Rectangle` was defined differently in `rfb_framebuffer.hpp` and `rfb_server_messages.hpp`, and `rfb_client.cpp` re-declared `EncodingManager` to dodge it. The framebuffer type is now `rfb::Region`; the client includes the real header.
- The camelCase rename (`0a6e6b6`) was incomplete: `rfb_pixel_format.cpp` still defined `pixel_format_rgb888()` etc. under their old names, `parseSecurityTypes` was misspelled `parsePecurityTypes`, `RRESubrect::pixel_value` was never renamed, and every test and the server example still used the old API. None of it had compiled since.
- `TCPTransport::accept()` / `WebSocketTransport::accept()` return `nullptr` on a non-blocking listener with nothing pending instead of throwing (the server example logged an error on every poll).
- Integration test fixture raced the server between two threads and never joined the server thread (`std::terminate` on every test).
- Decoder unit tests wrote pixel values big-endian with `Buffer::writeU32` against a little-endian pixel format, RRE tests had the count/background fields swapped, and ZRLE tests passed wire bytes to a decoder that takes inflated tile data. The decoders were right; the tests now are too.

### Added
- `Client::framebuffer()`: the client maintains a composite `rfb::Framebuffer` itself, applying every decoded rectangle, CopyRect and DesktopSize before `onFramebufferUpdate`. Both consumers had reimplemented this. `Client::updateCount()`, `ClientCallbacks::onDesktopResize`.
- `Transport::setTLSVerify()` / `setTLSCAFile()` virtuals, forwarded by `Client`, so TLS policy can be set without knowing the transport type.
- `rfb_vmware_console.hpp` (`rfb::vmware`): vSphere REST login, VM lookup, SOAP `AcquireTicket("webmks")`, `setScreenResolution()` through VMware Tools. From tapto-vnc, itself a rewrite of testvnc's `vmware_auth`/`vmware_ticket`.
- `examples/vnc_smoketest.cpp`: connect over TCP, a WebSocket URL, or a VMware VM console; capture; write a PNG. `--encodings` restricts the decoders offered; `--ca-file` / `--insecure` set TLS policy.
- `tools/fake-rfb.ps1`: stub RFB server with `reset` / `fin` / `hold` modes for reproducing disconnects by hand.
- `rfb_client_test.cpp`: in-process fake RFB server; tests for compositing, CopyRect, DesktopSize, out-of-bounds clipping, `setPixelFormat` sync, and the three disconnect shapes (the RST test fails without the `POLLHUP` fix).
- Regression tests for the handshake size, URL validation, `Sec-WebSocket-Protocol`, case-insensitive `Sec-WebSocket-Accept`, zero-byte close, and hextile clipping.
- `platform_set_blocking()` in `rfb_platform_impl.hpp`.

### Known issues
- `encodeZrle()` (server side) compresses each rectangle with a fresh zlib stream; RFC 6143 requires one stream per connection. The client side is correct.
- `Framebuffer` dirty regions accumulate until the consumer calls `clearDirtyRegions()`.
