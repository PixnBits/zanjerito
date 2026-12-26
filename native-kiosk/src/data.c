#include "data.h"

#include "zk_actions.h"
#include "zk_diag.h"
#include "zk_http.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Defined strongly in platform.c. Absent in host tests, so the call is skipped. */
extern void zk_platform_wake(void) __attribute__((weak));

enum {
    ACT_Q = 8,
    BODY_MAX = 768,
    BASE_MAX = 128,
    SLOW_POLL_MS = 30000,
    HTTP_TIMEOUT_MS = 5000,
    /* A forced /api/kiosk poll waits until this long after the previous one started.
     * The scheduled cadence is not delayed. */
    STATUS_FORCE_MIN_MS = 500
};

typedef struct {
    uint32_t seq;
    zk_act_kind_t kind;
    char body[BODY_MAX];
} qitem_t;

typedef struct {
    zk_kiosk_t kiosk;
    int have_kiosk;
    int64_t status_mono_ms;
    int have_mono;
    zk_schedules_t schedules;
    int have_schedules;
    zk_api_state_t api_state;
    zk_soil_doc_t soil_doc;
    int have_soil_doc;
    zk_last_run_t lasts[ZK_MAX_STATIONS];
    int n_lasts;
} store_t;

static pthread_once_t g_once = PTHREAD_ONCE_INIT;
static pthread_mutex_t g_mu;
static pthread_cond_t g_cv; /* poll thread */
static pthread_cond_t g_act_cv; /* action thread */
static pthread_t g_th;
static pthread_t g_act_th;

static store_t g_snap;
static uint32_t g_version;
static uint32_t g_kiosk_gen;
static int g_wall_seen;
static zk_wall_t g_wall_pub;
static int g_stale_seen;
static int g_stale_pub;

static qitem_t g_q[ACT_Q];
static int g_q_head;
static int g_q_len;
static uint32_t g_seq;
static uint32_t g_latest;
static zk_action_result_t g_res;
static int g_force_status;
static int64_t g_status_at; /* monotonic ms when the last /api/kiosk poll started */

static int g_stop;
static int g_running;
static int g_poll_alive;
static int g_act_alive;
static int g_inflight;
static uint32_t g_inflight_seq;
static zk_act_kind_t g_inflight_kind;
static char g_inflight_body[BODY_MAX];
static int g_fixture;
static int g_force_stale; /* shots only */
static int g_force_needs_update; /* shots only */
static int g_allow_writes;
static int g_live_clock;
static char g_base[BASE_MAX];

static int g_wake_r = -1;
static int g_wake_w = -1;

static int64_t mono_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000 + (int64_t)ts.tv_nsec / 1000000;
}

static void mono_deadline(int64_t delta_ms, struct timespec *ts)
{
    clock_gettime(CLOCK_MONOTONIC, ts);
    if (delta_ms < 0) {
        delta_ms = 0;
    }
    ts->tv_sec += delta_ms / 1000;
    ts->tv_nsec += (long)(delta_ms % 1000) * 1000000L;
    if (ts->tv_nsec >= 1000000000L) {
        ts->tv_sec += 1;
        ts->tv_nsec -= 1000000000L;
    }
}

/* Tests override the 2s status cadence. Other polls stay at 30s. */
static int status_poll_ms(void)
{
    const char *e = getenv("ZK_POLL_MS_STATUS");
    char *end = NULL;
    long v;
    if (!e || !e[0]) {
        return 2000;
    }
    v = strtol(e, &end, 10);
    if (end == e || (end && *end) || v < 1 || v > 600000) {
        return 2000;
    }
    return (int)v;
}

static void arm_wake_locked(void)
{
    char b = 1;
    ssize_t n;
    if (g_wake_w < 0) {
        return;
    }
    n = write(g_wake_w, &b, 1);
    (void)n;
}

static void call_platform_wake(void)
{
    void (*fn)(void) = zk_platform_wake;
    if (fn) {
        fn();
    }
}

