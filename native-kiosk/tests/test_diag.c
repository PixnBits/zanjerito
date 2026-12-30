#include "zk_diag.h"
#include "zk_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int field_has(const zk_diag_net_t *n, const char *needle)
{
    int i;

    if (n->rate[0] && strstr(n->rate, needle)) {
        return 1;
    }
    for (i = 0; i < n->n_addr && i < ZK_DIAG_ADDR_MAX; i++) {
        if (strstr(n->addr[i], needle)) {
            return 1;
        }
    }
    return 0;
}

static int addr_is(const zk_diag_net_t *n, const char *ip)
{
    int i;

    for (i = 0; i < n->n_addr && i < ZK_DIAG_ADDR_MAX; i++) {
        if (strcmp(n->addr[i], ip) == 0) {
            return 1;
        }
    }
    return 0;
}

static void reject_radio(const zk_diag_net_t *n)
{
    int i;

    TCHECK(!field_has(n, "DocNet"), "ssid stored");
    TCHECK(!field_has(n, "02:00:00:00:00:01"), "hardware address stored");
    TCHECK(!addr_is(n, "192.0.2.1"), "gateway stored");
    TCHECK(!addr_is(n, "198.51.100.1"), "gateway stored");
    TCHECK(!addr_is(n, "203.0.113.1"), "gateway stored");
    TCHECK(strcmp(n->rate, "192.0.2.1") != 0, "gateway in rate");
    for (i = 0; i < n->n_addr && i < ZK_DIAG_ADDR_MAX; i++) {
        TCHECK(!strstr(n->addr[i], ":"), "hardware address in %s", n->addr[i]);
    }
    TCHECK(n->n_addr >= 0 && n->n_addr <= ZK_DIAG_ADDR_MAX, "n_addr %d", n->n_addr);
}

static void test_null(void)
{
    zk_diag_text_t in;

    printf("case null\n");
    memset(&in, 0, sizeof in);
    TEQ_I(zk_diag_parse(NULL, NULL), -1);
    TEQ_I(zk_diag_parse(&in, NULL), -1);
}

static void test_connected(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    const char *iw =
        "Connected to 02:00:00:00:00:01 (on wlan9)\n"
        "\tSSID: DocNet\n"
        "\tBSSID: 02:00:00:00:00:01\n"
        "\tfreq: 2437\n"
        "\tsignal: -42 dBm\n"
        "\trx bitrate: 54.0 MBit/s\n"
        "\ttx bitrate: 72.2 MBit/s VHT-MCS 7\n";
    const char *addr =
        "1: lo    inet 127.0.0.1/8 scope host lo\n"
        "2: wlan9    inet 192.0.2.10/24 brd 192.0.2.255 scope global wlan9\n";
    const char *route =
        "default via 192.0.2.1 dev wlan9 proto dhcp src 192.0.2.10 metric 600\n"
        "192.0.2.0/24 dev wlan9 proto kernel scope link src 192.0.2.10\n";

    printf("case connected\n");
    memset(&in, 0, sizeof in);
    in.operstate = "up\n";
    in.iw_link = iw;
    in.ip_addr = addr;
    in.ip_route = route;
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, 1);
    TEQ_I(n.connected, 1);
    TEQ_I(n.has_signal, 1);
    TEQ_I(n.signal_dbm, -42);
    TEQ_I(n.has_rate, 1);
    TEQ_S(n.rate, "72.2 Mbit/s");
    TEQ_I(n.n_addr, 1);
    TEQ_S(n.addr[0], "192.0.2.10");
    TEQ_I(n.has_route, 1);
    reject_radio(&n);
}

