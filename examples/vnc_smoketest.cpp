// Smoke test: connect to a VNC server (or a VMware VM console), capture the
// screen, write a PNG. No UI, no event loop beyond what the capture needs.
//
// This exists to prove the whole client stack end to end - transport, TLS,
// handshake, decoders, framebuffer compositing - against a real server from
// the command line, which is where most of the bugs this library has had were
// found. It is also the reference for how a consumer is meant to drive
// rfb::Client when all it wants is the picture.

#include "rfb_client.hpp"
#include "rfb_pixel_format.hpp"
#ifdef CPP_VNC_HAVE_CONSOLE
#include "rfb_proxmox_console.hpp"
#include "rfb_vmware_console.hpp"
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

void usage(const char* argv0) {
    std::cout
        << "Usage: " << argv0 << " [options]\n\n"
        << "Direct VNC (default):\n"
        << "  --host <host>       VNC server host (default: localhost)\n"
        << "  --display <n>       Display number; port is 5900+n (default: 0)\n"
        << "  --password <pw>     VNC password (default: none)\n\n"
        << "WebSocket:\n"
        << "  --url <ws[s]://..>  Connect to RFB over a WebSocket instead\n\n"
#ifdef CPP_VNC_HAVE_CONSOLE
        << "VMware console (WebMKS over wss):\n"
        << "  --vcenter <host>    vCenter/ESXi host; enables VMware mode\n"
        << "  --vm <name>         VM name to open the console for\n"
        << "  --user <name>       vCenter username (or $VCENTER_USER)\n"
        << "  --resolution WxH    Ask the guest (via VMware Tools) for this size first\n"
        << "  Password is read from $VCENTER_PASSWORD.\n\n"
        << "Proxmox console (noVNC over wss, port 8006):\n"
        << "  --proxmox <host>    Proxmox host; enables Proxmox mode\n"
        << "  --vm <name>         Guest name (looked up across the cluster), or\n"
        << "  --vmid <n>          Guest id; with --node <name> unless the cluster has one\n"
        << "  --lxc               The guest is a container rather than a VM\n"
        << "  --token <t>         API token 'user@realm!id=uuid' (or $PROXMOX_TOKEN), or\n"
        << "  --user <name>       e.g. root@pam (or $PROXMOX_USER) with $PROXMOX_PASSWORD\n\n"
#endif
        << "TLS (wss:// and vCenter):\n"
        << "  --ca-file <pem>     Trust this CA bundle in addition to the system store\n"
        << "  --insecure          Skip TLS certificate verification\n\n"
        << "Common:\n"
        << "  --out <path>        Output PNG path (default: screenshot.png)\n"
        << "  --timeout <ms>      Capture timeout (default: 3000)\n"
        << "  --settle <ms>       Quiet period before sampling (default: 300)\n"
        << "  --encodings <list>  Comma-separated subset to offer the server,\n"
        << "                      e.g. raw | hextile | zrle,hextile,raw\n"
        << "  --wake              Tap Shift first, to dismiss a blank screen saver\n"
        << "  --enter             Tap Return first - a fresh text console (Proxmox\n"
        << "                      lxc/vncterm) often draws nothing until a key arrives\n"
        << "  -v, --verbose       Log each step\n"
        << "  -h, --help          Show this help\n";
}

