#define _GNU_SOURCE
#include "zk_diag.h"

#include "zk_copy.h"
#include "zk_http.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Probes run on this thread. The UI thread only copies the finished view.
 * Nothing here is printed: command output contains addresses. */

extern char **environ;

enum {
    BASE_MAX = 128,
    CAPTURE_MAX = 8192,
    CMD_MS = 800,
    PROBE_MS = 400,
    INTERVAL_MS = 5000,
    SLICE_MS = 100
};

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_th;
static int g_alive;
static atomic_int g_halt;
static atomic_int g_child;
static zk_diag_view_t g_view;
static int g_ready;
static char g_poll[32];
static char g_daemon[32];
static char g_base[BASE_MAX];

static int halted(void)
{
    return atomic_load(&g_halt) != 0;
}

static int64_t mono_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void copy_cap(char *dst, size_t cap, const char *src)
{
    size_t n;
    if (!dst || cap == 0) {
        return;
    }
    if (!src) {
        src = "";
    }
    n = strlen(src);
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(dst, src, n);
    dst[n] = 0;
}

/* A leading '-' would be a tool flag. The checker rejects it. */
static int ifname_ok(const char *s)
{
    return zk_diag_ifname_ok(s);
}

static int ipv4_literal(const char *s)
{
    int i;
    if (!s || !s[0]) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        int val = 0;
        int oct = 0;
        if (*s < '0' || *s > '9') {
            return 0;
        }
        while (*s >= '0' && *s <= '9') {
            val = val * 10 + (*s - '0');
            oct++;
            if (val > 255 || oct > 3) {
                return 0;
            }
            s++;
        }
        if (i < 3) {
            if (*s != '.') {
                return 0;
            }
            s++;
        }
    }
    return *s == 0;
}

static int read_small(const char *path, char *dst, size_t cap)
{
    int fd;
    ssize_t n;
    if (!dst || cap == 0) {
        return -1;
    }
    dst[0] = 0;
    fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return -1;
    }
    n = read(fd, dst, cap - 1);
    close(fd);
    if (n < 0) {
        dst[0] = 0;
        return -1;
    }
    dst[n] = 0;
    return 0;
}

/* Copy a validated name so the path snprintf is bounded for -Wformat-truncation. */
static int copy_ifname(char *dst, size_t cap, const char *ifname)
{
    size_t n;
    if (!dst || cap < 2 || !ifname_ok(ifname)) {
        return 0;
    }
    n = strlen(ifname);
    if (n >= cap) {
        return 0;
    }
    memcpy(dst, ifname, n + 1);
    return 1;
}

static int oper_is_up(const char *ifname)
{
    char name[16];
    char path[64];
    char buf[32];
    const char *p;
    if (!copy_ifname(name, sizeof name, ifname)) {
        return 0;
    }
    snprintf(path, sizeof path, "/sys/class/net/%s/operstate", name);
    if (read_small(path, buf, sizeof buf) != 0) {
        return 0;
    }
    p = buf;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    return strncmp(p, "up", 2) == 0 && (p[2] == '\n' || p[2] == '\0' || p[2] == ' ' || p[2] == '\t');
}

static int is_wifi(const char *ifname)
{
    char name[16];
    char path[64];
    if (!copy_ifname(name, sizeof name, ifname)) {
        return 0;
    }
    snprintf(path, sizeof path, "/sys/class/net/%s/phy80211", name);
    if (access(path, F_OK) == 0) {
        return 1;
    }
    snprintf(path, sizeof path, "/sys/class/net/%s/wireless", name);
    return access(path, F_OK) == 0;
}

