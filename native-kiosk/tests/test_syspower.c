#include "zk_test.h"

#include "zk_syspower.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int stops;
    int execs;
    int argc;
    char file[64];
    char arg[4][64];
} cap_t;

static void on_stop(void *ctx)
{
    ((cap_t *)ctx)->stops++;
}

static int on_exec(const char *file, char *const argv[], void *ctx)
{
    cap_t *c = ctx;
    int i;
    c->execs++;
    snprintf(c->file, sizeof c->file, "%s", file ? file : "");
    c->argc = 0;
    if (!argv) {
        return 0;
    }
    for (i = 0; argv[i] && i < 4; i++) {
        snprintf(c->arg[i], sizeof c->arg[i], "%s", argv[i]);
        c->argc++;
    }
    return 0;
}

static void expect_argv(const cap_t *c, const char *verb)
{
    TEQ_S(c->file, "/usr/bin/sudo");
    TEQ_I(c->argc, 4);
    TEQ_S(c->arg[0], "/usr/bin/sudo");
    TEQ_S(c->arg[1], "-n");
    TEQ_S(c->arg[2], "/usr/bin/systemctl");
    TEQ_S(c->arg[3], verb);
}

static int64_t mono_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void test_command_and_perform(void)
{
    cap_t cap;
    const char *file = NULL;
    char *const *argv = NULL;
    memset(&cap, 0, sizeof cap);
    TEQ_I(zk_sys_command(ZK_SYS_REBOOT, &file, &argv), 0);
    TEQ_S(file, "/usr/bin/sudo");
    TCHECK(argv && argv[0] && argv[1] && argv[2] && argv[3] && !argv[4], "reboot argc");
    TEQ_S(argv[0], "/usr/bin/sudo");
    TEQ_S(argv[1], "-n");
    TEQ_S(argv[2], "/usr/bin/systemctl");
    TEQ_S(argv[3], "reboot");
    TEQ_I(zk_sys_command(ZK_SYS_POWEROFF, &file, &argv), 0);
    TEQ_S(argv[3], "poweroff");
    TEQ_I(zk_sys_command(0, &file, &argv), -1);

    TEQ_I(zk_sys_perform(0, on_stop, &cap, on_exec, &cap), -1);
    TEQ_I(cap.stops, 0);
    TEQ_I(cap.execs, 0);
    TEQ_I(zk_sys_perform(ZK_SYS_REBOOT, on_stop, &cap, NULL, NULL), -1);
    TEQ_I(cap.stops, 0);
    TEQ_I(cap.execs, 0);

    TEQ_I(zk_sys_perform(ZK_SYS_REBOOT, on_stop, &cap, on_exec, &cap), 0);
    TEQ_I(cap.stops, 1);
    TEQ_I(cap.execs, 1);
    expect_argv(&cap, "reboot");
    TEQ_I(zk_sys_perform(ZK_SYS_POWEROFF, on_stop, &cap, on_exec, &cap), 0);
    TEQ_I(cap.stops, 2);
    TEQ_I(cap.execs, 2);
    expect_argv(&cap, "poweroff");
    TEQ_I(zk_sys_debug_real_spawns(), 0);
}

static void test_unarmed_go(void)
{
    int64_t t0;
    int64_t dt;
    zk_sys_set_hooks(NULL, NULL, NULL, NULL);
    zk_sys_set_api("http://192.0.2.10:9", 0);
    t0 = mono_ms();
    TEQ_I(zk_sys_go(ZK_SYS_REBOOT), -1);
    TEQ_I(zk_sys_go(ZK_SYS_POWEROFF), -1);
    dt = mono_ms() - t0;
    TCHECK(dt < 500, "read-only stop blocked %lld ms", (long long)dt);
    TEQ_I(zk_sys_debug_real_spawns(), 0);
}

typedef struct {
    int fd;
    int hits;
} srv_t;

static void *serve_loopback(void *arg)
{
    srv_t *s = arg;
    int i;
    for (i = 0; i < 2; i++) {
        struct pollfd p;
        int c;
        char junk[1024];
        const char *resp = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\n{}";
        p.fd = s->fd;
        p.events = POLLIN;
        if (poll(&p, 1, 1500) <= 0) {
            break;
        }
        c = accept(s->fd, NULL, NULL);
        if (c < 0) {
            break;
        }
        s->hits++;
        (void)recv(c, junk, sizeof junk, 0);
        (void)send(c, resp, strlen(resp), 0);
        close(c);
    }
    return NULL;
}

static void test_stop_is_loopback_and_does_not_block(void)
{
    cap_t cap;
    zk_sys_stop_cfg_t cfg;
    srv_t srv;
    pthread_t th;
    struct sockaddr_in addr;
    socklen_t alen;
    char api[64];
    int64_t t0;
    int64_t dt;
    int fd;
    memset(&cap, 0, sizeof cap);
    memset(&cfg, 0, sizeof cfg);
    cfg.api = "http://127.0.0.1:1";
    cfg.allow_writes = 0;
    t0 = mono_ms();
    zk_sys_stop_real(&cfg);
    dt = mono_ms() - t0;
    TCHECK(dt < 200, "writes off opened a socket %lld ms", (long long)dt);

    cfg.allow_writes = 1;
    t0 = mono_ms();
    TEQ_I(zk_sys_perform(ZK_SYS_POWEROFF, zk_sys_stop_real, &cfg, on_exec, &cap), 0);
    dt = mono_ms() - t0;
    TCHECK(dt < 2000, "closed port blocked power %lld ms", (long long)dt);
    TEQ_I(cap.execs, 1);
    expect_argv(&cap, "poweroff");

    fd = socket(AF_INET, SOCK_STREAM, 0);
    TCHECK(fd >= 0, "socket");
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    TCHECK(bind(fd, (struct sockaddr *)&addr, sizeof addr) == 0, "bind");
    TCHECK(listen(fd, 2) == 0, "listen");
    alen = sizeof addr;
    TCHECK(getsockname(fd, (struct sockaddr *)&addr, &alen) == 0, "getsockname");
    snprintf(api, sizeof api, "http://192.0.2.10:%d", (int)ntohs(addr.sin_port));
    cfg.api = api;
    cfg.allow_writes = 1;
    srv.fd = fd;
    srv.hits = 0;
    TCHECK(pthread_create(&th, NULL, serve_loopback, &srv) == 0, "thread");
    memset(&cap, 0, sizeof cap);
    TEQ_I(zk_sys_perform(ZK_SYS_REBOOT, zk_sys_stop_real, &cfg, on_exec, &cap), 0);
    pthread_join(th, NULL);
    close(fd);
    TCHECK(srv.hits >= 1, "probe did not hit loopback");
    TEQ_I(cap.stops, 0);
    TEQ_I(cap.execs, 1);
    expect_argv(&cap, "reboot");
    TEQ_I(zk_sys_debug_real_spawns(), 0);
}

int main(void)
{
    test_command_and_perform();
    test_unarmed_go();
    test_stop_is_loopback_and_does_not_block();
    TEQ_I(zk_sys_debug_real_spawns(), 0);
    return zk_test_report("test_syspower");
}