std::string fromEnv(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

// Returns the value following `flag`, or nullptr if it is absent or unpaired.
const char* option(int argc, char** argv, int& i, const char* flag) {
    if (std::string(argv[i]) != flag) return nullptr;
    if (i + 1 >= argc) {
        std::cerr << "ERROR: " << flag << " requires a value\n";
        std::exit(2);
    }
    return argv[++i];
}

std::vector<rfb::S32> parseEncodings(const std::string& list) {
    static const std::map<std::string, rfb::EncodingType> kByName = {
        {"raw",      rfb::EncodingType::Raw},
        {"copyrect", rfb::EncodingType::CopyRect},
        {"rre",      rfb::EncodingType::RRE},
        {"hextile",  rfb::EncodingType::Hextile},
        {"trle",     rfb::EncodingType::TRLE},
        {"zrle",     rfb::EncodingType::ZRLE},
        {"desktop",  rfb::EncodingType::DesktopSizePseudo},
    };
    std::vector<rfb::S32> out;
    std::stringstream parts(list);
    std::string name;
    while (std::getline(parts, name, ',')) {
        if (name.empty()) continue;
        const auto it = kByName.find(name);
        if (it == kByName.end()) {
            std::cerr << "ERROR: unknown encoding '" << name << "'\n";
            std::exit(2);
        }
        out.push_back(static_cast<rfb::S32>(it->second));
    }
    return out;
}

// Pumps messages until the picture stops changing for `settle` or `timeout`
// elapses. Returns false if the server sent no framebuffer data at all.
//
// `settle` exists because the first update after connect often arrives in
// several pieces; sampling too eagerly captures a half-drawn screen.
bool capture(rfb::Client& client, milliseconds timeout, milliseconds settle) {
    const auto& info = client.serverInfo();
    client.requestFramebufferUpdate(0, 0, info.framebufferWidth, info.framebufferHeight, false);

    const auto start = Clock::now();
    auto lastChange = start;
    rfb::U64 seen = client.updateCount();
    bool gotAny = false;

    while (Clock::now() - start < timeout) {
        if (!client.processMessage()) {
            if (!client.isConnected()) break;
            if (gotAny && Clock::now() - lastChange >= settle) break;
            std::this_thread::sleep_for(milliseconds(10));
            continue;
        }
        if (client.updateCount() != seen) {
            seen = client.updateCount();
            gotAny = true;
            lastChange = Clock::now();
            // Ask for whatever changed since; a server that has nothing new
            // simply does not answer, which is what lets the settle timer run.
            client.requestFramebufferUpdate(0, 0, info.framebufferWidth, info.framebufferHeight, true);
        }
    }
    return gotAny;
}

// RGB888 conversion of the composite, whatever pixel format the server uses.
std::vector<unsigned char> toRgb(const rfb::Framebuffer& fb) {
    const rfb::PixelFormat& fmt = fb.pixelFormat();
    const auto& pixels = fb.pixels();
    std::vector<unsigned char> rgb(pixels.size() * 3);
    auto scale = [](rfb::U16 value, rfb::U16 max) -> unsigned char {
        if (max == 0) return 0;
        return static_cast<unsigned char>((static_cast<unsigned>(value) * 255 + max / 2) / max);
    };
    for (size_t i = 0; i < pixels.size(); ++i) {
        rgb[i * 3 + 0] = scale(rfb::extractRed(pixels[i], fmt), fmt.redMax);
        rgb[i * 3 + 1] = scale(rfb::extractGreen(pixels[i], fmt), fmt.greenMax);
        rgb[i * 3 + 2] = scale(rfb::extractBlue(pixels[i], fmt), fmt.blueMax);
    }
    return rgb;
}

}  // namespace

