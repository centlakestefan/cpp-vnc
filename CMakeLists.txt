cmake_minimum_required(VERSION 3.16)
project(cpp-vnc VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(CPP_VNC_BUILD_TESTS    "Build the gtest suite"                       ON)
option(CPP_VNC_BUILD_EXAMPLES "Build the example client/server binaries"    ON)
option(CPP_VNC_BUILD_CONSOLE  "Build the VMware/Proxmox console helpers (needs cpp-httplib + nlohmann_json)" ON)

# --- Dependencies -----------------------------------------------------------
# OpenSSL: DES for VNC authentication, SHA-1 for the WebSocket handshake, TLS
# for wss://. zlib: ZRLE.
# OpenSSL. On MSVC the usual install is Shining Light's "Win64 OpenSSL"
# (C:/Program Files/OpenSSL-Win64), whose lib/VC/x64/<MD|MT>/ layout older
# FindOpenSSL modules (CMake < 3.27) do not search, so it finds the headers
# and then reports the libraries missing. Point it at them explicitly.
if(MSVC AND NOT LIB_EAY_RELEASE)
  set(_ssl_roots "$ENV{OPENSSL_ROOT_DIR}" "$ENV{ProgramW6432}/OpenSSL-Win64"
                 "$ENV{ProgramFiles}/OpenSSL-Win64" "C:/Program Files/OpenSSL-Win64" "C:/OpenSSL-Win64")
  foreach(_root IN LISTS _ssl_roots)
    if(_root AND EXISTS "${_root}/include/openssl/ssl.h")
      file(GLOB _crypto "${_root}/lib/VC/x64/MD/libcrypto.lib" "${_root}/lib/VC/libcrypto64MD.lib"
                        "${_root}/lib/libcrypto.lib")
      file(GLOB _ssl    "${_root}/lib/VC/x64/MD/libssl.lib"    "${_root}/lib/VC/libssl64MD.lib"
                        "${_root}/lib/libssl.lib")
      if(_crypto AND _ssl)
        list(GET _crypto 0 _crypto)
        list(GET _ssl 0 _ssl)
        set(OPENSSL_ROOT_DIR "${_root}" CACHE PATH "" FORCE)
        set(OPENSSL_INCLUDE_DIR "${_root}/include" CACHE PATH "" FORCE)
        # On MSVC FindOpenSSL derives OPENSSL_CRYPTO_LIBRARY from these
        # per-configuration cache entries, so they are what must be set.
        set(LIB_EAY_RELEASE "${_crypto}" CACHE FILEPATH "" FORCE)
        set(LIB_EAY_DEBUG   "${_crypto}" CACHE FILEPATH "" FORCE)
        set(SSL_EAY_RELEASE "${_ssl}"    CACHE FILEPATH "" FORCE)
        set(SSL_EAY_DEBUG   "${_ssl}"    CACHE FILEPATH "" FORCE)
        message(STATUS "Using OpenSSL from ${_root}")
        break()
      endif()
    endif()
  endforeach()
endif()
find_package(OpenSSL REQUIRED)

include(FetchContent)

# zlib: use the system one when present (Linux, MinGW); otherwise build it
# from source, which is what an MSVC runner without vcpkg needs.
find_package(ZLIB QUIET)
if(NOT ZLIB_FOUND)
  message(STATUS "zlib not found; fetching and building it")
  set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG        v1.3.1
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(zlib)
  add_library(ZLIB::ZLIB INTERFACE IMPORTED)
  set_target_properties(ZLIB::ZLIB PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${zlib_SOURCE_DIR};${zlib_BINARY_DIR}"
    INTERFACE_LINK_LIBRARIES zlibstatic)
endif()

if(CPP_VNC_BUILD_CONSOLE)
  set(JSON_BuildTests OFF CACHE INTERNAL "")
  FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE)
  set(HTTPLIB_REQUIRE_OPENSSL ON CACHE INTERNAL "")
  FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.15.3
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(nlohmann_json httplib)
endif()

if(CPP_VNC_BUILD_TESTS)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(googletest)
  enable_testing()
endif()

# Declared after FetchContent so the fetched dependencies keep their own
# Windows defines. NOMINMAX: <windows.h> defines min/max macros that break
# std::min/std::max under MSVC. WIN32_LEAN_AND_MEAN keeps winsock.h out when
# winsock2.h is in use.
if(WIN32)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# MinGW: link the GCC runtime statically so the binaries do not depend on
# whichever libstdc++-6.dll happens to be first on PATH.
if(MINGW)
  add_link_options(-static-libgcc -static-libstdc++)