static void init_sync(void)
{
    pthread_condattr_t attr;
    int fds[2];
    int fl;

    pthread_mutex_init(&g_mu, NULL);
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&g_cv, &attr);
    pthread_cond_init(&g_act_cv, &attr);
    pthread_condattr_destroy(&attr);
    if (pipe(fds) != 0) {
        g_wake_r = -1;
        g_wake_w = -1;
        return;
    }
    fl = fcntl(fds[0], F_GETFL, 0);
    if (fl >= 0) {
        fcntl(fds[0], F_SETFL, fl | O_NONBLOCK);
    }
    fl = fcntl(fds[1], F_GETFL, 0);
    if (fl >= 0) {
        fcntl(fds[1], F_SETFL, fl | O_NONBLOCK);
    }
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);
    g_wake_r = fds[0];
    g_wake_w = fds[1];
}

static void ensure_init(void)
{
    pthread_once(&g_once, init_sync);
}

static void reset_locked(void)
{
    memset(&g_snap, 0, sizeof g_snap);
    g_version = 0;
    g_kiosk_gen = 0;
    g_wall_seen = 0;
    memset(&g_wall_pub, 0, sizeof g_wall_pub);
    g_stale_seen = 0;
    g_stale_pub = 0;
    g_q_head = 0;
    g_q_len = 0;
    g_seq = 0;
    g_latest = 0;
    memset(&g_res, 0, sizeof g_res);
    g_force_status = 0;
    g_status_at = 0;
    g_stop = 0;
    g_running = 0;
    g_poll_alive = 0;
    g_act_alive = 0;
    g_inflight = 0;
    g_inflight_seq = 0;
    g_inflight_body[0] = 0;
    g_fixture = 0;
    g_force_stale = 0;
    g_force_needs_update = 0;
    g_allow_writes = 0;
    g_live_clock = 0;
    g_base[0] = 0;
}

static void remember_kiosk(const zk_kiosk_t *k, int64_t mono)
{
    int changed = !g_snap.have_kiosk || memcmp(&g_snap.kiosk, k, sizeof *k) != 0 ||
                  g_snap.api_state != ZK_API_OK;
    g_snap.kiosk = *k;
    g_snap.have_kiosk = 1;
    g_snap.api_state = ZK_API_OK;
    g_snap.status_mono_ms = mono;
    g_snap.have_mono = 1;
    g_kiosk_gen++;
    if (changed) {
        g_version++;
    }
}

static void remember_schedules(const zk_schedules_t *v)
{
    int changed = !g_snap.have_schedules || memcmp(&g_snap.schedules, v, sizeof *v) != 0;
    g_snap.schedules = *v;
    g_snap.have_schedules = 1;
    if (changed) {
        g_version++;
    }
}

static void remember_soil_locked(const zk_soil_doc_t *doc)
{
    int changed = !g_snap.have_soil_doc || memcmp(&g_snap.soil_doc, doc, sizeof *doc) != 0;
    g_snap.soil_doc = *doc;
    g_snap.have_soil_doc = 1;
    if (changed) {
        g_version++;
    }
}

static void remember_lasts_locked(const zk_last_run_t *lasts, int n)
{
    int changed;
    if (n < 0) {
        n = 0;
    }
    if (n > ZK_MAX_STATIONS) {
        n = ZK_MAX_STATIONS;
    }
    changed = g_snap.n_lasts != n || (n > 0 && memcmp(g_snap.lasts, lasts, sizeof(*lasts) * (size_t)n) != 0);
    memset(g_snap.lasts, 0, sizeof g_snap.lasts);
    if (n > 0 && lasts) {
        memcpy(g_snap.lasts, lasts, sizeof(*lasts) * (size_t)n);
    }
    g_snap.n_lasts = n;
    if (changed) {
        g_version++;
    }
}

static void set_api_state_locked(zk_api_state_t st, int touch_mono)
{
    if (g_snap.api_state != st) {
        g_snap.api_state = st;
        g_version++;
    }
    if (touch_mono) {
        g_snap.status_mono_ms = mono_ms();
        g_snap.have_mono = 1;
    }
}

/* Caller must not hold g_mu. A failed exchange leaves the previous snapshot.
 * *http_st is the HTTP status when the socket conversation finished, else 0. */
static int fetch(char *buf, const char *path, int *http_st)
{
    char base[BASE_MAX];
    int st = 0;
    int rc;

    if (http_st) {
        *http_st = 0;
    }
    pthread_mutex_lock(&g_mu);
    if (g_stop) {
        pthread_mutex_unlock(&g_mu);
        return ZK_ERR_ARG;
    }
    memcpy(base, g_base, sizeof base);
    pthread_mutex_unlock(&g_mu);
    if (!base[0]) {
        return ZK_ERR_ARG;
    }
    rc = zk_http_get(base, path, HTTP_TIMEOUT_MS, buf, ZK_HTTP_MAX_BODY, &st);
    if (http_st) {
        *http_st = st;
    }
    if (rc != ZK_OK) {
        return rc;
    }
    if (st < 200 || st >= 300) {
        return ZK_ERR_HTTP;
    }
    return ZK_OK;
}