int main(int argc, char** argv) {
    std::string host = "localhost";
    int display = 0;
    std::string password;
    std::string url;
    std::string vcenterHost, vmName, vcenterUser, resolution, caFile;
    std::string proxmoxHost, proxmoxNode, proxmoxToken;
    int vmid = 0;
    bool lxc = false;
    bool insecure = false;
    std::string out = "screenshot.png";
    int timeoutMs = 3000;
    int settleMs = 300;
    bool verbose = false;
    bool wake = false;
    bool enter = false;
    std::string encodings;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") { usage(argv[0]); return 0; }
        if (arg == "--insecure") { insecure = true; continue; }
        if (arg == "--wake") { wake = true; continue; }
        if (arg == "--enter") { enter = true; continue; }
        if (arg == "--lxc") { lxc = true; continue; }
        if (const char* v = option(argc, argv, i, "--proxmox"))    { proxmoxHost = v; continue; }
        if (const char* v = option(argc, argv, i, "--node"))       { proxmoxNode = v; continue; }
        if (const char* v = option(argc, argv, i, "--vmid"))       { vmid = std::atoi(v); continue; }
        if (const char* v = option(argc, argv, i, "--token"))      { proxmoxToken = v; continue; }
        if (arg == "-v" || arg == "--verbose") { verbose = true; continue; }
        if (const char* v = option(argc, argv, i, "--host"))       { host = v; continue; }
        if (const char* v = option(argc, argv, i, "--display"))    { display = std::atoi(v); continue; }
        if (const char* v = option(argc, argv, i, "--password"))   { password = v; continue; }
        if (const char* v = option(argc, argv, i, "--url"))        { url = v; continue; }
        if (const char* v = option(argc, argv, i, "--vcenter"))    { vcenterHost = v; continue; }
        if (const char* v = option(argc, argv, i, "--vm"))         { vmName = v; continue; }
        if (const char* v = option(argc, argv, i, "--user"))       { vcenterUser = v; continue; }
        if (const char* v = option(argc, argv, i, "--resolution")) { resolution = v; continue; }
        if (const char* v = option(argc, argv, i, "--ca-file"))    { caFile = v; continue; }
        if (const char* v = option(argc, argv, i, "--encodings"))  { encodings = v; continue; }
        if (const char* v = option(argc, argv, i, "--out"))        { out = v; continue; }
        if (const char* v = option(argc, argv, i, "--timeout"))    { timeoutMs = std::atoi(v); continue; }
        if (const char* v = option(argc, argv, i, "--settle"))     { settleMs = std::atoi(v); continue; }
        std::cerr << "ERROR: unknown argument '" << arg << "'\n\n";
        usage(argv[0]);
        return 2;
    }

    std::vector<std::string> upgradeHeaders;
    try {
#ifdef CPP_VNC_HAVE_CONSOLE
        if (!proxmoxHost.empty()) {
            rfb::proxmox::Credentials creds;
            creds.host = proxmoxHost;
            // Explicit flags beat environment variables: --user must not be
            // shadowed by a stale $PROXMOX_TOKEN (the helper prefers a token
            // whenever one is set), and --token wins over $PROXMOX_USER.
            if (!proxmoxToken.empty()) {
                creds.apiToken = proxmoxToken;
            } else if (!vcenterUser.empty()) {
                creds.username = vcenterUser;
                creds.password = fromEnv("PROXMOX_PASSWORD");
            } else {
                creds.apiToken = fromEnv("PROXMOX_TOKEN");
                if (creds.apiToken.empty()) {
                    creds.username = fromEnv("PROXMOX_USER");
                    creds.password = fromEnv("PROXMOX_PASSWORD");
                }
            }
            creds.insecure = insecure;
            creds.caFile = caFile;
            creds.verbose = verbose;
            if (creds.apiToken.empty() && (creds.username.empty() || creds.password.empty())) {
                std::cerr << "ERROR: pass --token (or $PROXMOX_TOKEN), or --user with $PROXMOX_PASSWORD\n";
                return 2;
            }

            rfb::proxmox::VmRef vm;
            if (!vmName.empty()) {
                vm = rfb::proxmox::findVm(creds, vmName);
                std::cout << "Guest '" << vmName << "' is " << (vm.lxc ? "lxc " : "qemu ") << vm.vmid
                          << " on node " << vm.node << "\n";
            } else if (vmid > 0) {
                vm.vmid = vmid;
                vm.lxc = lxc;
                vm.node = proxmoxNode;
                if (vm.node.empty()) {
                    const std::vector<std::string> nodes = rfb::proxmox::listNodes(creds);
                    if (nodes.size() != 1) {
                        std::cerr << "ERROR: cluster has " << nodes.size() << " nodes; pass --node\n";
                        return 2;
                    }
                    vm.node = nodes.front();
                }
            } else {
                std::cerr << "ERROR: --proxmox requires --vm <name> or --vmid <n>\n";
                return 2;
            }

            const rfb::proxmox::ConsoleTicket ticket = rfb::proxmox::acquireConsoleTicket(creds, vm);
            std::cout << "Console ticket acquired; connecting to " << ticket.host << ":" << ticket.port
                      << " (VNC port " << ticket.vncPort << ") ...\n";
            url = ticket.websocketUrl();
            upgradeHeaders = ticket.upgradeHeaders();
            password = ticket.rfbPassword();
        }

        if (!vcenterHost.empty()) {
            if (vmName.empty()) { std::cerr << "ERROR: --vcenter requires --vm\n"; return 2; }
            rfb::vmware::VCenterCredentials creds;
            creds.host = vcenterHost;
            creds.username = vcenterUser.empty() ? fromEnv("VCENTER_USER") : vcenterUser;
            creds.password = fromEnv("VCENTER_PASSWORD");
            creds.insecure = insecure;
            creds.caFile = caFile;
            creds.verbose = verbose;
            if (creds.username.empty()) { std::cerr << "ERROR: pass --user or set VCENTER_USER\n"; return 2; }
            if (creds.password.empty()) { std::cerr << "ERROR: set VCENTER_PASSWORD\n"; return 2; }

            if (!resolution.empty()) {
                int w = 0, h = 0;
                if (std::sscanf(resolution.c_str(), "%dx%d", &w, &h) != 2 || w <= 0 || h <= 0) {
                    std::cerr << "ERROR: --resolution expects WxH\n";
                    return 2;
                }
                const rfb::vmware::ScreenSize size = rfb::vmware::setScreenResolution(creds, vmName, w, h);
                if (size.valid()) std::cout << "Guest screen: " << size.width << "x" << size.height << "\n";
                if (!size.note.empty()) std::cout << "Note: " << size.note << "\n";
            }

            const rfb::vmware::ConsoleTicket ticket = rfb::vmware::acquireConsoleTicket(creds, vmName);
            std::cout << "Console ticket acquired for '" << vmName << "'; connecting to "
                      << ticket.host << ":" << ticket.port << " ...\n";
            // The ticket is short-lived, so connect immediately after acquiring.
            url = ticket.websocketUrl();
        }
#else
        if (!vcenterHost.empty() || !proxmoxHost.empty()) {
            std::cerr << "ERROR: built without console support (CPP_VNC_BUILD_CONSOLE=OFF)\n";
            return 2;
        }
#endif

        const bool websocket = !url.empty();
        rfb::Client client(websocket ? rfb::TransportType::WEBSOCKET : rfb::TransportType::TCP);

        std::string lastError;
        rfb::ClientCallbacks callbacks;
        callbacks.onError = [&](const std::string& message) {
            lastError = message;
            if (verbose) std::cerr << "[rfb] " << message << "\n";
        };
        callbacks.onDisconnected = [&]() {
            if (verbose) std::cerr << "[rfb] disconnected" << (lastError.empty() ? "" : ": " + lastError) << "\n";
        };
        callbacks.onFramebufferUpdate = [&](const rfb::FramebufferUpdateMsg& msg) {
            if (verbose) {
                std::cerr << "[rfb] update with " << msg.rectangles.size() << " rectangle(s)\n";
                for (const rfb::Rectangle& r : msg.rectangles) {
                    size_t nonzero = 0;
                    for (rfb::U32 px : r.decodedPixels) {
                        if (px != 0) ++nonzero;
                    }
                    std::cerr << "[rfb]   enc " << r.encodingType << ": " << r.width << "x" << r.height
                              << " at " << r.xPosition << "," << r.yPosition
                              << ", " << r.pixelData.size() << " bytes -> " << r.decodedPixels.size()
                              << " px (" << nonzero << " non-zero)\n";
                }
            }
            client.framebuffer().clearDirtyRegions();
        };
        client.setCallbacks(callbacks);

        client.setTLSVerify(!insecure);
        if (!caFile.empty()) client.setTLSCAFile(caFile);
        if (!upgradeHeaders.empty()) client.setExtraHeaders(upgradeHeaders);

        if (websocket) {
            // Tickets are credentials: print the URL only up to the path.
            std::cout << "Connecting to " << url.substr(0, url.find('/', url.find("://") + 3)) << " ...\n";
            client.connect(url, 0, password);
        } else {
            std::cout << "Connecting to " << host << ":" << (5900 + display) << " ...\n";
            client.connect(host, static_cast<rfb::U16>(display), password);
        }

        const rfb::ServerInit& info = client.serverInfo();
        std::cout << "Connected.\n"
                  << "  desktop: " << info.name << "\n"
                  << "  size:    " << info.framebufferWidth << "x" << info.framebufferHeight << "\n"
                  << "  format:  " << int(info.pixelFormat.bitsPerPixel) << "bpp, depth "
                  << int(info.pixelFormat.depth) << ", "
                  << (info.pixelFormat.trueColorFlag ? "true colour" : "palette") << "\n";

        if (!info.pixelFormat.trueColorFlag) {
            // Ask for something we can render rather than tracking a colour map.
            if (verbose) std::cerr << "[rfb] palette format offered; requesting RGB888\n";
            client.setPixelFormat(rfb::pixelFormatRgb888());
        }

        std::vector<rfb::S32> offered = encodings.empty()
            ? std::vector<rfb::S32>{
                  static_cast<rfb::S32>(rfb::EncodingType::ZRLE),
                  static_cast<rfb::S32>(rfb::EncodingType::TRLE),
                  static_cast<rfb::S32>(rfb::EncodingType::Hextile),
                  static_cast<rfb::S32>(rfb::EncodingType::RRE),
                  static_cast<rfb::S32>(rfb::EncodingType::CopyRect),
                  static_cast<rfb::S32>(rfb::EncodingType::Raw),
                  static_cast<rfb::S32>(rfb::EncodingType::DesktopSizePseudo)}
            : parseEncodings(encodings);
        client.setEncodings(offered);

        if (enter) {
            // A key a text console responds to: it redraws the prompt line.
            constexpr rfb::U32 kReturn = 0xFF0D;
            client.sendKeyEvent(kReturn, true);
            std::this_thread::sleep_for(milliseconds(60));
            client.sendKeyEvent(kReturn, false);
            std::this_thread::sleep_for(milliseconds(500));
            std::cout << "Sent Return.\n";
        }

        if (wake) {
            // Shift dismisses a blank screen saver but types nothing.
            constexpr rfb::U32 kShiftLeft = 0xFFE1;
            client.sendKeyEvent(kShiftLeft, true);
            std::this_thread::sleep_for(milliseconds(60));
            client.sendKeyEvent(kShiftLeft, false);
            std::this_thread::sleep_for(milliseconds(1200));
            std::cout << "Sent wake keystroke.\n";
        }

        if (!capture(client, milliseconds(timeoutMs), milliseconds(settleMs))) {
            std::cerr << "ERROR: no framebuffer data arrived within " << timeoutMs << "ms"
                      << (lastError.empty() ? "" : " (last error: " + lastError + ")") << "\n";
            return 1;
        }

        const rfb::Framebuffer& fb = client.framebuffer();
        if (verbose) {
            size_t nonzero = 0;
            for (rfb::U32 px : fb.pixels()) {
                if (px != 0) ++nonzero;
            }
            std::cerr << "[rfb] composite: " << nonzero << " of " << fb.pixels().size()
                      << " pixels non-zero, " << int(fb.pixelFormat().bitsPerPixel) << "bpp\n";
        }
        const std::vector<unsigned char> rgb = toRgb(fb);
        if (!stbi_write_png(out.c_str(), fb.width(), fb.height(), 3, rgb.data(), fb.width() * 3)) {
            std::cerr << "ERROR: failed to write " << out << "\n";
            return 1;
        }
        std::cout << "Wrote " << out << " (" << fb.width() << "x" << fb.height() << ", "
                  << client.updateCount() << " update(s))\n";

        client.disconnect();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}
