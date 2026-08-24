#include "rfb_proxmox_console.hpp"

#include <cstdio>
#include <memory>
#include <sstream>
#include <stdexcept>

#include <httplib.h>
#include <nlohmann/json.hpp>

namespace rfb {
namespace proxmox {
namespace {

constexpr int kTimeoutSeconds = 15;

void logStep(bool verbose, const std::string& message) {
    if (verbose) std::fprintf(stderr, "[proxmox] %s\n", message.c_str());
}

[[noreturn]] void fail(const std::string& step, const std::string& detail) {
    throw std::runtime_error("proxmox: " + step + ": " + detail);
}

// Percent-encodes everything outside the RFC 3986 unreserved set. Proxmox
// tickets contain ':' and '=' and go into both a query string and a cookie.
std::string urlEncode(const std::string& value) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    out.reserve(value.size() * 3);
    for (unsigned char c : value) {
        const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                                c == '.' || c == '~';
        if (unreserved) {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 0x0F]);
        }
    }
    return out;
}

std::string describe(const httplib::Result& res) {
    if (!res) return httplib::to_string(res.error());
    std::string body = res->body.substr(0, 300);
    for (char& c : body) {
        if (static_cast<unsigned char>(c) < 0x20) c = ' ';
    }
    return "HTTP " + std::to_string(res->status) + (body.empty() ? "" : " " + body);
}

// An authenticated API session: the HTTP client plus whatever headers every
// request (and the later WebSocket upgrade) must carry.
struct Session {
    std::unique_ptr<httplib::SSLClient> client;
    httplib::Headers headers;              // for API calls
    std::vector<std::string> upgradeHeaders;  // for the WebSocket handshake
};

Session open(const Credentials& c) {
    if (c.host.empty()) fail("config", "host is empty");
    if (c.apiToken.empty() && (c.username.empty() || c.password.empty())) {
        fail("config", "set apiToken, or username and password");
    }

    Session s;
    s.client = std::make_unique<httplib::SSLClient>(c.host, c.port);
    s.client->set_connection_timeout(kTimeoutSeconds, 0);
    s.client->set_read_timeout(kTimeoutSeconds, 0);
    s.client->set_write_timeout(kTimeoutSeconds, 0);
    if (c.insecure) {
        s.client->enable_server_certificate_verification(false);
    } else if (!c.caFile.empty()) {
        s.client->set_ca_cert_path(c.caFile);
    }

    if (!c.apiToken.empty()) {
        // Token auth: one header, no ticket, no CSRF token. The same header
        // is what the WebSocket upgrade needs.
        const std::string auth = "PVEAPIToken=" + c.apiToken;
        s.headers.emplace("Authorization", auth);
        s.upgradeHeaders.push_back("Authorization: " + auth);
        logStep(c.verbose, "using API token for " + c.host);
        return s;
    }

    // The API wants "user@realm". A bare name almost always means PAM, and
    // sending it without the realm fails with an unexplained 401.
    std::string username = c.username;
    if (username.find('@') == std::string::npos) {
        username += "@pam";
    }
    logStep(c.verbose, "logging in to " + c.host + " as " + username);
    const httplib::Params form = {{"username", username}, {"password", c.password}};
    auto res = s.client->Post("/api2/json/access/ticket", form);
    if (!res || res->status != 200) fail("login", describe(res));

    std::string ticket, csrf;
    try {
        const auto json = nlohmann::json::parse(res->body);
        ticket = json.at("data").at("ticket").get<std::string>();
        csrf = json.at("data").at("CSRFPreventionToken").get<std::string>();
    } catch (const nlohmann::json::exception& e) {
        fail("login", std::string("bad JSON: ") + e.what());
    }

    // The cookie value is URL-encoded the way a browser sends it; the server
    // unescapes cookie values.
    const std::string cookie = "PVEAuthCookie=" + urlEncode(ticket);
    s.headers.emplace("Cookie", cookie);
    s.headers.emplace("CSRFPreventionToken", csrf);
    s.upgradeHeaders.push_back("Cookie: " + cookie);
    return s;
}