static void poll_kiosk(char *buf)
{
    zk_kiosk_t k;
    int http_st = 0;
    int rc;

    rc = fetch(buf, "/api/kiosk", &http_st);
    if (http_st == 404) {
        pthread_mutex_lock(&g_mu);
        set_api_state_locked(ZK_API_NEEDS_UPDATE, 1);
        arm_wake_locked();
        pthread_mutex_unlock(&g_mu);
        call_platform_wake();
        return;
    }
    if (rc != ZK_OK || zk_parse_kiosk(buf, &k) != ZK_OK) {
        pthread_mutex_lock(&g_mu);
        set_api_state_locked(ZK_API_UNREACHABLE, 0);
        arm_wake_locked();
        pthread_mutex_unlock(&g_mu);
        call_platform_wake();
        return;
    }
    pthread_mutex_lock(&g_mu);
    remember_kiosk(&k, mono_ms());
    arm_wake_locked();
    pthread_mutex_unlock(&g_mu);
    zk_diag_live_note_ok(k.version);
    call_platform_wake();
}

static void poll_soil(char *buf)
{
    zk_soil_doc_t doc;
    if (fetch(buf, "/api/soil", NULL) != ZK_OK) {
        return;
    }
    if (zk_parse_soil_doc(buf, &doc) != ZK_OK) {
        return;
    }
    pthread_mutex_lock(&g_mu);
    remember_soil_locked(&doc);
    arm_wake_locked();
    pthread_mutex_unlock(&g_mu);
    call_platform_wake();
}

static void poll_history(char *buf)
{
    zk_last_run_t lasts[ZK_MAX_STATIONS];
    int n;
    if (fetch(buf, "/api/history?limit=50", NULL) != ZK_OK) {
        return;
    }
    n = zk_parse_history_lasts(buf, lasts, ZK_MAX_STATIONS);
    pthread_mutex_lock(&g_mu);
    remember_lasts_locked(lasts, n);
    arm_wake_locked();
    pthread_mutex_unlock(&g_mu);
    call_platform_wake();
}

static void poll_schedules(char *buf)
{
    zk_schedules_t v;
    int http_st = 0;
    if (fetch(buf, "/api/schedules", &http_st) != ZK_OK) {
        return;
    }
    if (zk_parse_schedules(buf, &v) != ZK_OK) {
        return;
    }
    pthread_mutex_lock(&g_mu);
    remember_schedules(&v);
    arm_wake_locked();
    pthread_mutex_unlock(&g_mu);
    call_platform_wake();
}

static int dispatch_action(int allow, const char *base, zk_act_kind_t kind, const char *body, int *http_status)
{
    zk_actions_t a;
    memset(&a, 0, sizeof a);
    a.allow_writes = allow;
    zk_str_copy(a.base, sizeof a.base, base);
    if (http_status) {
        *http_status = 0;
    }
    switch (kind) {
    case ZK_ACT_STOP:
        return zk_action_stop(&a, http_status);
    case ZK_ACT_PAUSE:
        return zk_action_pause(&a, body, http_status);
    case ZK_ACT_RESUME:
        return zk_action_resume(&a, http_status);
    case ZK_ACT_RUN:
        return zk_action_run(&a, body, http_status);
    default:
        return ZK_ERR_ARG;
    }
}

static void publish_result(const qitem_t *job, int code, int http_status, int repoll)
{
    pthread_mutex_lock(&g_mu);
    {
        /* Coalesced submits move g_inflight_seq. The copy in job stays at dequeue. */
        uint32_t seq = job->seq;
        if (g_inflight) {
            seq = g_inflight_seq;
            g_inflight = 0;
            g_inflight_seq = 0;
        }
        if (seq == g_latest) {
            g_res.pending = 0;
            g_res.done = 1;
            g_res.code = code;
            g_res.http_status = http_status;
            g_res.kind = job->kind;
            g_res.seq = seq;
        }
        if (repoll) {
            g_force_status = 1;
            pthread_cond_signal(&g_cv);
        }
        arm_wake_locked();
    }
    pthread_mutex_unlock(&g_mu);
    call_platform_wake();
}