/* Prefer an interface whose operstate is up. The name is not stored in the view. */
static int pick_wifi(char *dst, size_t cap)
{
    DIR *d;
    struct dirent *de;
    char best[16];
    int have = 0;
    int best_up = 0;
    if (!dst || cap < 2) {
        return 0;
    }
    dst[0] = 0;
    d = opendir("/sys/class/net");
    if (!d) {
        return 0;
    }
    while ((de = readdir(d)) != NULL) {
        int up;
        if (!ifname_ok(de->d_name) || !is_wifi(de->d_name)) {
            continue;
        }
        up = oper_is_up(de->d_name);
        if (!have || (up && !best_up)) {
            copy_cap(best, sizeof best, de->d_name);
            have = 1;
            best_up = up;
            if (up) {
                break;
            }
        }
    }
    closedir(d);
    if (!have) {
        return 0;
    }
    copy_cap(dst, cap, best);
    return 1;
}

/* Drain and wait. Returns the child exit code, 127 when the program is missing,
 * or -1 on a timeout, a halt, or a signal. out may be NULL. */
static int run_capture(const char *file, char *const argv[], char *out, size_t cap, int timeout_ms)
{
    int pfd[2] = {-1, -1};
    int devnull = -1;
    posix_spawn_file_actions_t fa;
    pid_t pid = 0;
    int spawned = 0;
    size_t n = 0;
    int status = 0;
    int64_t t0;
    int rc;

    if (out && cap) {
        out[0] = 0;
    }
    if (!file || !file[0] || !argv || !argv[0] || halted()) {
        return -1;
    }
    if (pipe2(pfd, O_CLOEXEC) != 0) {
        return 127;
    }
    devnull = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (devnull < 0) {
        close(pfd[0]);
        close(pfd[1]);
        return 127;
    }
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, devnull, STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&fa, pfd[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&fa, devnull, STDERR_FILENO);
    posix_spawn_file_actions_addclose(&fa, pfd[0]);
    posix_spawn_file_actions_addclose(&fa, pfd[1]);
    if (devnull > 2) {
        posix_spawn_file_actions_addclose(&fa, devnull);
    }
    rc = posix_spawn(&pid, file, &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    close(pfd[1]);
    pfd[1] = -1;
    close(devnull);
    if (rc != 0) {
        close(pfd[0]);
        return 127;
    }
    spawned = 1;
    atomic_store(&g_child, (int)pid);
    fcntl(pfd[0], F_SETFL, O_NONBLOCK);
    t0 = mono_ms();
    for (;;) {
        struct pollfd p;
        int left;
        int pr;
        char tmp[512];
        ssize_t got;
        if (halted() || (out && cap > 1 && n + 1 >= cap)) {
            break;
        }
        left = timeout_ms - (int)(mono_ms() - t0);
        if (left <= 0) {
            break;
        }
        p.fd = pfd[0];
        p.events = POLLIN;
        pr = poll(&p, 1, left > 50 ? 50 : left);
        if (pr > 0 && (p.revents & (POLLIN | POLLHUP | POLLERR))) {
            got = read(pfd[0], tmp, sizeof tmp);
            if (got > 0) {
                if (out && cap > 1 && n + 1 < cap) {
                    size_t room = cap - 1 - n;
                    if ((size_t)got > room) {
                        got = (ssize_t)room;
                    }
                    if (got > 0) {
                        memcpy(out + n, tmp, (size_t)got);
                        n += (size_t)got;
                        out[n] = 0;
                    }
                }
                continue;
            }
            if (got == 0) {
                break;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            break;
        }
        if (pr < 0 && errno == EINTR) {
            continue;
        }
        {
            int st = 0;
            pid_t w = waitpid(pid, &st, WNOHANG);
            if (w == pid) {
                status = st;
                spawned = 0;
                atomic_store(&g_child, 0);
                for (;;) {
                    got = read(pfd[0], tmp, sizeof tmp);
                    if (got <= 0) {
                        break;
                    }
                    if (out && cap > 1 && n + 1 < cap) {
                        size_t room = cap - 1 - n;
                        if ((size_t)got > room) {
                            got = (ssize_t)room;
                        }
                        memcpy(out + n, tmp, (size_t)got);
                        n += (size_t)got;
                        out[n] = 0;
                    }
                }
                close(pfd[0]);
                if (halted()) {
                    return -1;
                }
                if (WIFEXITED(status)) {
                    return WEXITSTATUS(status);
                }
                return -1;
            }
        }
    }
    if (spawned) {
        kill(pid, SIGKILL);
        atomic_store(&g_child, 0);
        for (;;) {
            int st = 0;
            pid_t w = waitpid(pid, &st, 0);
            if (w == pid) {
                status = st;
                break;
            }
            if (w < 0 && errno != EINTR) {
                break;
            }
        }
    }
    if (pfd[0] >= 0) {
        close(pfd[0]);
    }
    if (halted()) {
        return -1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
}

/* Absolute paths only. systemd's PATH is not searched. 127 means every candidate was missing. */
static int run_bins(const char *const *bins, char *const argv[], char *out, size_t cap, int timeout_ms)
{
    int i;
    if (!bins || halted()) {
        return halted() ? -1 : 127;
    }
    for (i = 0; bins[i]; i++) {
        int rc = run_capture(bins[i], argv, out, cap, timeout_ms);
        if (rc != 127 || halted()) {
            return rc;
        }
    }
    return 127;
}

static const char *const k_iw_bins[] = {"/usr/sbin/iw", "/sbin/iw", "/usr/bin/iw", "/bin/iw", NULL};
static const char *const k_ip_bins[] = {"/usr/sbin/ip", "/sbin/ip", "/usr/bin/ip", "/bin/ip", NULL};
static const char *const k_ping_bins[] = {"/usr/bin/ping", "/bin/ping", "/usr/sbin/ping", "/sbin/ping", NULL};

static int read_int_dot(const char **pp, int *out)
{
    const char *p;
    int sign = 1;
    int v = 0;
    int any = 0;
    if (!pp || !*pp || !out) {
        return 0;
    }
    p = *pp;
    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p == '-') {
        sign = -1;
        p++;
    } else if (*p == '+') {
        p++;
    }
    while (*p >= '0' && *p <= '9') {
        any = 1;
        if (v > 100000) {
            break;
        }
        v = v * 10 + (*p - '0');
        p++;
    }
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') {
            p++;
        }
    }
    if (!any) {
        return 0;
    }
    *out = sign * v;
    *pp = p;
    return 1;
}

