#ifndef ZK_DIAG_H
#define ZK_DIAG_H

#include <stddef.h>

/* Pure parse of local interface text. No process, socket, or file I/O.
 * Addresses are copied only from the address text. The gateway address in a
 * route line is not stored. Radio names and hardware addresses are not stored.
 */

#define ZK_DIAG_ADDR_MAX 4
#define ZK_DIAG_ADDR_LEN 16
#define ZK_DIAG_RATE_LEN 24

typedef struct {
    int iface_up; /* 1 up, 0 down, -1 unknown */
    int connected; /* 1 associated, 0 not, -1 unknown */
    int has_signal;
    int signal_dbm;
    int has_rate;
    char rate[ZK_DIAG_RATE_LEN]; /* number and unit only, e.g. "72.2 Mbit/s" */
    int n_addr;
    char addr[ZK_DIAG_ADDR_MAX][ZK_DIAG_ADDR_LEN]; /* non-loopback IPv4 */
    int has_route; /* a default route line exists; the gateway is not kept */
} zk_diag_net_t;

typedef struct {
    const char *operstate; /* "up", "down", "lowerlayerdown", or other; nullable */
    const char *iw_link; /* iw link text, or a short stand-in; nullable */
    const char *ip_addr; /* ip -4 addr text; nullable */
    const char *ip_route; /* ip route text; nullable */
} zk_diag_text_t;

#ifndef ZK_KIOSK_VERSION
#define ZK_KIOSK_VERSION "dev"
#endif

/* Interface name safe to pass as a tool argument. Rejects empty, leading '.',
 * leading '-', and anything outside a short name. */
int zk_diag_ifname_ok(const char *s);

/* 0 on a parsed result. -1 when out is NULL. NULL inputs count as absent.
 * A down interface forces connected off and drops signal and rate. */
int zk_diag_parse(const zk_diag_text_t *in, zk_diag_net_t *out);

/* Copies the default route's via address into dst for a reachability probe.
 * 1 when an address was copied. The parse result never keeps this address. */
int zk_diag_gateway(const char *ip_route, char *dst, size_t cap);

typedef struct {
    int gateway; /* 1 reachable, 0 not, -1 no route */
    int loopback; /* 1 answers, 0 does not */
    int lan; /* 1 answers, 0 does not, -1 no address */
    const char *last_poll;
    const char *uptime;
    const char *kiosk_ver;
    const char *daemon_ver;
} zk_diag_extra_t;

typedef struct {
    char wifi[48];
    char signal[24];
    char rate[32];
    char address[96];
    char gateway[24];
    char loopback[24];
    char lan[24];
    char last_poll[32];
    char uptime[32];
    char kiosk_ver[24];
    char daemon_ver[32];
} zk_diag_view_t;

/* Fills every field. Missing inputs become Unknown, None, an em dash, or No route.
 * The gateway address is not a field. */
void zk_diag_format(const zk_diag_net_t *net, const zk_diag_extra_t *ex, zk_diag_view_t *out);

/* Background probes. The UI thread only copies the finished view.
 * Start this from the kiosk process, not from zk_data_start, so host tests
 * keep their own request counts. Fixture mode does not start it. */
int zk_diag_live_start(const char *api_base);
void zk_diag_live_stop(void);
/* A successful /api/kiosk poll. The daemon string may be empty. */
void zk_diag_live_note_ok(const char *daemon_ver);
void zk_diag_live_copy(zk_diag_view_t *out, int *ready);
/* Shots inject a canned view. NULL clears it. Does not read the host network. */
void zk_diag_live_debug_set(const zk_diag_view_t *view);

#endif
