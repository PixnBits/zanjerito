#ifndef ZK_SYSPOWER_H
#define ZK_SYSPOWER_H

/* Local reboot and poweroff for the kiosk process. Not an HTTP API.
 * The real runner is off until zk_sys_arm_real. Tests, --script, --shot,
 * and --shot-all must not arm it. */

typedef enum { ZK_SYS_REBOOT = 1, ZK_SYS_POWEROFF = 2 } zk_sys_action_t;

typedef struct {
    const char *api; /* port only; the probe is always 127.0.0.1 */
    int allow_writes;
} zk_sys_stop_cfg_t;

/* Fixed argv. file is /usr/bin/sudo. Returns 0, or -1 for an unknown action. */
int zk_sys_command(zk_sys_action_t action, const char **file, char *const **argv);

typedef int (*zk_sys_exec_fn)(const char *file, char *const argv[], void *ctx);
typedef void (*zk_sys_stop_fn)(void *ctx);

/* Stop, then exec. Unknown action or a NULL exec calls neither and returns -1.
 * Stop is best-effort: its outcome does not skip exec. */
int zk_sys_perform(zk_sys_action_t action, zk_sys_stop_fn stop, void *stop_ctx, zk_sys_exec_fn execfn,
                   void *exec_ctx);

#define ZK_SYS_STOP_PROBE_MS 400
#define ZK_SYS_STOP_POST_MS 400

/* Loopback STOP when allow_writes is set. No socket otherwise.
 * Probe miss, non-2xx, or timeout does not block the caller. */
void zk_sys_stop_real(void *ctx);

/* Copies api. NULL api is empty. Used by the real stop sender. */
void zk_sys_set_api(const char *api, int allow_writes);

/* NULL stop restores the real sender. NULL exec restores refuse, unless armed. */
void zk_sys_set_hooks(zk_sys_stop_fn stop, void *stop_ctx, zk_sys_exec_fn execfn, void *exec_ctx);

/* Interactive main only. Never from tests, shots, or --script. */
void zk_sys_arm_real(void);

/* Uses the hooks. Unarmed and unhooked exec refuses and returns -1. */
int zk_sys_go(zk_sys_action_t action);

/* Times the real runner was about to posix_spawn. Stays 0 unless armed. */
int zk_sys_debug_real_spawns(void);

#endif