static void test_disconnected(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    const char *iw = "Not connected.\n";
    const char *addr =
        "2: wlan9    inet 198.51.100.20/24 brd 198.51.100.255 scope global wlan9\n";
    const char *route =
        "198.51.100.0/24 dev wlan9 proto kernel scope link src 198.51.100.20\n";

    printf("case disconnected\n");
    memset(&in, 0, sizeof in);
    in.operstate = "up";
    in.iw_link = iw;
    in.ip_addr = addr;
    in.ip_route = route;
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, 1);
    TEQ_I(n.connected, 0);
    TEQ_I(n.has_signal, 0);
    TEQ_I(n.has_rate, 0);
    TEQ_S(n.rate, "");
    TEQ_I(n.n_addr, 1);
    TEQ_S(n.addr[0], "198.51.100.20");
    TEQ_I(n.has_route, 0);
    reject_radio(&n);
}

static void test_iface_down(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    const char *iw =
        "Connected to 02:00:00:00:00:01 (on wlan9)\n"
        "\tSSID: DocNet\n"
        "\tsignal: -5 dBm\n"
        "\ttx bitrate: 6.0 MBit/s\n";
    const char *addr = "    inet 203.0.113.8/24 brd 203.0.113.255 scope global wlan9\n";

    printf("case interface down\n");
    memset(&in, 0, sizeof in);
    in.operstate = "down\n";
    in.iw_link = iw;
    in.ip_addr = addr;
    in.ip_route = "default via 203.0.113.1 dev wlan9\n";
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, 0);
    TEQ_I(n.connected, 0);
    TEQ_I(n.has_signal, 0);
    TEQ_I(n.has_rate, 0);
    TEQ_I(n.n_addr, 1);
    TEQ_S(n.addr[0], "203.0.113.8");
    TEQ_I(n.has_route, 1);
    reject_radio(&n);

    printf("case lowerlayerdown\n");
    in.operstate = "lowerlayerdown";
    in.iw_link = "Not connected.\n";
    in.ip_addr = NULL;
    in.ip_route = NULL;
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, 0);
    TEQ_I(n.connected, 0);
    TEQ_I(n.n_addr, 0);
    TEQ_I(n.has_route, 0);
}

static void test_no_address(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    const char *iw =
        "Connected\n"
        "\tsignal: -40 dBm\n"
        "\ttx bitrate: 24 MBit/s\n";
    const char *addr =
        "1: lo    inet 127.0.0.1/8 scope host lo\n"
        "    inet 127.0.0.53/8 scope host lo\n"
        "    inet6 fe80::1/64 scope link\n";

    printf("case no address\n");
    memset(&in, 0, sizeof in);
    in.operstate = NULL;
    in.iw_link = iw;
    in.ip_addr = addr;
    in.ip_route = "default via 192.0.2.1 dev wlan9\n";
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, 1);
    TEQ_I(n.connected, 1);
    TEQ_I(n.has_signal, 1);
    TEQ_I(n.signal_dbm, -40);
    TEQ_I(n.has_rate, 1);
    TEQ_S(n.rate, "24 Mbit/s");
    TEQ_I(n.n_addr, 0);
    TEQ_I(n.has_route, 1);
    reject_radio(&n);
}

static void test_multiple(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    const char *addr =
        "2: wlan9: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500 state UP\n"
        "    inet 192.0.2.10/24 brd 192.0.2.255 scope global wlan9\n"
        "       valid_lft 80000sec preferred_lft 80000sec\n"
        "    inet 198.51.100.20/24 brd 198.51.100.255 scope global secondary wlan9\n"
        "3: eth9: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500 state UP\n"
        "    inet 203.0.113.8/24 brd 203.0.113.255 scope global eth9\n"
        "    inet 192.0.2.50/32 scope global eth9\n"
        "    inet 198.51.100.77/24 scope global eth9\n"
        "1: lo    inet 127.0.0.1/8 scope host lo\n";

    printf("case multiple addresses\n");
    memset(&in, 0, sizeof in);
    in.operstate = "unknown";
    in.iw_link = "Not connected.\n";
    in.ip_addr = addr;
    in.ip_route = "\tdefault via 198.51.100.1 dev eth9\n";
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.iface_up, -1);
    TEQ_I(n.connected, 0);
    TEQ_I(n.n_addr, 4);
    TEQ_S(n.addr[0], "192.0.2.10");
    TEQ_S(n.addr[1], "198.51.100.20");
    TEQ_S(n.addr[2], "203.0.113.8");
    TEQ_S(n.addr[3], "192.0.2.50");
    TCHECK(!field_has(&n, "198.51.100.77"), "fifth address kept");
    TEQ_I(n.has_route, 1);
    reject_radio(&n);
}