static int act_same(zk_act_kind_t ak, const char *abody, zk_act_kind_t bk, const char *bbody)
{
    if (ak != bk) {
        return 0;
    }
    if (ak == ZK_ACT_PAUSE || ak == ZK_ACT_RUN) {
        if (!abody) {
            abody = "";
        }
        if (!bbody) {
            bbody = "";
        }
        return strcmp(abody, bbody) == 0;
    }
    return ak == ZK_ACT_STOP || ak == ZK_ACT_RESUME;
}

/* A repeat of the queued or in-flight job is not posted again.
 * seq is the submit the UI is waiting on; publish reports that one result. */
static int coalesce_locked(zk_act_kind_t kind, const char *body, uint32_t seq)
{
    int i;
    if (g_inflight && act_same(g_inflight_kind, g_inflight_body, kind, body)) {
        g_inflight_seq = seq;
        return 1;
    }
    for (i = 0; i < g_q_len; i++) {
        qitem_t *it = &g_q[(g_q_head + i) % ACT_Q];
        if (!act_same(it->kind, it->body, kind, body)) {
            continue;
        }
        it->seq = seq;
        return 1;
    }
    return 0;
}

static void run_job(const qitem_t *job);

static void pend_locked(zk_act_kind_t kind, uint32_t seq)
{
    g_res.pending = 1;
    g_res.done = 0;
    g_res.code = 0;
    g_res.http_status = 0;
    g_res.kind = kind;
    g_res.seq = seq;
}

/* POSTs only. Sockets are opened inside zk_actions / zk_http for this thread. */
static void *action_main(void *arg)
{
    (void)arg;
    for (;;) {
        qitem_t job;

        pthread_mutex_lock(&g_mu);
        while (!g_stop && g_q_len == 0) {
            pthread_cond_wait(&g_act_cv, &g_mu);
        }
        if (g_stop) {
            pthread_mutex_unlock(&g_mu);
            break;
        }
        job = g_q[g_q_head];
        g_q_head = (g_q_head + 1) % ACT_Q;
        g_q_len--;
        g_inflight = 1;
        g_inflight_kind = job.kind;
        memcpy(g_inflight_body, job.body, sizeof g_inflight_body);
        g_inflight_seq = job.seq;
        pthread_mutex_unlock(&g_mu);
        run_job(&job);
    }
    return NULL;
}

static void run_job(const qitem_t *job)
{
    char base[BASE_MAX];
    int allow;
    int st = 0;
    int rc;

    pthread_mutex_lock(&g_mu);
    allow = g_allow_writes;
    memcpy(base, g_base, sizeof base);
    pthread_mutex_unlock(&g_mu);
    rc = dispatch_action(allow, base, job->kind, job->body, &st);
    publish_result(job, rc, st, rc == ZK_OK);
}

/* GETs only. Does not dequeue actions and does not share a socket with them. */
static void *worker_main(void *arg)
{
    int status_ms = status_poll_ms();
    int64_t next_status = 0;
    int64_t next_slow = 0;
    char *buf;

    (void)arg;
    buf = (char *)malloc(ZK_HTTP_MAX_BODY);
    if (!buf) {
        return NULL;
    }
    for (;;) {
        int do_status = 0;
        int do_slow = 0;

        pthread_mutex_lock(&g_mu);
        if (g_stop) {
            pthread_mutex_unlock(&g_mu);
            break;
        }
        {
            int64_t now = mono_ms();
            int scheduled = now >= next_status;
            int force_ready = 0;
            if (g_force_status) {
                if (g_status_at <= 0 || now < g_status_at ||
                    (now - g_status_at) >= (int64_t)STATUS_FORCE_MIN_MS) {
                    force_ready = 1;
                }
            }
            if (scheduled || force_ready) {
                g_force_status = 0;
                g_status_at = now;
                do_status = 1;
            } else if (now >= next_slow) {
                do_slow = 1;
            } else {
                int64_t wake_at = next_status < next_slow ? next_status : next_slow;
                int64_t wait_ms;
                struct timespec dl;
                if (g_force_status && g_status_at > 0) {
                    int64_t force_at = g_status_at + (int64_t)STATUS_FORCE_MIN_MS;
                    if (force_at < wake_at) {
                        wake_at = force_at;
                    }
                }
                wait_ms = wake_at - now;
                if (wait_ms < 0) {
                    wait_ms = 0;
                }
                mono_deadline(wait_ms, &dl);
                pthread_cond_timedwait(&g_cv, &g_mu, &dl);
                pthread_mutex_unlock(&g_mu);
                continue;
            }
        }
        pthread_mutex_unlock(&g_mu);

        if (do_status) {
            poll_kiosk(buf);
            next_status = mono_ms() + status_ms;
            continue;
        }
        if (do_slow) {
            poll_soil(buf);
            poll_history(buf);
            poll_schedules(buf);
            next_slow = mono_ms() + SLOW_POLL_MS;
        }
    }
    free(buf);
    return NULL;
}

