#include "zk_diag.h"

#include <stdio.h>
#include <string.h>

int zk_diag_ifname_ok(const char *s)
{
    size_t n = 0;
    if (!s || s[0] == 0 || s[0] == '.' || s[0] == '-') {
        return 0;
    }
    for (; s[n]; n++) {
        char c = s[n];
        int ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
                 c == '_' || c == '-';
        if (!ok || n >= 15) {
            return 0;
        }
    }
    return 1;
}

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

static const char *skip_ws(const char *s)
{
    while (s && is_space(*s)) {
        s++;
    }
    return s;
}

static int token_is(const char *s, const char *word)
{
    size_t n = strlen(word);
    char c;
    if (strncmp(s, word, n) != 0) {
        return 0;
    }
    c = s[n];
    return c == 0 || is_space(c);
}

static int parse_oper(const char *s, int *up)
{
    if (!s) {
        return 0;
    }
    s = skip_ws(s);
    if (!s || !s[0]) {
        return 0;
    }
    if (token_is(s, "up")) {
        *up = 1;
        return 1;
    }
    if (token_is(s, "down") || token_is(s, "lowerlayerdown")) {
        *up = 0;
        return 1;
    }
    *up = -1;
    return 1;
}

static int parse_signal(const char *s, int *dbm)
{
    const char *p = s;
    while (p && (p = strstr(p, "signal:")) != NULL) {
        int sign = 1;
        int v = 0;
        int digits = 0;
        p += 7;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '-') {
            sign = -1;
            p++;
        } else if (*p == '+') {
            p++;
        }
        while (*p >= '0' && *p <= '9' && digits < 4) {
            v = v * 10 + (*p - '0');
            digits++;
            p++;
        }
        if (digits > 0) {
            *dbm = sign * v;
            return 1;
        }
    }
    return 0;
}

static int norm_unit(const char *u, char *dst, size_t cap)
{
    char a;
    char b;
    const char *out;
    if (!u || !u[0] || !u[1]) {
        return 0;
    }
    a = u[0];
    b = u[1];
    if (a >= 'a' && a <= 'z') {
        a = (char)(a - 'a' + 'A');
    }
    if (b >= 'A' && b <= 'Z') {
        b = (char)(b - 'A' + 'a');
    }
    if (a == 'M' && b == 'b') {
        out = "Mbit/s";
    } else if (a == 'G' && b == 'b') {
        out = "Gbit/s";
    } else if (a == 'K' && b == 'b') {
        out = "kbit/s";
    } else {
        return 0;
    }
    if (strlen(out) + 1 > cap) {
        return 0;
    }
    memcpy(dst, out, strlen(out) + 1);
    return 1;
}

static int take_rate(const char *s, const char *key, char *dst, size_t cap)
{
    const char *p;
    char num[16];
    char unit[16];
    char norm[16];
    size_t ni = 0;
    size_t ui = 0;
    int dot = 0;
    p = strstr(s, key);
    if (!p) {
        return 0;
    }
    p += strlen(key);
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p < '0' || *p > '9') {
        return 0;
    }
    while ((*p >= '0' && *p <= '9') || (*p == '.' && !dot)) {
        if (*p == '.') {
            dot = 1;
        }
        if (ni + 1 >= sizeof num) {
            return 0;
        }
        num[ni++] = *p++;
    }
    num[ni] = 0;
    if (ni == 0 || num[ni - 1] == '.') {
        return 0;
    }
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    while (*p && !is_space(*p) && ui + 1 < sizeof unit) {
        unit[ui++] = *p++;
    }
    unit[ui] = 0;
    if (!norm_unit(unit, norm, sizeof norm)) {
        return 0;
    }
    {
        int n = snprintf(dst, cap, "%s %s", num, norm);
        if (n < 0 || (size_t)n >= cap) {
            dst[0] = 0;
            return 0;
        }
    }
    return 1;
}

/* 1 copied, 2 loopback skipped, 0 not an address. *end advances on 1 or 2. */
static int take_ipv4(const char *s, char *dst, size_t cap, const char **end)
{
    int oct[4];
    int i;
    const char *p = s;
    for (i = 0; i < 4; i++) {
        int v = 0;
        int digits = 0;
        if (i > 0) {
            if (*p != '.') {
                return 0;
            }
            p++;
        }
        while (*p >= '0' && *p <= '9' && digits < 3) {
            v = v * 10 + (*p - '0');
            digits++;
            p++;
        }
        if (digits == 0 || v > 255) {
            return 0;
        }
        oct[i] = v;
    }
    if (*p >= '0' && *p <= '9') {
        return 0;
    }
    if (end) {
        *end = p;
    }
    if (oct[0] == 127) {
        return 2;
    }
    if (snprintf(dst, cap, "%d.%d.%d.%d", oct[0], oct[1], oct[2], oct[3]) < 0) {
        return 0;
    }
    return 1;
}

