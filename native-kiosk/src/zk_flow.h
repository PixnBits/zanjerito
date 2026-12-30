#ifndef ZK_FLOW_H
#define ZK_FLOW_H

#include "zk_layout.h"

#include <stdint.h>

#define ZK_DEBOUNCE_MS 300
/* No touch for this long leaves Schedules, Diagnostics, and every sheet, including Stop all. */
#define ZK_IDLE_HOME_MS 60000
/* Next cancel POST starts no earlier than this after the previous one started. */
#define ZK_STOP_RETRY_MS 2000

typedef enum {
    ZK_TAP_NONE = 0,
    ZK_TAP_OPEN_RUN,
    ZK_TAP_OPEN_ANYWAY,
    ZK_TAP_OPEN_STOP_STATION,
    ZK_TAP_OPEN_STOP_ALL,
    ZK_TAP_OPEN_OVERLAP,
    ZK_TAP_CLOSE,
    ZK_TAP_STEPPER,
    ZK_TAP_SUBMIT_RUN,
    ZK_TAP_SUBMIT_STOP,
    ZK_TAP_SUBMIT_PAUSE,
    ZK_TAP_SUBMIT_RESUME,
    ZK_TAP_OPEN_SCHEDULES,
    ZK_TAP_HOME,
    ZK_TAP_SCHED_NEXT,
    ZK_TAP_OPEN_DIAG,
    ZK_TAP_OPEN_RESTART,
    ZK_TAP_OPEN_SHUTDOWN,
    ZK_TAP_CONFIRM_POWER
} zk_tap_effect_t;

typedef struct {
    int paused;
    int tile_on; /* the tapped station is running */
} zk_flow_tile_t;

typedef struct {
    zk_tap_effect_t effect;
    int minutes_delta; /* stepper: -1 or +1 */
} zk_flow_out_t;

/* A tile never returns ZK_TAP_SUBMIT_RUN or ZK_TAP_SUBMIT_STOP. Cancel closes without a POST. */
void zk_flow_tap(enum zk_target_id id, const zk_flow_tile_t *tile, zk_flow_out_t *out);

/* 1 when at least ZK_DEBOUNCE_MS has passed since the previous accepted release.
 * last_ms 0 means no previous tap. A sample at exactly +300 ms is accepted. */
int zk_flow_debounce_ok(int64_t last_ms, int64_t now_ms);

/* 1 when this screen should return to Home after idle_ms with no touch.
 * The threshold is ZK_IDLE_HOME_MS. Stop all is included. The caller must
 * not confirm the stop. Home returns 0. */
int zk_flow_idle_returns_home(enum zk_screen screen, int64_t idle_ms);
/* Same check with an explicit threshold. limit_ms < 1 uses ZK_IDLE_HOME_MS. */
int zk_flow_idle_returns_home_limit(enum zk_screen screen, int64_t idle_ms, int64_t limit_ms);
/* Default ZK_IDLE_HOME_MS. ZK_IDLE_HOME_MS in the environment overrides it
 * when the value is an integer from 1 to 600000. Anything else is ignored. */
int64_t zk_idle_home_ms(void);

typedef enum {
    ZK_STOP_IDLE = 0,
    ZK_STOP_QUEUED, /* one request in flight or waiting to retry */
    ZK_STOP_WAIT,   /* cancel returned 2xx; waiting for a snapshot decision */
    ZK_STOP_CONFIRMED
} zk_stop_phase_t;

typedef enum {
    ZK_STOP_SNAP_CLEAR = 0,
    ZK_STOP_SNAP_STILL_ON,
    ZK_STOP_SNAP_UNAVAILABLE
} zk_stop_snap_t;

typedef struct {
    zk_stop_phase_t phase;
    int inflight; /* a cancel POST is on the wire right now */
    int again;    /* user confirmed again while that POST was in flight */
    int failed;   /* the last attempt did not confirm; a retry owns the next POST */
    int sent_set; /* 1 after zk_stop_mark_sent */
    int64_t sent_ms; /* monotonic ms when the last cancel POST started */
} zk_stop_flow_t;

/* 1 when the caller should POST /api/run/cancel once, immediately.
 * An in-flight POST returns 0 and remembers the confirm in again.
 * Any other phase, including QUEUED while the retry timer has not elapsed,
 * sends again. One POST is in flight at a time. Does not clear sent_set. */
int zk_stop_confirm(zk_stop_flow_t *f);
void zk_stop_http(zk_stop_flow_t *f, int ok);
/* HTTP 2xx is not the ack. Only ZK_STOP_SNAP_CLEAR (nothing on) confirms.
 * STILL_ON and UNAVAILABLE from WAIT re-queue (not in flight) and return 0.
 * The retry timer owns that resend. QUEUED and not in flight confirms on
 * CLEAR; otherwise this returns 0. An in-flight POST is not a decision.
 * Does not show stopped on HTTP ok alone, and does not confirm when no
 * snapshot is available. */
int zk_stop_snapshot(zk_stop_flow_t *f, zk_stop_snap_t snap);
/* Remember when a cancel POST started. The retry timer measures from here. */
void zk_stop_mark_sent(zk_stop_flow_t *f, int64_t now_ms);
/* 1 when QUEUED, nothing is in flight, and ZK_STOP_RETRY_MS has passed since
 * the last mark. No mark, or a clock that went backwards, is due. Does not
 * set inflight. */
int zk_stop_retry_due(const zk_stop_flow_t *f, int64_t now_ms);
/* 1 when a queued request should be posted again. Sets inflight.
 * The caller checks zk_stop_retry_due first. */
int zk_stop_retry(zk_stop_flow_t *f);
int zk_stop_shows_stopped(const zk_stop_flow_t *f);

#endif