static int load_named(const char *dir, const char *name, char **out)
{
    char path[768];
    FILE *f;
    long n;
    char *b;
    int wr;

    *out = NULL;
    wr = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (wr < 0 || (size_t)wr >= sizeof path) {
        return ZK_ERR_OVERFLOW;
    }
    f = fopen(path, "rb");
    if (!f) {
        return ZK_ERR_IO;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return ZK_ERR_IO;
    }
    n = ftell(f);
    if (n < 0 || n >= ZK_HTTP_MAX_BODY) {
        fclose(f);
        return ZK_ERR_OVERFLOW;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return ZK_ERR_IO;
    }
    b = (char *)malloc((size_t)n + 1);
    if (!b) {
        fclose(f);
        return ZK_ERR_IO;
    }
    if (n > 0 && fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return ZK_ERR_IO;
    }
    b[n] = 0;
    fclose(f);
    *out = b;
    return ZK_OK;
}

/* fixture_dir wins: never open a socket for a fixture run. */
static void load_fixture(const char *dir)
{
    char *kiosk_b = NULL;
    char *sched_b = NULL;
    zk_kiosk_t kiosk;
    zk_schedules_t schedules;
    int ok_k = 0;
    int ok_sch = 0;
    int64_t mono;

    memset(&kiosk, 0, sizeof kiosk);
    memset(&schedules, 0, sizeof schedules);
    if (load_named(dir, "kiosk.json", &kiosk_b) == ZK_OK && zk_parse_kiosk(kiosk_b, &kiosk) == ZK_OK) {
        ok_k = 1;
    }
    if (load_named(dir, "schedules.json", &sched_b) == ZK_OK && zk_parse_schedules(sched_b, &schedules) == ZK_OK) {
        ok_sch = 1;
    }
    {
        char *soil_b = NULL;
        char *hist_b = NULL;
        zk_soil_doc_t soil;
        zk_last_run_t lasts[ZK_MAX_STATIONS];
        int n_lasts = 0;
        int ok_soil = 0;
        if (load_named(dir, "soil.json", &soil_b) == ZK_OK && zk_parse_soil_doc(soil_b, &soil) == ZK_OK) {
            ok_soil = 1;
        }
        if (load_named(dir, "history.json", &hist_b) == ZK_OK) {
            n_lasts = zk_parse_history_lasts(hist_b, lasts, ZK_MAX_STATIONS);
        }
        mono = mono_ms();
        pthread_mutex_lock(&g_mu);
        if (ok_k) {
            remember_kiosk(&kiosk, mono);
        }
        if (ok_sch) {
            remember_schedules(&schedules);
        }
        if (ok_soil) {
            remember_soil_locked(&soil);
        }
        if (hist_b) {
            remember_lasts_locked(lasts, n_lasts);
        }
        free(soil_b);
        free(hist_b);
    }
    if (ok_k || ok_sch) {
        arm_wake_locked();
    }
    pthread_mutex_unlock(&g_mu);
    if (ok_k || ok_sch) {
        call_platform_wake();
    }
    free(kiosk_b);
    free(sched_b);
}

static void fail_submit(zk_act_kind_t kind, int code)
{
    pthread_mutex_lock(&g_mu);
    g_seq++;
    g_latest = g_seq;
    g_res.pending = 0;
    g_res.done = 1;
    g_res.code = code;
    g_res.http_status = 0;
    g_res.kind = kind;
    g_res.seq = g_seq;
    pthread_mutex_unlock(&g_mu);
}