static void take_addrs(const char *s, zk_diag_net_t *out)
{
    const char *p = s;
    if (!s) {
        return;
    }
    while ((p = strstr(p, "inet ")) != NULL) {
        const char *end = NULL;
        char ip[ZK_DIAG_ADDR_LEN];
        int rc;
        p += 5;
        /* A cut-off "inet " leaves p on the terminator. Do not step past it. */
        if (*p == 0) {
            break;
        }
        rc = take_ipv4(p, ip, sizeof ip, &end);
        if (rc == 1 && out->n_addr < ZK_DIAG_ADDR_MAX) {
            memcpy(out->addr[out->n_addr], ip, sizeof out->addr[0]);
            out->n_addr++;
        }
        if ((rc == 1 || rc == 2) && end) {
            p = end;
            continue;
        }
        if (*p == 0) {
            break;
        }
        p++;
    }
}

static int route_has_default(const char *s)
{
    const char *p = s;
    if (!s) {
        return 0;
    }
    while (*p) {
        const char *line = p;
        while (*line == ' ' || *line == '\t') {
            line++;
        }
        if (token_is(line, "default")) {
            return 1;
        }
        while (*p && *p != '\n') {
            p++;
        }
        if (*p == '\n') {
            p++;
        }
    }
    return 0;
}

static void clear_radio(zk_diag_net_t *out)
{
    out->has_signal = 0;
    out->signal_dbm = 0;
    out->has_rate = 0;
    out->rate[0] = 0;
}

int zk_diag_parse(const zk_diag_text_t *in, zk_diag_net_t *out)
{
    int saw_oper = 0;
    int up = -1;
    if (!out) {
        return -1;
    }
    memset(out, 0, sizeof *out);
    out->iface_up = -1;
    out->connected = -1;
    if (!in) {
        return 0;
    }
    saw_oper = parse_oper(in->operstate, &up);
    if (saw_oper) {
        out->iface_up = up;
    }
    if (in->iw_link && in->iw_link[0]) {
        if (strstr(in->iw_link, "Not connected")) {
            out->connected = 0;
        } else if (strstr(in->iw_link, "Connected")) {
            out->connected = 1;
        }
        if (parse_signal(in->iw_link, &out->signal_dbm)) {
            out->has_signal = 1;
        }
        if (take_rate(in->iw_link, "tx bitrate:", out->rate, sizeof out->rate) ||
            take_rate(in->iw_link, "rx bitrate:", out->rate, sizeof out->rate)) {
            out->has_rate = 1;
        }
    }
    if (out->iface_up == 0) {
        out->connected = 0;
        clear_radio(out);
    } else if (!saw_oper && out->connected == 1) {
        out->iface_up = 1;
    }
    take_addrs(in->ip_addr, out);
    out->has_route = route_has_default(in->ip_route);
    return 0;
}

/* needle must sit entirely inside [start, end). */
static const char *find_in_line(const char *start, const char *end, const char *needle)
{
    size_t n;
    const char *p;
    if (!start || !end || !needle || end < start) {
        return NULL;
    }
    n = strlen(needle);
    if (n == 0) {
        return NULL;
    }
    for (p = start; (size_t)(end - p) >= n; p++) {
        if (memcmp(p, needle, n) == 0) {
            return p;
        }
    }
    return NULL;
}

int zk_diag_gateway(const char *ip_route, char *dst, size_t cap)
{
    const char *p = ip_route;
    if (dst && cap) {
        dst[0] = 0;
    }
    if (!ip_route || !dst || cap < 8) {
        return 0;
    }
    while (*p) {
        const char *line = p;
        const char *via;
        while (*line == ' ' || *line == '\t') {
            line++;
        }
        {
            const char *nl = line;
            while (*nl && *nl != '\n') {
                nl++;
            }
            /* "via" on a later route must not supply the default gateway. */
            via = find_in_line(line, nl, " via ");
        }
        if (token_is(line, "default") && via != NULL) {
            const char *end = NULL;
            char ip[ZK_DIAG_ADDR_LEN];
            via += 5;
            if (take_ipv4(via, ip, sizeof ip, &end) == 1) {
                memcpy(dst, ip, strlen(ip) + 1);
                return 1;
            }
        }
        while (*p && *p != '\n') {
            p++;
        }
        if (*p == '\n') {
            p++;
        }
    }
    return 0;
}

