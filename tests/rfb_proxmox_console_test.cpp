// Proxmox console helper: what can be checked without a server. The API
// round trips are exercised by vnc-smoketest --proxmox against a real node.

#include "rfb_proxmox_console.hpp"

#include <gtest/gtest.h>

using namespace rfb::proxmox;

TEST(ProxmoxConsoleTest, WebsocketUrlForQemu) {
    ConsoleTicket t;
    t.host = "pve.example";
    t.port = 8006;
    t.vm.node = "pve";
    t.vm.vmid = 100;
    t.vncPort = 5900;
    t.ticket = "PVEVNC:68A9:ABCD/xyz=";
    EXPECT_EQ(t.websocketUrl(),
              "wss://pve.example:8006/api2/json/nodes/pve/qemu/100/vncwebsocket"
              "?port=5900&vncticket=PVEVNC%3A68A9%3AABCD%2Fxyz%3D");
    EXPECT_EQ(t.rfbPassword(), "PVEVNC:68A9:ABCD/xyz=");
}

TEST(ProxmoxConsoleTest, WebsocketUrlForLxc) {
    ConsoleTicket t;
    t.host = "10.0.0.5";
    t.vm.node = "node one";  // encoded, not pasted
    t.vm.vmid = 200;
    t.vm.lxc = true;
    t.vncPort = 5901;
    t.ticket = "x";
    EXPECT_EQ(t.websocketUrl(),
              "wss://10.0.0.5:8006/api2/json/nodes/node%20one/lxc/200/vncwebsocket?port=5901&vncticket=x");
}

TEST(ProxmoxConsoleTest, RejectsBadConfigBeforeTalkingToAnyone) {
    Credentials c;  // no host
    VmRef vm{"pve", 100, false};
    EXPECT_THROW(acquireConsoleTicket(c, vm), std::runtime_error);

    c.host = "pve.example";  // host but no credentials
    EXPECT_THROW(acquireConsoleTicket(c, vm), std::runtime_error);

    c.apiToken = "root@pam!t=1";
    EXPECT_THROW(acquireConsoleTicket(c, VmRef{"", 100, false}), std::runtime_error);  // no node
    EXPECT_THROW(acquireConsoleTicket(c, VmRef{"pve", 0, false}), std::runtime_error);  // no vmid
    EXPECT_THROW(findVm(c, ""), std::runtime_error);
}
