#define _GNU_SOURCE
#include "zk_syspower.h"

#include "zk_actions.h"
#include "zk_http.h"

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

static char g_sudo[] = "/usr/bin/sudo";
static char g_dash_n[] = "-n";
static char g_systemctl[] = "/usr/bin/systemctl";
static char g_reboot[] = "reboot";
static char g_poweroff[] = "poweroff";
static char *g_reboot_argv[] = {g_sudo, g_dash_n, g_systemctl, g_reboot, NULL};
static char *g_off_argv[] = {g_sudo, g_dash_n, g_systemctl, g_poweroff, NULL};

static char g_api[128];
static zk_sys_stop_cfg_t g_cfg;
static zk_sys_stop_fn g_stop_fn;
static void *g_stop_ctx;
static zk_sys_exec_fn g_exec_fn;
static void *g_exec_ctx;
static int g_armed;
static int g_real_spawns;

int zk_sys_command(zk_sys_action_t action, const char **file, char *const **argv)
{
    if (!file || !argv) {
        return -1;
    }
    if (action == ZK_SYS_REBOOT) {
        *file = g_sudo;
        *argv = g_reboot_argv;
        return 0;
    }
    if (action == ZK_SYS_POWEROFF) {
        *file = g_sudo;
        *argv = g_off_argv;
        return 0;
    }
    return -1;
}

static int argv_exact(const char *file, char *const argv[], const char *verb)
{
    if (!file || strcmp(file, "/usr/bin/sudo") != 0 || !argv) {
        return 0;
    }
    if (!argv[0] || !argv[1] || !argv[2] || !argv[3] || argv[4]) {
        return 0;
    }
    if (strcmp(argv[0], "/usr/bin/sudo") != 0 || strcmp(argv[1], "-n") != 0 ||
        strcmp(argv[2], "/usr/bin/systemctl") != 0) {
        return 0;
    }
    return strcmp(argv[3], verb) == 0;
}

static int refuse_exec(const char *file, char *const argv[], void *ctx)
{
    (void)file;
    (void)argv;
    (void)ctx;
    return -1;
}

/* Accepts only the two sudoers commands. Anything else returns -1 and does not spawn. */
static int spawn_real(const char *file, char *const argv[], void *ctx)
{
    posix_spawn_file_actions_t fa;
    pid_t pid = 0;
    int devnull;
    int rc;
    (void)ctx;
    if (!argv_exact(file, argv, "reboot") && !argv_exact(file, argv, "poweroff")) {
        return -1;
    }
    devnull = open("/dev/null", O_RDWR);
    if (devnull < 0) {
        fprintf(stderr, "power: open /dev/null: %s\n", strerror(errno));
        return -1;
    }
    if (posix_spawn_file_actions_init(&fa) != 0) {
        close(devnull);
        fprintf(stderr, "power: file actions\n");
        return -1;
    }
    posix_spawn_file_actions_adddup2(&fa, devnull, STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&fa, devnull, STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&fa, devnull, STDERR_FILENO);
    posix_spawn_file_actions_addclose(&fa, devnull);
    g_real_spawns++;
    rc = posix_spawn(&pid, file, &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    close(devnull);
    if (rc != 0) {
        fprintf(stderr, "power: spawn: %s\n", strerror(rc));
        return -1;
    }
    return 0;
}

int zk_sys_perform(zk_sys_action_t action, zk_sys_stop_fn stop, void *stop_ctx, zk_sys_exec_fn execfn, void *exec_ctx)
{
    const char *file = NULL;
    char *const *argv = NULL;
    if (zk_sys_command(action, &file, &argv) != 0) {
        return -1;
    }
    if (!execfn) {
        return -1;
    }
    if (stop) {
        stop(stop_ctx);
    }
    return execfn(file, argv, exec_ctx);
}

static int loopback_port(const char *api)
{
    const char *p;
    int port = 0;
    if (!api || strncmp(api, "http://", 7) != 0) {
        return 8080;
    }
    p = api + 7;
    while (*p && *p != ':' && *p != '/' && *p != ' ') {
        p++;
    }
    if (*p != ':') {
        return 8080;
    }
    p++;
    if (*p < '0' || *p > '9') {
        return 8080;
    }
    while (*p >= '0' && *p <= '9') {
        port = port * 10 + (*p - '0');
        if (port > 65535) {
            return 8080;
        }
        p++;
    }
    if (port <= 0) {
        return 8080;
    }
    return port;
}

void zk_sys_stop_real(void *ctx)
{
    const zk_sys_stop_cfg_t *cfg = ctx;
    zk_actions_t act;
    char base[64];
    char buf[4096];
    int st = 0;
    int port;
    if (!cfg || !cfg->allow_writes) {
        return;
    }
    port = loopback_port(cfg->api);
    if (snprintf(base, sizeof base, "http://127.0.0.1:%d", port) >= (int)sizeof base) {
        return;
    }
    /* Status is recorded before a short buffer overflows. 2xx means the daemon answered. */
    (void)zk_http_get(base, "/api/kiosk", ZK_SYS_STOP_PROBE_MS, buf, sizeof buf, &st);
    if (st < 200 || st >= 300) {
        return;
    }
    memset(&act, 0, sizeof act);
    act.allow_writes = 1;
    if (snprintf(act.base, sizeof act.base, "%s", base) >= (int)sizeof act.base) {
        return;
    }
    (void)zk_action_stop_ms(&act, ZK_SYS_STOP_POST_MS, &st);
}

void zk_sys_set_api(const char *api, int allow_writes)
{
    if (!api) {
        api = "";
    }
    snprintf(g_api, sizeof g_api, "%s", api);
    g_cfg.api = g_api;
    g_cfg.allow_writes = allow_writes ? 1 : 0;
}

void zk_sys_set_hooks(zk_sys_stop_fn stop, void *stop_ctx, zk_sys_exec_fn execfn, void *exec_ctx)
{
    g_stop_fn = stop;
    g_stop_ctx = stop_ctx;
    g_exec_fn = execfn;
    g_exec_ctx = exec_ctx;
}

void zk_sys_arm_real(void)
{
    g_armed = 1;
}

int zk_sys_go(zk_sys_action_t action)
{
    zk_sys_exec_fn ex = g_exec_fn;
    zk_sys_stop_fn st = g_stop_fn;
    void *sctx = g_stop_ctx;
    void *ectx = g_exec_ctx;
    if (!st) {
        st = zk_sys_stop_real;
        sctx = &g_cfg;
    }
    if (!ex) {
        ex = g_armed ? spawn_real : refuse_exec;
    }
    return zk_sys_perform(action, st, sctx, ex, ectx);
}

int zk_sys_debug_real_spawns(void)
{
    return g_real_spawns;
}