static void put_s(char *dst, size_t cap, const char *s)
{
    size_t n;
    if (!dst || cap == 0) {
        return;
    }
    if (!s) {
        s = "";
    }
    n = strlen(s);
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(dst, s, n);
    dst[n] = 0;
}

static const char *dash(void)
{
    return "\xE2\x80\x94";
}

void zk_diag_format(const zk_diag_net_t *net, const zk_diag_extra_t *ex, zk_diag_view_t *out)
{
    zk_diag_extra_t none;
    int i;
    size_t used;
    if (!out) {
        return;
    }
    memset(out, 0, sizeof *out);
    if (!ex) {
        memset(&none, 0, sizeof none);
        none.gateway = -1;
        none.lan = -1;
        ex = &none;
    }
    if (!net) {
        put_s(out->wifi, sizeof out->wifi, "Unknown");
    } else if (net->iface_up == 0) {
        put_s(out->wifi, sizeof out->wifi, "Down");
    } else if (net->iface_up == 1 && net->connected == 1) {
        put_s(out->wifi, sizeof out->wifi, "Up, connected");
    } else if (net->iface_up == 1 && net->connected == 0) {
        put_s(out->wifi, sizeof out->wifi, "Up, not connected");
    } else if (net->iface_up == 1) {
        put_s(out->wifi, sizeof out->wifi, "Up");
    } else if (net->connected == 1) {
        put_s(out->wifi, sizeof out->wifi, "Connected");
    } else if (net->connected == 0) {
        put_s(out->wifi, sizeof out->wifi, "Not connected");
    } else {
        put_s(out->wifi, sizeof out->wifi, "Unknown");
    }
    if (net && net->has_signal && net->connected == 1 && net->iface_up != 0) {
        snprintf(out->signal, sizeof out->signal, "%d dBm", net->signal_dbm);
    } else {
        put_s(out->signal, sizeof out->signal, dash());
    }
    if (net && net->has_rate && net->connected == 1 && net->iface_up != 0 && net->rate[0]) {
        put_s(out->rate, sizeof out->rate, net->rate);
    } else {
        put_s(out->rate, sizeof out->rate, dash());
    }
    used = 0;
    out->address[0] = 0;
    if (net) {
        for (i = 0; i < net->n_addr && i < ZK_DIAG_ADDR_MAX; i++) {
            int n = snprintf(out->address + used, sizeof out->address - used, "%s%s", i ? ", " : "", net->addr[i]);
            if (n < 0 || (size_t)n >= sizeof out->address - used) {
                out->address[sizeof out->address - 1] = 0;
                break;
            }
            used += (size_t)n;
        }
    }
    if (!out->address[0]) {
        put_s(out->address, sizeof out->address, "None");
    }
    if (!net || !net->has_route) {
        put_s(out->gateway, sizeof out->gateway, "No route");
    } else if (ex->gateway == 1) {
        put_s(out->gateway, sizeof out->gateway, "Reachable");
    } else {
        put_s(out->gateway, sizeof out->gateway, "Unreachable");
    }
    put_s(out->loopback, sizeof out->loopback, ex->loopback == 1 ? "Answers" : "No answer");
    if (ex->lan < 0) {
        put_s(out->lan, sizeof out->lan, "No address");
    } else {
        put_s(out->lan, sizeof out->lan, ex->lan == 1 ? "Answers" : "No answer");
    }
    put_s(out->last_poll, sizeof out->last_poll, ex->last_poll && ex->last_poll[0] ? ex->last_poll : "None");
    put_s(out->uptime, sizeof out->uptime, ex->uptime && ex->uptime[0] ? ex->uptime : "Unknown");
    put_s(out->kiosk_ver, sizeof out->kiosk_ver, ex->kiosk_ver && ex->kiosk_ver[0] ? ex->kiosk_ver : ZK_KIOSK_VERSION);
    put_s(out->daemon_ver, sizeof out->daemon_ver,
          ex->daemon_ver && ex->daemon_ver[0] ? ex->daemon_ver : "Unknown");
}