static int view_has(const zk_diag_view_t *v, const char *s)
{
    if (!v || !s) {
        return 0;
    }
    return (v->wifi[0] && strstr(v->wifi, s)) || (v->signal[0] && strstr(v->signal, s)) ||
           (v->rate[0] && strstr(v->rate, s)) || (v->address[0] && strstr(v->address, s)) ||
           (v->gateway[0] && strstr(v->gateway, s)) || (v->loopback[0] && strstr(v->loopback, s)) ||
           (v->lan[0] && strstr(v->lan, s)) || (v->last_poll[0] && strstr(v->last_poll, s)) ||
           (v->uptime[0] && strstr(v->uptime, s)) || (v->kiosk_ver[0] && strstr(v->kiosk_ver, s)) ||
           (v->daemon_ver[0] && strstr(v->daemon_ver, s));
}

static void test_format(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    zk_diag_extra_t ex;
    zk_diag_view_t v;
    char gw[32];
    const char *iw = "Connected to 02:00:00:00:00:01 (on wlan0)\n"
                     "\tSSID: DocNet\n"
                     "\tsignal: -42 dBm\n"
                     "\trx bitrate: 54.0 MBit/s\n"
                     "\ttx bitrate: 72.2 MBit/s VHT-MCS 7\n";
    const char *addr = "1: lo inet 127.0.0.1/8\n2: wlan0 inet 192.0.2.10/24\n";
    const char *route = "default via 192.0.2.1 dev wlan0\n192.0.2.0/24 dev wlan0\n";

    printf("case format\n");
    memset(&in, 0, sizeof in);
    in.operstate = "up\n";
    in.iw_link = iw;
    in.ip_addr = addr;
    in.ip_route = route;
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(zk_diag_gateway(route, gw, sizeof gw), 1);
    TEQ_S(gw, "192.0.2.1");
    TCHECK(!addr_is(&n, "192.0.2.1"), "format kept the gateway");
    memset(&ex, 0, sizeof ex);
    ex.gateway = 1;
    ex.loopback = 1;
    ex.lan = 1;
    ex.last_poll = "3:04 PM";
    ex.uptime = "1d 2h";
    ex.kiosk_ver = "dev";
    ex.daemon_ver = "dev";
    zk_diag_format(&n, &ex, &v);
    TEQ_S(v.wifi, "Up, connected");
    TEQ_S(v.signal, "-42 dBm");
    TEQ_S(v.rate, "72.2 Mbit/s");
    TEQ_S(v.address, "192.0.2.10");
    TEQ_S(v.gateway, "Reachable");
    TEQ_S(v.loopback, "Answers");
    TEQ_S(v.lan, "Answers");
    TCHECK(strstr(v.gateway, ".") == NULL, "gateway field has an address");
    TCHECK(!view_has(&v, "DocNet"), "ssid in the view");
    TCHECK(!view_has(&v, "02:00:00:00:00:01"), "hardware address in the view");

    in.operstate = "down\n";
    in.ip_addr = "inet 203.0.113.8/24\n";
    in.ip_route = "default via 203.0.113.1 dev eth0\n";
    TEQ_I(zk_diag_parse(&in, &n), 0);
    ex.gateway = 0;
    ex.loopback = 0;
    ex.lan = 0;
    zk_diag_format(&n, &ex, &v);
    TEQ_S(v.wifi, "Down");
    TEQ_S(v.signal, "\xE2\x80\x94");
    TEQ_S(v.rate, "\xE2\x80\x94");
    TEQ_S(v.address, "203.0.113.8");
    TEQ_S(v.gateway, "Unreachable");
    TEQ_S(v.lan, "No answer");

    in.operstate = "up\n";
    in.iw_link = "Not connected.\n";
    in.ip_addr = NULL;
    in.ip_route = "192.0.2.0/24 dev eth0\n";
    TEQ_I(zk_diag_parse(&in, &n), 0);
    ex.lan = -1;
    zk_diag_format(&n, &ex, &v);
    TEQ_S(v.wifi, "Up, not connected");
    TEQ_S(v.address, "None");
    TEQ_S(v.gateway, "No route");
    TEQ_S(v.lan, "No address");
}