static int wall_changed(const zk_wall_t *a, const zk_wall_t *b)
{
    /* Minute/second, plus coarser fields so an hour jump that lands on the same mm:ss still counts. */
    return a->ss != b->ss || a->mm != b->mm || a->hh != b->hh || a->d != b->d || a->m != b->m || a->y != b->y;
}

int zk_data_start(const zk_app_t *app)
{
    int fixture;
    int rc;

    ensure_init();
    if (!app) {
        return ZK_ERR_ARG;
    }
    zk_data_stop();
    fixture = app->fixture_dir && app->fixture_dir[0];
    pthread_mutex_lock(&g_mu);
    reset_locked();
    g_allow_writes = app->allow_writes ? 1 : 0;
    g_live_clock = app->live_clock ? 1 : 0;
    if (fixture) {
        g_fixture = 1;
        g_running = 1;
        pthread_mutex_unlock(&g_mu);
        load_fixture(app->fixture_dir);
        return ZK_OK;
    }
    if (!app->api || !app->api[0]) {
        pthread_mutex_unlock(&g_mu);
        return ZK_ERR_ARG;
    }
    if (strlen(app->api) >= sizeof g_base) {
        pthread_mutex_unlock(&g_mu);
        return ZK_ERR_OVERFLOW;
    }
    zk_str_copy(g_base, sizeof g_base, app->api);
    g_fixture = 0;
    g_running = 1;
    g_stop = 0;
    g_poll_alive = 1;
    g_act_alive = 1;
    pthread_mutex_unlock(&g_mu);
    rc = pthread_create(&g_th, NULL, worker_main, NULL);
    if (rc != 0) {
        pthread_mutex_lock(&g_mu);
        g_running = 0;
        g_poll_alive = 0;
        g_act_alive = 0;
        pthread_mutex_unlock(&g_mu);
        return ZK_ERR_IO;
    }
    rc = pthread_create(&g_act_th, NULL, action_main, NULL);
    if (rc != 0) {
        pthread_mutex_lock(&g_mu);
        g_stop = 1;
        g_act_alive = 0;
        pthread_cond_broadcast(&g_cv);
        pthread_cond_broadcast(&g_act_cv);
        pthread_mutex_unlock(&g_mu);
        pthread_join(g_th, NULL);
        pthread_mutex_lock(&g_mu);
        g_poll_alive = 0;
        g_running = 0;
        pthread_mutex_unlock(&g_mu);
        return ZK_ERR_IO;
    }
    return ZK_OK;
}

void zk_data_stop(void)
{
    int poll_alive;
    int act_alive;

    ensure_init();
    pthread_mutex_lock(&g_mu);
    g_stop = 1;
    poll_alive = g_poll_alive;
    act_alive = g_act_alive;
    pthread_cond_broadcast(&g_cv);
    pthread_cond_broadcast(&g_act_cv);
    pthread_mutex_unlock(&g_mu);
    if (poll_alive) {
        pthread_join(g_th, NULL);
    }
    if (act_alive) {
        pthread_join(g_act_th, NULL);
    }
    pthread_mutex_lock(&g_mu);
    g_poll_alive = 0;
    g_act_alive = 0;
    g_running = 0;
    g_q_head = 0;
    g_q_len = 0;
    g_force_status = 0;
    g_inflight = 0;
    g_inflight_seq = 0;
    pthread_mutex_unlock(&g_mu);
}