/* Stand-in for `iw dev <if> link` when iw is missing. No hardware address. */
static void synth_link(const char *ifname, char *dst, size_t cap)
{
    FILE *f;
    char line[512];
    int found = 0;
    int link = 0;
    int level = 0;
    if (!dst || cap == 0) {
        return;
    }
    dst[0] = 0;
    if (!ifname_ok(ifname)) {
        return;
    }
    f = fopen("/proc/net/wireless", "r");
    if (f) {
        size_t nlen = strlen(ifname);
        while (fgets(line, sizeof line, f)) {
            char *p = line;
            const char *q;
            while (*p == ' ' || *p == '\t') {
                p++;
            }
            if (strncmp(p, ifname, nlen) == 0 && p[nlen] == ':') {
                q = p + nlen + 1;
                while (*q == ' ' || *q == '\t') {
                    q++;
                }
                while ((*q >= '0' && *q <= '9') || (*q >= 'a' && *q <= 'f') || (*q >= 'A' && *q <= 'F')) {
                    q++;
                }
                if (read_int_dot(&q, &link) && read_int_dot(&q, &level)) {
                    found = 1;
                }
                break;
            }
        }
        fclose(f);
    }
    if (!found) {
        return;
    }
    if (link == 0 && level == 0) {
        snprintf(dst, cap, "Not connected.\n");
        return;
    }
    {
        int n = snprintf(dst, cap, "Connected\n");
        char name[16];
        char path[64];
        char buf[32];
        int speed;
        if (level < 0 && n > 0 && (size_t)n < cap) {
            n += snprintf(dst + n, cap - (size_t)n, "signal: %d dBm\n", level);
        }
        if (!copy_ifname(name, sizeof name, ifname)) {
            return;
        }
        snprintf(path, sizeof path, "/sys/class/net/%s/speed", name);
        if (n > 0 && (size_t)n < cap && read_small(path, buf, sizeof buf) == 0) {
            speed = atoi(buf);
            if (speed > 0) {
                snprintf(dst + n, cap - (size_t)n, "tx bitrate: %d MBit/s\n", speed);
            }
        }
    }
}