/* Heap copy sized to the text plus its NUL, so a step past the end is visible. */
static void parse_addr_heap(const char *text, zk_diag_net_t *n)
{
    zk_diag_text_t in;
    size_t len;
    char *buf;

    len = strlen(text);
    buf = malloc(len + 1);
    TCHECK(buf != NULL, "alloc");
    if (!buf) {
        return;
    }
    memcpy(buf, text, len + 1);
    memset(&in, 0, sizeof in);
    in.ip_addr = buf;
    TEQ_I(zk_diag_parse(&in, n), 0);
    free(buf);
}

static void test_ifname(void)
{
    printf("case ifname\n");
    TEQ_I(zk_diag_ifname_ok("wlan0"), 1);
    TEQ_I(zk_diag_ifname_ok("eth0"), 1);
    TEQ_I(zk_diag_ifname_ok("wlan-0"), 1);
    TEQ_I(zk_diag_ifname_ok("-wlan0"), 0);
    TEQ_I(zk_diag_ifname_ok("--help"), 0);
    TEQ_I(zk_diag_ifname_ok(".hidden"), 0);
    TEQ_I(zk_diag_ifname_ok(""), 0);
    TEQ_I(zk_diag_ifname_ok(NULL), 0);
    TEQ_I(zk_diag_ifname_ok("wlan0wlan0wlan0"), 1);
    TEQ_I(zk_diag_ifname_ok("wlan0wlan0wlan0x"), 0);
}

static void test_gateway_line(void)
{
    zk_diag_text_t in;
    zk_diag_net_t n;
    char gw[32];
    const char *later = "default dev eth0\n198.51.100.0/24 via 198.51.100.9 dev eth0\n";
    const char *own = "default via 192.0.2.1 dev eth0\n198.51.100.0/24 via 198.51.100.9 dev eth0\n";

    printf("case gateway line\n");
    gw[0] = 'x';
    TEQ_I(zk_diag_gateway(later, gw, sizeof gw), 0);
    TEQ_S(gw, "");
    memset(&in, 0, sizeof in);
    in.ip_route = later;
    TEQ_I(zk_diag_parse(&in, &n), 0);
    TEQ_I(n.has_route, 1);
    TEQ_I(zk_diag_gateway(own, gw, sizeof gw), 1);
    TEQ_S(gw, "192.0.2.1");
}

static void test_addr_ends(void)
{
    zk_diag_net_t n;

    printf("case truncated inet\n");
    parse_addr_heap("2: wlan0    inet ", &n);
    TEQ_I(n.n_addr, 0);
    parse_addr_heap("2: wlan0    inet", &n);
    TEQ_I(n.n_addr, 0);
    parse_addr_heap("2: wlan0    inet6 ", &n);
    TEQ_I(n.n_addr, 0);
    parse_addr_heap("2: wlan0    inet6", &n);
    TEQ_I(n.n_addr, 0);
    parse_addr_heap("2: wlan0    inet 192.0.2.10/24 inet ", &n);
    TEQ_I(n.n_addr, 1);
    if (n.n_addr == 1) {
        TEQ_S(n.addr[0], "192.0.2.10");
    }
}

int main(void)
{
    test_null();
    test_connected();
    test_disconnected();
    test_iface_down();
    test_no_address();
    test_multiple();
    test_format();
    test_ifname();
    test_gateway_line();
    test_addr_ends();
    return zk_test_report("diag");
}