endif()

function(cpp_vnc_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /EHsc /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
endfunction()

# --- Library ----------------------------------------------------------------
add_library(rfb STATIC
  src/rfb_buffer.cpp
  src/rfb_client.cpp
  src/rfb_connection.cpp
  src/rfb_encoding_copyrect.cpp
  src/rfb_encoding_hextile.cpp
  src/rfb_encoding_manager.cpp
  src/rfb_encoding_raw.cpp
  src/rfb_encoding_rre.cpp
  src/rfb_encoding_trle.cpp
  src/rfb_encoding_zrle.cpp
  src/rfb_framebuffer.cpp
  src/rfb_handshake.cpp
  src/rfb_messages.cpp
  src/rfb_pixel_format.cpp
  src/rfb_pseudo_encodings.cpp
  src/rfb_security.cpp
  src/rfb_server.cpp
  src/rfb_server_messages.cpp
  src/rfb_transport.cpp
  src/rfb_websocket.cpp
)
add_library(cpp-vnc::rfb ALIAS rfb)
target_include_directories(rfb PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(rfb PUBLIC OpenSSL::SSL OpenSSL::Crypto ZLIB::ZLIB)
if(WIN32)
  target_link_libraries(rfb PUBLIC ws2_32 crypt32)
endif()
cpp_vnc_warnings(rfb)

# --- Hypervisor console helpers (VMware WebMKS, Proxmox) --------------------
if(CPP_VNC_BUILD_CONSOLE)
  add_library(rfb_console STATIC
    src/rfb_vmware_console.cpp
    src/rfb_proxmox_console.cpp)
  add_library(cpp-vnc::rfb_console ALIAS rfb_console)
  target_include_directories(rfb_console PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(rfb_console
    PRIVATE nlohmann_json::nlohmann_json httplib::httplib OpenSSL::SSL OpenSSL::Crypto)
  target_compile_definitions(rfb_console PRIVATE CPPHTTPLIB_OPENSSL_SUPPORT)
  cpp_vnc_warnings(rfb_console)
endif()

# --- Examples ---------------------------------------------------------------
if(CPP_VNC_BUILD_EXAMPLES)
  add_executable(vnc-client examples/vnc_client.cpp)
  target_link_libraries(vnc-client PRIVATE rfb)
  target_include_directories(vnc-client SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")

  add_executable(vnc-server examples/vnc_server.cpp)
  target_link_libraries(vnc-server PRIVATE rfb)

  add_executable(vnc-smoketest examples/vnc_smoketest.cpp)
  target_link_libraries(vnc-smoketest PRIVATE rfb)
  target_include_directories(vnc-smoketest SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
  if(CPP_VNC_BUILD_CONSOLE)
    target_link_libraries(vnc-smoketest PRIVATE rfb_console)
    target_compile_definitions(vnc-smoketest PRIVATE CPP_VNC_HAVE_CONSOLE=1)
  endif()

  foreach(exe vnc-client vnc-server vnc-smoketest)
    cpp_vnc_warnings(${exe})
  endforeach()
  install(TARGETS vnc-client vnc-server vnc-smoketest RUNTIME DESTINATION bin)
endif()

# --- Tests ------------------------------------------------------------------
if(CPP_VNC_BUILD_TESTS)
  include(GoogleTest)
  set(CPP_VNC_TESTS
    rfb_buffer_test
    rfb_pixel_format_test
    rfb_messages_test
    rfb_server_messages_test
    rfb_handshake_test
    rfb_security_test
    rfb_framebuffer_test
    rfb_encoding_raw_test
    rfb_encoding_copyrect_test
    rfb_encoding_rre_test
    rfb_encoding_hextile_test
    rfb_encoding_trle_test
    rfb_encoding_zrle_test
    rfb_websocket_test
    rfb_client_test
    rfb_integration_test
  )
  foreach(t ${CPP_VNC_TESTS})
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} PRIVATE rfb GTest::gtest_main)
    gtest_discover_tests(${t} DISCOVERY_TIMEOUT 60)
  endforeach()
  if(CPP_VNC_BUILD_CONSOLE)
    add_executable(rfb_proxmox_console_test tests/rfb_proxmox_console_test.cpp)
    target_link_libraries(rfb_proxmox_console_test PRIVATE rfb_console GTest::gtest_main)
    gtest_discover_tests(rfb_proxmox_console_test DISCOVERY_TIMEOUT 60)
  endif()
endif()
