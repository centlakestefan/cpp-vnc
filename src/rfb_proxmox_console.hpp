#pragma once

// Proxmox VE console access.
//
// Proxmox's web console (noVNC) is RFB tunnelled over a TLS WebSocket on
// port 8006, gated by a short-lived ticket from the REST API - the same
// shape as VMware WebMKS (see rfb_vmware_console.hpp). This module does the
// API work and returns everything rfb::Client needs to connect:
//
//   1. authenticate: an API token (preferred; no CSRF token needed) or
//      username/password via POST /api2/json/access/ticket
//   2. POST /api2/json/nodes/{node}/{qemu|lxc}/{vmid}/vncproxy with
//      websocket=1, which yields a VNC port and a one-shot ticket
//   3. connect to
//      wss://{host}:8006/api2/json/nodes/{node}/{type}/{vmid}/vncwebsocket
//          ?port={port}&vncticket={ticket}
//      with the auth cookie / Authorization header on the upgrade request
//
// Written against the documented API before a server was available to test
// against; see the notes on ConsoleTicket about what still has to be
// confirmed on the wire.

#include <string>
#include <vector>

namespace rfb {
namespace proxmox {

struct Credentials {
    std::string host;              // Proxmox host; HTTPS on `port` is assumed
    int         port = 8006;

    // Either an API token ("user@realm!tokenid=uuid", the full value that
    // goes after "PVEAPIToken=") ...
    std::string apiToken;
    // ... or a user and password. The token wins when both are set.
    std::string username;          // e.g. "root@pam"
    std::string password;

    bool        insecure = false;  // skip TLS certificate verification
    std::string caFile;            // PEM to trust in addition to the system
                                   // store - e.g. the node's pve-root-ca.pem
    bool        verbose  = false;  // log each API step (never credentials)
};

// A VM on a node. `lxc` selects the container API paths instead of qemu.
struct VmRef {
    std::string node;
    int         vmid = 0;
    bool        lxc  = false;
};

// Everything needed to open the console.
//
// The RFB-layer password: Proxmox's noVNC authenticates with standard VNC
// Authentication using the vncproxy ticket as the password. VNC auth only
// uses the first eight characters of the password, and the ticket is far
// longer, so this relies on both ends truncating identically. Believed to
// work (it is what noVNC does) but NOT YET CONFIRMED against a real node;
// if authentication fails, that is the first thing to look at.
struct ConsoleTicket {
    std::string host;
    int         port = 8006;       // HTTPS/WebSocket port, not the VNC port
    VmRef       vm;
    int         vncPort = 0;       // from vncproxy, goes into the URL
    std::string ticket;            // from vncproxy: URL query + RFB password

    // wss://host:port/api2/json/nodes/{node}/{qemu|lxc}/{vmid}/vncwebsocket?port=..&vncticket=..
    std::string websocketUrl() const;

    // The header lines the WebSocket upgrade must carry: the PVEAuthCookie
    // (password login) or the Authorization header (API token). Pass to
    // Client::setExtraHeaders().
    std::vector<std::string> upgradeHeaders() const;

    // What to pass as the password to Client::connect(): the vncproxy ticket.
    const std::string& rfbPassword() const { return ticket; }

private:
    friend ConsoleTicket acquireConsoleTicket(const Credentials&, const VmRef&);
    std::vector<std::string> m_headers;
};

// Authenticates and requests a VNC proxy ticket for `vm`. The ticket is
// single-use and expires quickly; connect immediately.
// Throws std::runtime_error naming the step that failed.
ConsoleTicket acquireConsoleTicket(const Credentials& credentials, const VmRef& vm);

// Node names in the cluster (GET /api2/json/nodes), so a caller with a single
// node does not have to know its name.
std::vector<std::string> listNodes(const Credentials& credentials);

// Finds a VM by name across all nodes. Throws if none or more than one match.
VmRef findVm(const Credentials& credentials, const std::string& name);

}  // namespace proxmox
}  // namespace rfb
