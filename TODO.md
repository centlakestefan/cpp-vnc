# TODO

## 1. Move tapto-vnc from vendoring to FetchContent (on hold)

Decision 2026-08-24: consume cpp-vnc via FetchContent pinned to a release tag
instead of the vendored `third_party/rfb/` copy. The reason for vendoring —
patching library bugs locally — is gone: every patch is upstreamed, both repos
have the same owner, and each tag is CI-proven. Vendoring from here on only
reintroduces drift.

### Prerequisite in cpp-vnc (do first, small)

Make this repo a polite subproject: with default options a
`FetchContent_MakeAvailable(cpp-vnc)` currently drags in googletest, 16 test
targets, three example binaries, `enable_testing()`, and the global
`WIN32_LEAN_AND_MEAN`/`NOMINMAX` definitions. Default
`CPP_VNC_BUILD_TESTS` / `CPP_VNC_BUILD_EXAMPLES` to OFF when not built
top-level — minimum CMake is 3.16, so use
`if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)` rather than
`PROJECT_IS_TOP_LEVEL` (3.21+). Tag as part of the next release.

### tapto-vnc side

Replace the `tapto_rfb` target and `third_party/rfb/` with:

```cmake
FetchContent_Declare(cpp-vnc
  GIT_REPOSITORY https://github.com/centlakestefan/cpp-vnc.git
  GIT_TAG        v0.3.0)          # bump deliberately, per release
set(CPP_VNC_BUILD_TESTS OFF)
set(CPP_VNC_BUILD_EXAMPLES OFF)
set(CPP_VNC_BUILD_CONSOLE OFF)    # tapto-vnc has its own vmware_console
FetchContent_MakeAvailable(cpp-vnc)
# target_link_libraries(tapto_vnc PRIVATE cpp-vnc::rfb)
```

Notes:
- Dependency dedup works out: both projects FetchContent `zlib` /
  `nlohmann_json` / `httplib` under the same names and the first declaration
  wins, so tapto-vnc keeps its pins.
- Tandem development: `-DFETCHCONTENT_SOURCE_DIR_CPP-VNC=C:/proj/cpp-vnc`
  builds against the local working tree — replaces the vendor workflow.
- Behaviour deltas tapto-vnc must absorb on switch:
  - `wss://` verifies certificates by default now; its ESXi connections need
    `setTLSVerify(false)` or a CA file.
  - `rfb::Rectangle` (framebuffer variant) is now `rfb::Region`.
  - Optional but worthwhile: delete `VncSession`'s hand-rolled compositing in
    favour of `Client::framebuffer()` / `updateCount()` / `onDesktopResize`,
    and consider replacing its vendored `vmware_console` with
    `cpp-vnc::rfb_console` (which also brings Proxmox).

## 2. Clean up compile warnings

GCC `-Wall -Wextra` build emits 32 warnings (MSVC CI warns similarly). All
mechanical; inventory as of 2026-08-24:

| Where | What |
| --- | --- |
| `src/rfb_encoding_manager.cpp` (16) | `-Wunused-parameter` in the stub encoder/decoder lambdas — name the params `/*pixels*/` etc. or `(void)` them |
| `examples/vnc_server.cpp` (5) | unused params/vars in callbacks |
| `src/rfb_security.cpp` (4) | unused `response`/`challenge` params in SecurityNone, plus `-Wdeprecated-declarations` for OpenSSL `DES_*` (3.0+ deprecation; either suppress locally with a comment or move VNC auth to `EVP` + legacy provider — note OpenSSL 4.0.1 on the MSVC runner still links it fine) |
| `src/rfb_platform_impl.hpp` (2) | `-Wunknown-pragmas` (an MSVC `#pragma` seen by GCC — guard with `#ifdef _MSC_VER`) |
| `src/rfb_client.cpp` (2) | unused `palette_index` variable, one unused param |
| `src/rfb_server_messages.cpp`, `src/rfb_server.cpp`, `src/rfb_encoding_hextile.cpp` (1 each) | unused param `msg`; unused-but-set variable; unused variable `sr` |

After cleanup, consider promoting warnings to errors in CI
(`-Werror` / `/WX` behind an option, e.g. `CPP_VNC_WERROR=ON` set only in the
workflow) so they cannot accumulate again.