static int tcp_port(const char *ip, int port, int timeout_ms)
{
    int fd;
    struct sockaddr_in sa;
    int flags;
    int left;
    if (!ipv4_literal(ip) || port <= 0 || port > 65535) {
        return 0;
    }
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
        return 0;
    }
    fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return 0;
    }
    flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    }
    if (connect(fd, (struct sockaddr *)&sa, sizeof sa) == 0) {
        close(fd);
        return 1;
    }
    if (errno == ECONNREFUSED) {
        close(fd);
        return 1;
    }
    if (errno != EINPROGRESS) {
        close(fd);
        return 0;
    }
    left = timeout_ms;
    while (left > 0 && !halted()) {
        struct pollfd p;
        int slice = left > 50 ? 50 : left;
        int pr;
        p.fd = fd;
        p.events = POLLOUT;
        pr = poll(&p, 1, slice);
        if (pr > 0) {
            int err = 0;
            socklen_t elen = sizeof err;
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &elen);
            close(fd);
            return err == 0 || err == ECONNREFUSED;
        }
        if (pr < 0 && errno != EINTR) {
            close(fd);
            return 0;
        }
        left -= slice;
    }
    close(fd);
    return 0;
}

static int port_of(const char *base)
{
    const char *p;
    int port = 0;
    if (!base || strncmp(base, "http://", 7) != 0) {
        return 80;
    }
    p = base + 7;
    while (*p && *p != ':' && *p != '/') {
        p++;
    }
    if (*p != ':') {
        return 80;
    }
    p++;
    if (*p < '0' || *p > '9') {
        return 80;
    }
    while (*p >= '0' && *p <= '9') {
        port = port * 10 + (*p - '0');
        if (port > 65535) {
            return 80;
        }
        p++;
    }
    if (port <= 0) {
        return 80;
    }
    return port;
}

static int http_answers(const char *url, char *buf)
{
    int st = 0;
    if (!url || !buf || halted()) {
        return 0;
    }
    if (zk_http_get(url, "/api/kiosk", PROBE_MS, buf, ZK_HTTP_MAX_BODY, &st) != 0) {
        return 0;
    }
    return st >= 200 && st < 300;
}

static void read_uptime(char *dst, size_t cap)
{
    FILE *f;
    double sec = 0;
    long s;
    int d;
    int h;
    int m;
    if (!dst || cap == 0) {
        return;
    }
    dst[0] = 0;
    f = fopen("/proc/uptime", "r");
    if (!f) {
        return;
    }
    if (fscanf(f, "%lf", &sec) != 1 || sec < 0) {
        fclose(f);
        dst[0] = 0;
        return;
    }
    fclose(f);
    s = (long)sec;
    d = (int)(s / 86400);
    h = (int)((s % 86400) / 3600);
    m = (int)((s % 3600) / 60);
    if (d > 0) {
        snprintf(dst, cap, "%dd %dh", d, h);
    } else if (h > 0) {
        snprintf(dst, cap, "%dh %dm", h, m);
    } else {
        snprintf(dst, cap, "%dm", m);
    }
}

static void wipe(char *p, size_t n)
{
    if (p && n) {
        memset(p, 0, n);
    }
}