void zk_data_get(zk_snapshot_t *out)
{
    int64_t now;

    if (!out) {
        return;
    }
    ensure_init();
    now = mono_ms();
    pthread_mutex_lock(&g_mu);
    memset(out, 0, sizeof *out);
    out->kiosk = g_snap.kiosk;
    out->have_kiosk = g_snap.have_kiosk;
    out->schedules = g_snap.schedules;
    out->have_schedules = g_snap.have_schedules;
    out->api_state = g_snap.api_state;
    out->soil_doc = g_snap.soil_doc;
    out->have_soil_doc = g_snap.have_soil_doc;
    memcpy(out->lasts, g_snap.lasts, sizeof out->lasts);
    out->n_lasts = g_snap.n_lasts;
    if (!g_snap.have_mono) {
        out->status_age_s = 1.0e9;
    } else {
        double age = (double)(now - g_snap.status_mono_ms) / 1000.0;
        if (age < 0) {
            age = 0;
        }
        out->status_age_s = age;
    }
    if (g_fixture) {
        out->status_age_s = g_force_stale ? 1.0e9 : 0; /* a canned fixture is never stale */
    }
    out->stale = out->status_age_s > 6.0 ? 1 : 0;
    if (g_force_needs_update) {
        out->api_state = ZK_API_NEEDS_UPDATE;
    }
    if (out->api_state == ZK_API_NEEDS_UPDATE) {
        out->stale = 0;
    }
    if (g_snap.have_kiosk && g_snap.kiosk.has_now) {
        if (g_fixture && !g_live_clock) {
            out->wall = g_snap.kiosk.now;
        } else if (g_snap.have_mono) {
            out->wall = zk_wall_advance(g_snap.kiosk.now, now, g_snap.status_mono_ms);
        } else {
            out->wall = g_snap.kiosk.now;
        }
        if (g_wall_seen && wall_changed(&g_wall_pub, &out->wall)) {
            g_version++;
        }
        g_wall_pub = out->wall;
        g_wall_seen = 1;
    }
    if (g_stale_seen && out->stale != g_stale_pub) {
        g_version++;
    }
    g_stale_pub = out->stale;
    g_stale_seen = 1;
    out->version = g_version;
    out->kiosk_gen = g_kiosk_gen;
    pthread_mutex_unlock(&g_mu);
}

int zk_data_wake_fd(void)
{
    ensure_init();
    return g_wake_r;
}

void zk_data_submit_action(zk_act_kind_t kind, const char *json_body)
{
    qitem_t item;
    int fixture;
    int allow;
    int running;

    ensure_init();
    if (kind != ZK_ACT_STOP && kind != ZK_ACT_PAUSE && kind != ZK_ACT_RESUME && kind != ZK_ACT_RUN) {
        fail_submit(kind, ZK_ERR_ARG);
        return;
    }
    if (json_body && strlen(json_body) >= BODY_MAX) {
        fail_submit(kind, ZK_ERR_OVERFLOW);
        return;
    }
    memset(&item, 0, sizeof item);
    item.kind = kind;
    zk_str_copy(item.body, sizeof item.body, json_body);

    pthread_mutex_lock(&g_mu);
    g_seq++;
    item.seq = g_seq;
    g_latest = g_seq;
    fixture = g_fixture;
    allow = g_allow_writes;
    running = g_running;
    if (!running) {
        g_res.pending = 0;
        g_res.done = 1;
        g_res.code = ZK_ERR_ARG;
        g_res.http_status = 0;
        g_res.kind = kind;
        g_res.seq = g_seq;
        pthread_mutex_unlock(&g_mu);
        return;
    }
    if (fixture) {
        pthread_mutex_unlock(&g_mu);
        {
            int st = 0;
            int rc;
            /* Writes in fixture mode succeed locally. There is no base and no socket. */
            if (allow) {
                rc = ZK_OK;
            } else {
                rc = dispatch_action(0, "", kind, item.body, &st);
            }
            publish_result(&item, rc, st, 0);
        }
        return;
    }
    if (coalesce_locked(kind, item.body, item.seq)) {
        pend_locked(kind, item.seq);
        pthread_mutex_unlock(&g_mu);
        return;
    }
    if (g_q_len >= ACT_Q) {
        g_res.pending = 0;
        g_res.done = 1;
        g_res.code = ZK_ERR_OVERFLOW;
        g_res.http_status = 0;
        g_res.kind = kind;
        g_res.seq = g_seq;
        pthread_mutex_unlock(&g_mu);
        return;
    }
    g_q[(g_q_head + g_q_len) % ACT_Q] = item;
    g_q_len++;
    pend_locked(kind, item.seq);
    pthread_cond_signal(&g_act_cv);
    pthread_mutex_unlock(&g_mu);
}

void zk_data_action_result(zk_action_result_t *out)
{
    if (!out) {
        return;
    }
    ensure_init();
    pthread_mutex_lock(&g_mu);
    *out = g_res;
    pthread_mutex_unlock(&g_mu);
}

void zk_data_debug_force_stale(int on)
{
    pthread_mutex_lock(&g_mu);
    g_force_stale = on ? 1 : 0;
    pthread_mutex_unlock(&g_mu);
}

void zk_data_debug_force_needs_update(int on)
{
    pthread_mutex_lock(&g_mu);
    g_force_needs_update = on ? 1 : 0;
    g_version++;
    pthread_mutex_unlock(&g_mu);
}