std::string vmPath(const VmRef& vm) {
    return "/api2/json/nodes/" + urlEncode(vm.node) + (vm.lxc ? "/lxc/" : "/qemu/") +
           std::to_string(vm.vmid);
}

nlohmann::json getData(Session& s, const std::string& path, const std::string& step) {
    auto res = s.client->Get(path, s.headers);
    if (!res || res->status != 200) fail(step, describe(res));
    try {
        return nlohmann::json::parse(res->body).at("data");
    } catch (const nlohmann::json::exception& e) {
        fail(step, std::string("bad JSON: ") + e.what());
    }
}

}  // namespace

std::string ConsoleTicket::websocketUrl() const {
    std::ostringstream url;
    url << "wss://" << host << ":" << port << vmPath(vm) << "/vncwebsocket?port=" << vncPort
        << "&vncticket=" << urlEncode(ticket);
    return url.str();
}

std::vector<std::string> ConsoleTicket::upgradeHeaders() const {
    return m_headers;
}

ConsoleTicket acquireConsoleTicket(const Credentials& credentials, const VmRef& vm) {
    if (vm.node.empty()) fail("config", "node is empty (see listNodes / findVm)");
    if (vm.vmid <= 0) fail("config", "vmid must be positive");

    Session s = open(credentials);

    logStep(credentials.verbose, "requesting vncproxy for " + vmPath(vm));
    const httplib::Params form = {{"websocket", "1"}};
    auto res = s.client->Post(vmPath(vm) + "/vncproxy", s.headers, form);
    if (!res || res->status != 200) fail("vncproxy", describe(res));

    ConsoleTicket t;
    t.host = credentials.host;
    t.port = credentials.port;
    t.vm = vm;
    t.m_headers = s.upgradeHeaders;
    try {
        const auto data = nlohmann::json::parse(res->body).at("data");
        t.ticket = data.at("ticket").get<std::string>();
        // `port` arrives as a string on some versions and a number on others.
        const auto& port = data.at("port");
        t.vncPort = port.is_string() ? std::stoi(port.get<std::string>()) : port.get<int>();
    } catch (const std::exception& e) {
        fail("vncproxy", std::string("unexpected response: ") + e.what());
    }
    if (t.ticket.empty() || t.vncPort <= 0) fail("vncproxy", "response lacks ticket/port");

    // The ticket is a bearer credential: log where, never what.
    logStep(credentials.verbose, "console on VNC port " + std::to_string(t.vncPort));
    return t;
}

std::vector<std::string> listNodes(const Credentials& credentials) {
    Session s = open(credentials);
    const auto data = getData(s, "/api2/json/nodes", "list nodes");
    std::vector<std::string> nodes;
    for (const auto& n : data) {
        if (n.contains("node")) nodes.push_back(n["node"].get<std::string>());
    }
    return nodes;
}

VmRef findVm(const Credentials& credentials, const std::string& name) {
    if (name.empty()) fail("config", "VM name is empty");
    Session s = open(credentials);

    // /cluster/resources lists every guest on every node in one call, with
    // its type, which is exactly what a name lookup needs.
    const auto data = getData(s, "/api2/json/cluster/resources?type=vm", "find VM");
    VmRef found;
    int matches = 0;
    for (const auto& r : data) {
        if (!r.contains("name") || r["name"].get<std::string>() != name) continue;
        found.node = r.value("node", "");
        found.vmid = r.value("vmid", 0);
        found.lxc = r.value("type", "") == "lxc";
        ++matches;
    }
    if (matches == 0) fail("find VM", "no guest named '" + name + "'");
    if (matches > 1) fail("find VM", "name '" + name + "' matched " + std::to_string(matches) + " guests; use node/vmid");
    return found;
}

}  // namespace proxmox
}  // namespace rfb