static void collect(char *http_buf)
{
    char ifname[16];
    char oper[64];
    char iw[CAPTURE_MAX];
    char addr[CAPTURE_MAX];
    char route[CAPTURE_MAX];
    char gw[ZK_DIAG_ADDR_LEN];
    char up[32];
    char poll[32];
    char daemon[32];
    char base[BASE_MAX];
    zk_diag_text_t text;
    zk_diag_net_t net;
    zk_diag_extra_t ex;
    zk_diag_view_t view;
    int port;
    int i;

    if (halted()) {
        return;
    }
    memset(&text, 0, sizeof text);
    memset(&net, 0, sizeof net);
    memset(&ex, 0, sizeof ex);
    ifname[0] = 0;
    oper[0] = 0;
    iw[0] = 0;
    addr[0] = 0;
    route[0] = 0;
    gw[0] = 0;
    if (pick_wifi(ifname, sizeof ifname) && ifname_ok(ifname)) {
        char path[64];
        snprintf(path, sizeof path, "/sys/class/net/%s/operstate", ifname);
        if (read_small(path, oper, sizeof oper) == 0) {
            text.operstate = oper;
        }
        if (!halted()) {
            char *argv[] = {"iw", "dev", ifname, "link", NULL};
            int rc = run_bins(k_iw_bins, argv, iw, sizeof iw, CMD_MS);
            if (rc == 127 || (strstr(iw, "Not connected") == NULL && strstr(iw, "Connected") == NULL)) {
                synth_link(ifname, iw, sizeof iw);
            }
        }
    }
    if (halted()) {
        goto done;
    }
    {
        char *argv[] = {"ip", "-4", "-o", "addr", NULL};
        run_bins(k_ip_bins, argv, addr, sizeof addr, CMD_MS);
    }
    if (halted()) {
        goto done;
    }
    {
        char *argv[] = {"ip", "-4", "route", NULL};
        run_bins(k_ip_bins, argv, route, sizeof route, CMD_MS);
    }
    if (halted()) {
        goto done;
    }
    text.iw_link = iw[0] ? iw : NULL;
    text.ip_addr = addr[0] ? addr : NULL;
    text.ip_route = route[0] ? route : NULL;
    zk_diag_parse(&text, &net);
    ex.gateway = -1;
    if (net.has_route && zk_diag_gateway(route, gw, sizeof gw) == 1 && ipv4_literal(gw)) {
        char *argv[] = {"ping", "-c", "1", "-W", "1", gw, NULL};
        int rc = run_bins(k_ping_bins, argv, NULL, 0, CMD_MS);
        if (rc == 0) {
            ex.gateway = 1;
        } else if (rc == 127) {
            ex.gateway = (tcp_port(gw, 80, CMD_MS) || tcp_port(gw, 443, CMD_MS)) ? 1 : 0;
        } else {
            ex.gateway = 0;
        }
    }
    if (halted()) {
        goto done;
    }
    pthread_mutex_lock(&g_mu);
    memcpy(base, g_base, sizeof base);
    memcpy(poll, g_poll, sizeof poll);
    memcpy(daemon, g_daemon, sizeof daemon);
    pthread_mutex_unlock(&g_mu);
    port = port_of(base);
    ex.loopback = 0;
    if (!halted() && http_buf) {
        char url[64];
        snprintf(url, sizeof url, "http://127.0.0.1:%d", port);
        ex.loopback = http_answers(url, http_buf) ? 1 : 0;
    }
    if (net.n_addr <= 0) {
        ex.lan = -1;
    } else {
        ex.lan = 0;
        for (i = 0; i < net.n_addr && i < ZK_DIAG_ADDR_MAX; i++) {
            char url[64];
            if (halted()) {
                goto done;
            }
            if (!ipv4_literal(net.addr[i]) || !http_buf) {
                continue;
            }
            snprintf(url, sizeof url, "http://%s:%d", net.addr[i], port);
            if (http_answers(url, http_buf)) {
                ex.lan = 1;
                break;
            }
        }
    }
    if (halted()) {
        goto done;
    }
    read_uptime(up, sizeof up);
    ex.last_poll = poll[0] ? poll : NULL;
    ex.uptime = up[0] ? up : NULL;
    ex.kiosk_ver = ZK_KIOSK_VERSION;
    ex.daemon_ver = daemon[0] ? daemon : NULL;
    zk_diag_format(&net, &ex, &view);
    if (halted()) {
        goto done;
    }
    pthread_mutex_lock(&g_mu);
    if (!halted()) {
        g_view = view;
        g_ready = 1;
    }
    pthread_mutex_unlock(&g_mu);
done:
    wipe(gw, sizeof gw);
    wipe(addr, sizeof addr);
    wipe(route, sizeof route);
    wipe(iw, sizeof iw);
}

static void *thread_main(void *arg)
{
    char *body;
    (void)arg;
    body = malloc(ZK_HTTP_MAX_BODY);
    if (!body) {
        return NULL;
    }
    while (!halted()) {
        int i;
        collect(body);
        for (i = 0; i < INTERVAL_MS / SLICE_MS && !halted(); i++) {
            struct timespec ts;
            ts.tv_sec = 0;
            ts.tv_nsec = (long)SLICE_MS * 1000000L;
            nanosleep(&ts, NULL);
        }
    }
    wipe(body, ZK_HTTP_MAX_BODY);
    free(body);
    return NULL;
}

int zk_diag_live_start(const char *api_base)
{
    if (g_alive) {
        return 0;
    }
    atomic_store(&g_halt, 0);
    atomic_store(&g_child, 0);
    pthread_mutex_lock(&g_mu);
    memset(&g_view, 0, sizeof g_view);
    g_ready = 0;
    g_poll[0] = 0;
    g_daemon[0] = 0;
    g_base[0] = 0;
    if (api_base) {
        copy_cap(g_base, sizeof g_base, api_base);
    }
    pthread_mutex_unlock(&g_mu);
    if (pthread_create(&g_th, NULL, thread_main, NULL) != 0) {
        return -1;
    }
    g_alive = 1;
    return 0;
}

void zk_diag_live_stop(void)
{
    int pid;
    atomic_store(&g_halt, 1);
    pid = atomic_load(&g_child);
    if (pid > 0) {
        kill(pid, SIGKILL);
    }
    if (g_alive) {
        pthread_join(g_th, NULL);
        g_alive = 0;
    }
    pthread_mutex_lock(&g_mu);
    memset(&g_view, 0, sizeof g_view);
    g_ready = 0;
    g_poll[0] = 0;
    g_daemon[0] = 0;
    g_base[0] = 0;
    pthread_mutex_unlock(&g_mu);
    atomic_store(&g_child, 0);
    atomic_store(&g_halt, 0);
}

void zk_diag_live_note_ok(const char *daemon_ver)
{
    time_t now;
    struct tm tm;
    char buf[32];
    now = time(NULL);
    if (!localtime_r(&now, &tm)) {
        return;
    }
    zk_fmt_time_nbsp(tm.tm_hour, tm.tm_min, buf, sizeof buf);
    pthread_mutex_lock(&g_mu);
    copy_cap(g_poll, sizeof g_poll, buf);
    if (daemon_ver && daemon_ver[0]) {
        copy_cap(g_daemon, sizeof g_daemon, daemon_ver);
    }
    pthread_mutex_unlock(&g_mu);
}

void zk_diag_live_copy(zk_diag_view_t *out, int *ready)
{
    pthread_mutex_lock(&g_mu);
    if (out) {
        *out = g_view;
    }
    if (ready) {
        *ready = g_ready;
    }
    pthread_mutex_unlock(&g_mu);
}

void zk_diag_live_debug_set(const zk_diag_view_t *view)
{
    pthread_mutex_lock(&g_mu);
    if (!view) {
        memset(&g_view, 0, sizeof g_view);
        g_ready = 0;
    } else {
        g_view = *view;
        g_ready = 1;
    }
    pthread_mutex_unlock(&g_mu);
}
