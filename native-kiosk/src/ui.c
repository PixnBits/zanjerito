#include "ui.h"

#include "data.h"
#include "platform.h"
#include "zk_actions.h"
#include "zk_copy.h"
#include "zk_diag.h"
#include "zk_flow.h"
#include "zk_layout.h"
#include "zk_model.h"
#include "zk_repaint.h"
#include "zk_soilcfg.h"
#include "zk_syspower.h"
#include "zk_text.h"

#include "generated/zk_fonts.h"
#include "generated/zk_icons.h"

#include "src/core/lv_refr_private.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Direction C. Flat fills, 2 px borders, no shadow. Label backgrounds stay
 * transparent so the card shows through; that is glyph coverage, not a scrim. */

enum {
    COL_SAND = 0xFBECD6,
    COL_CREAM = 0xFFFAEE,
    COL_EDGE = 0xEEDDC3,
    COL_TILE = 0xFCF5E6,
    COL_LINE = 0xD9C3A0,
    COL_DIM = 0xF3E1C4,
    COL_INK = 0x4A2F12,
    COL_TEXT = 0x3A2A1F,
    COL_MUTED = 0x6E5A45,
    COL_LABEL = 0x7A5A3A,
    COL_TERRA = 0xD26A43,
    COL_TERRA_INK = 0xB04F2C,
    COL_ERR = 0xA8432A,
    COL_TEAL = 0x0F6E6C,
    COL_TEAL_INK = 0x1F6A64,
    COL_PLUM = 0x4E3F63,
    COL_PLUM_INK = 0xF3EEF8,
    COL_PLUM_MUT = 0xD9CFE6,
    /* Scale ticks on the plum hero. Dimmer than COL_PLUM_MUT, still light on plum. */
    COL_PLUM_DIM = 0xC4B6D4,
    COL_STOP = 0xB5361A,
    COL_BAND = 0x7C2411,
    COL_WHITE = 0xFFFFFF,
    COL_TRACK = 0xE3D0B3,
    COL_STALE = 0xBFAE97,
    COL_ON_TRACK = 0x3F8B89,
    COL_ON_FILL = 0xBFEDE6
};

enum { HIT_N = ZK_TARGET_POWER_CONFIRM + 1, TG_MAX = 24, DIAG_ROWS = 11 };

typedef struct {
    lv_obj_t *hero;
    lv_obj_t *h_label;
    lv_obj_t *h_head;
    lv_obj_t *h_time;
    lv_obj_t *h_sub;
    lv_obj_t *warn;
    lv_obj_t *rain;
    lv_obj_t *rain_tx;
    lv_obj_t *rain_meter;
    lv_obj_t *rain_fill;
    lv_obj_t *rain_0;
    lv_obj_t *rain_1;
    lv_obj_t *tile[ZK_MAX_SHOWN];
    lv_obj_t *title[ZK_MAX_SHOWN];
    lv_obj_t *title_ln[ZK_MAX_SHOWN];
    lv_obj_t *title_rest[ZK_MAX_SHOWN];
    lv_obj_t *drop[ZK_MAX_SHOWN];
    lv_obj_t *slot[ZK_MAX_SHOWN];
    lv_obj_t *bar[ZK_MAX_SHOWN];
    lv_obj_t *fill[ZK_MAX_SHOWN];
    lv_obj_t *slot_tx[ZK_MAX_SHOWN];
    lv_obj_t *sched_btn;
    lv_obj_t *sched_ic;
    lv_obj_t *sched_tx;
    lv_obj_t *pause;
    lv_obj_t *pause_ic;
    lv_obj_t *pause_tx;
    lv_obj_t *stop;
    lv_obj_t *stop_ic;
    lv_obj_t *stop_tx;
    lv_obj_t *sheet;
    lv_obj_t *s_label;
    lv_obj_t *s_title;
    lv_obj_t *s_time;
    lv_obj_t *s_body;
    lv_obj_t *minus;
    lv_obj_t *minus_bar;
    lv_obj_t *minus_tx;
    lv_obj_t *plus;
    lv_obj_t *plus_h;
    lv_obj_t *plus_v;
    lv_obj_t *plus_tx;
    lv_obj_t *value_box;
    lv_obj_t *value;
    lv_obj_t *cancel;
    lv_obj_t *cancel_tx;
    lv_obj_t *run;
    lv_obj_t *run_ic;
    lv_obj_t *run_tx;
    lv_obj_t *stop_all;
    lv_obj_t *stop_all_ic;
    lv_obj_t *stop_all_tx;
    lv_obj_t *ok;
    lv_obj_t *ok_tx;
    lv_obj_t *sched;
    lv_obj_t *sc_label;
    lv_obj_t *sc_name[2];
    lv_obj_t *sc_name2[2];
    lv_obj_t *sc_meta[2];
    lv_obj_t *sc_note;
    lv_obj_t *sc_empty;
    lv_obj_t *sc_empty_body;
    lv_obj_t *next;
    lv_obj_t *next_tx;
    lv_obj_t *diag_btn;
    lv_obj_t *diag_tx;
    lv_obj_t *details;
    lv_obj_t *details_tx;
    lv_obj_t *diag;
    lv_obj_t *diag_title;
    lv_obj_t *diag_k[DIAG_ROWS];
    lv_obj_t *diag_v[DIAG_ROWS];
    lv_obj_t *restart;
    lv_obj_t *restart_tx;
    lv_obj_t *shutdown;
    lv_obj_t *shutdown_tx;
    lv_obj_t *confirm;
    lv_obj_t *confirm_tx;
    lv_obj_t *hit[HIT_N];
    int n_tiles;
} widgets_t;

typedef struct {
    int valid;
    int screen;
    int unreach;
    int phase;
    int paused;
    int style;
    int overlap;
    int run_tile;
    int minutes;
    int rain_on;
    char rain_text[72];
    char slots[ZK_MAX_SHOWN][96];
    char time_line[96];
    int n_stations;
} frame_t;

enum { LAB_TRACK_MAX = 96, LAB_ID_STORE = 32 };

typedef struct {
    char id[LAB_ID_STORE];
    lv_obj_t *obj;
    int clamped;
} lab_slot_t;

static widgets_t g_w;
static lab_slot_t g_labs[LAB_TRACK_MAX];
static int g_nlabs;
static int g_lab_overflow;
static const char *g_mark_id;
static int g_mark_clamped;
static char g_idbuf[LAB_ID_STORE];

static zk_app_t g_app;
static char g_fix[512];
static lv_display_t *g_disp;
static int g_built;
static int g_ready;
static int g_override = -1;
static int g_pressed;
static enum zk_screen g_screen;
static enum zk_screen g_under;
static int g_sched_i;
static int g_station;
static int g_minutes = 10;
static int g_min_key = -999;
static int g_paused;
static zk_snapshot_t g_snap;
static zk_view_t g_view;
static zk_layout_in g_lin;
static zk_target g_tg[TG_MAX];
static int g_ntg;
static zk_stop_flow_t g_stop;
static int g_stop_hold = -1;
static int64_t g_last_tap;
static int g_power_sent;
static uint32_t g_seen_seq;
static int g_seen_ok;
static uint32_t g_ack_gen;
static int g_confirmed_reachable;
static int g_have_prev_flags;
static int g_prev_paused;
static int g_prev_unreach;
static zk_wall_t g_confirmed_at;
static int g_has_confirmed_at;
static int g_retry_pulse;
static int g_rain_yield;
static int64_t g_idle_from;
static int g_idle_ready;
static int g_minutes_hold = -1;
static int g_sched_hold = -1;
static frame_t g_prev;
static zk_soil_cfg_t g_soil;

static uint8_t g_oct44[44 * 44];
static uint8_t g_oct40[40 * 40];
static uint8_t g_play30[30 * 30];
static uint8_t g_play28[28 * 28];
static uint8_t g_drop20[20 * 20];
static uint8_t g_warn22[22 * 22];
static uint8_t g_cal28[28 * 28];
static uint8_t g_back28[28 * 28];
static lv_image_dsc_t g_oct44_dsc;
static lv_image_dsc_t g_oct40_dsc;
static lv_image_dsc_t g_play30_dsc;
static lv_image_dsc_t g_play28_dsc;
static lv_image_dsc_t g_drop20_dsc;
static lv_image_dsc_t g_warn_dsc;
static lv_image_dsc_t g_cal28_dsc;
static lv_image_dsc_t g_back28_dsc;

static lv_color_t hex(uint32_t c)
{
    return lv_color_hex(c);
}

static uint32_t darker(uint32_t c)
{
    int r = (int)((c >> 16) & 255u) * 3 / 4;
    int g = (int)((c >> 8) & 255u) * 3 / 4;
    int b = (int)(c & 255u) * 3 / 4;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void copy_cap(char *dst, size_t cap, const char *src)
{
    if (!dst || cap == 0) {
        return;
    }
    zk_utf8_ncopy(dst, cap, src, src ? strlen(src) : 0);
}

static void tracks_reset(void)
{
    g_nlabs = 0;
    g_lab_overflow = 0;
    g_mark_id = NULL;
    g_mark_clamped = 0;
}

static void mark_lab(const char *id, int clamped)
{
    g_mark_id = id;
    g_mark_clamped = clamped;
}

static void mark_lab_n(const char *prefix, int n, int clamped)
{
    snprintf(g_idbuf, sizeof g_idbuf, "%s%d", prefix, n);
    mark_lab(g_idbuf, clamped);
}

static void remember(lv_obj_t *lb)
{
    lab_slot_t *s;
    if (g_nlabs >= LAB_TRACK_MAX) {
        g_lab_overflow = 1;
        g_mark_id = NULL;
        g_mark_clamped = 0;
        return;
    }
    s = &g_labs[g_nlabs++];
    if (g_mark_id) {
        copy_cap(s->id, sizeof s->id, g_mark_id);
    } else {
        snprintf(s->id, sizeof s->id, "l%d", g_nlabs - 1);
    }
    s->obj = lb;
    s->clamped = g_mark_clamped;
    g_mark_id = NULL;
    g_mark_clamped = 0;
}

static void set_tracked(lv_obj_t *lb, const char *text, int clamped)
{
    int i;
    const char *cur;
    if (!lb) {
        return;
    }
    if (!text) {
        text = "";
    }
    cur = lv_label_get_text(lb);
    if (!cur || strcmp(cur, text) != 0) {
        lv_label_set_text(lb, text);
    }
    for (i = 0; i < g_nlabs; i++) {
        if (g_labs[i].obj == lb) {
            g_labs[i].clamped = clamped;
            return;
        }
    }
}

static void show(lv_obj_t *o, int on)
{
    if (!o) {
        return;
    }
    if (on) {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

static void clickable(lv_obj_t *o, int on)
{
    if (!o) {
        return;
    }
    if (on) {
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    }
}

static void flat(lv_obj_t *o)
{
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
}

static void paint_box(lv_obj_t *o, uint32_t bg, uint32_t border, int width, int radius, lv_border_side_t side)
{
    if (!o) {
        return;
    }
    lv_obj_set_style_bg_color(o, hex(bg), 0);
    lv_obj_set_style_bg_color(o, hex(bg), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_border_side(o, side, 0);
    lv_obj_set_style_border_side(o, side, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(o, width, 0);
    lv_obj_set_style_border_width(o, width, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(o, hex(border), 0);
    lv_obj_set_style_border_color(o, hex(darker(border)), LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(o, width > 0 ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}

static void place(lv_obj_t *o, int x, int y, int w, int h)
{
    if (!o) {
        return;
    }
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
}

static lv_obj_t *make_box(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    flat(o);
    return o;
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lb = lv_label_create(parent);
    lv_obj_set_style_bg_opa(lb, LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_font(lb, font, 0);
    lv_obj_set_style_text_color(lb, hex(color), 0);
    lv_obj_set_style_text_opa(lb, LV_OPA_COVER, 0);
    lv_obj_set_style_text_line_space(lb, 0, 0);
    lv_label_set_long_mode(lb, LV_LABEL_LONG_WRAP);
    lv_obj_remove_flag(lb, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    remember(lb);
    return lb;
}

/* Hanging ink for a running title. The logical string stays on the tracked title. */
static lv_obj_t *make_quiet_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lb = lv_label_create(parent);
    lv_obj_set_style_bg_opa(lb, LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_font(lb, font, 0);
    lv_obj_set_style_text_color(lb, hex(color), 0);
    lv_obj_set_style_text_opa(lb, LV_OPA_COVER, 0);
    lv_obj_set_style_text_line_space(lb, 0, 0);
    lv_label_set_long_mode(lb, LV_LABEL_LONG_CLIP);
    lv_obj_remove_flag(lb, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return lb;
}

static void recolor(lv_obj_t *im, uint32_t color)
{
    if (!im) {
        return;
    }
    lv_obj_set_style_image_recolor(im, hex(color), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_opa(im, LV_OPA_TRANSP, 0);
}

static void blit_a8(const lv_image_dsc_t *src, int dw, int dh, uint8_t *dst, lv_image_dsc_t *out)
{
    int sw;
    int sh;
    int y;
    int x;
    memset(out, 0, sizeof *out);
    if (!src || !src->data || dw < 1 || dh < 1) {
        return;
    }
    sw = (int)src->header.w;
    sh = (int)src->header.h;
    if (sw < 1 || sh < 1) {
        return;
    }
    for (y = 0; y < dh; y++) {
        int sy = y * sh / dh;
        const uint8_t *row = src->data + (size_t)sy * (size_t)src->header.stride;
        for (x = 0; x < dw; x++) {
            dst[(size_t)y * (size_t)dw + (size_t)x] = row[x * sw / dw];
        }
    }
    out->header.magic = LV_IMAGE_HEADER_MAGIC;
    out->header.cf = LV_COLOR_FORMAT_A8;
    out->header.w = (uint16_t)dw;
    out->header.h = (uint16_t)dh;
    out->header.stride = (uint16_t)dw;
    out->data_size = (uint32_t)(dw * dh);
    out->data = dst;
}

/* Spec overlap mark: 22 px outline triangle + bang (viewBox 24, stroke 2). */
static const uint8_t k_warn22[22 * 22] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x19, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x0b, 0xdf, 0xe2, 0x0b, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x82, 0xff, 0xff, 0x82, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x1c, 0xf6, 0xf7, 0xf7, 0xf6, 0x1c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa5, 0xff,
    0x81, 0x83, 0xff, 0xa4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0xfe, 0xe3, 0x09, 0x0a,
    0xe4, 0xfe, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0xc8, 0xff, 0x5b, 0x00, 0x00, 0x5d, 0xff,
    0xc4, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x5a, 0xff, 0xc7, 0x01, 0xa3, 0xa1, 0x01, 0xc9, 0xff, 0x59,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x09,
    0xe2, 0xfe, 0x36, 0x02, 0xff, 0xff, 0x02, 0x37, 0xfe, 0xe1, 0x08, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7c, 0xff, 0xa2,
    0x00, 0x03, 0xff, 0xff, 0x02, 0x00, 0xa4, 0xff, 0x7b, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1a, 0xf5, 0xf5, 0x1b, 0x00, 0x03,
    0xff, 0xff, 0x02, 0x00, 0x1c, 0xf6, 0xf5, 0x19, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xa0, 0xff, 0x7c, 0x00, 0x00, 0x03, 0xff, 0xff,
    0x02, 0x00, 0x00, 0x7e, 0xff, 0x9e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x33, 0xfe, 0xe1, 0x09, 0x00, 0x00, 0x02, 0xfe, 0xfd, 0x02, 0x00,
    0x00, 0x09, 0xe3, 0xfd, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc1,
    0xff, 0x58, 0x00, 0x00, 0x00, 0x00, 0x84, 0x83, 0x00, 0x00, 0x00, 0x00,
    0x59, 0xff, 0xc1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x55, 0xff, 0xc4, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xa3, 0xa1, 0x00, 0x00, 0x00, 0x00, 0x01, 0xc4,
    0xff, 0x52, 0x00, 0x00, 0x00, 0x06, 0xdf, 0xfe, 0x33, 0x00, 0x00, 0x00,
    0x00, 0x01, 0xf1, 0xf0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x36, 0xfe, 0xde,
    0x06, 0x00, 0x00, 0x78, 0xff, 0xb5, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
    0x51, 0x51, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0xb7, 0xff, 0x76, 0x00,
    0x05, 0xf1, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xf1, 0x05, 0x05, 0x9e,
    0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0,
    0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0xc0, 0x87, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00
};

static void build_warn(void)
{
    memcpy(g_warn22, k_warn22, sizeof g_warn22);
    memset(&g_warn_dsc, 0, sizeof g_warn_dsc);
    g_warn_dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    g_warn_dsc.header.cf = LV_COLOR_FORMAT_A8;
    g_warn_dsc.header.w = 22;
    g_warn_dsc.header.h = 22;
    g_warn_dsc.header.stride = 22;
    g_warn_dsc.data_size = 22 * 22;
    g_warn_dsc.data = g_warn22;
}

static lv_obj_t *make_icon(lv_obj_t *parent, const void *src)
{
    lv_obj_t *im = lv_image_create(parent);
    lv_image_set_src(im, src);
    recolor(im, COL_INK);
    lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return im;
}

static void on_click(lv_event_t *e);

static void listen(lv_obj_t *o)
{
    lv_obj_add_event_cb(o, on_click, LV_EVENT_CLICKED, NULL);
}

typedef struct {
    const lv_font_t *font;
    int32_t ls;
} fit_u_t;

static int fit_width(const char *text, size_t nbytes, void *user)
{
    fit_u_t *u = user;
    if (!text || !u || !u->font) {
        return 0;
    }
    return (int)lv_text_get_width(text, (uint32_t)nbytes, u->font, u->ls);
}

static int fit_wrapped(char *dst, size_t cap, const char *src, const lv_font_t *font, int ls, int first_w,
                       int rest_w, int max_lines, int force_breaks, int *nlines_out);
static void ellipsize_line(char *dst, size_t cap, const char *src, const lv_font_t *font, int ls, int max_w);

static int text_px(const char *text, const lv_font_t *font, int ls)
{
    if (!text || !font) {
        return 0;
    }
    return (int)lv_text_get_width(text, (uint32_t)strlen(text), font, ls);
}

/* 1 when the stored string was end-cut. The cut is on a word boundary unless
 * one word is wider than the line. */
static int fit_text(char *dst, size_t cap, const char *src, const lv_font_t *font, int ls, int width, int lines)
{
    if (!dst || cap == 0) {
        return 0;
    }
    dst[0] = 0;
    if (!src) {
        src = "";
    }
    if (!font || width < 1 || lines < 1) {
        copy_cap(dst, cap, src);
        return 0;
    }
    if (lines <= 1) {
        if (text_px(src, font, ls) <= width && !strchr(src, '\n')) {
            copy_cap(dst, cap, src);
            return 0;
        }
        ellipsize_line(dst, cap, src, font, ls, width);
        return strstr(dst, ZK_TEXT_ELLIPSIS) != NULL;
    }
    return fit_wrapped(dst, cap, src, font, ls, width, width, lines, 1, NULL);
}

static void text_color(lv_obj_t *lb, uint32_t color)
{
    if (lb) {
        lv_obj_set_style_text_color(lb, hex(color), 0);
    }
}

static void use_font(lv_obj_t *lb, const lv_font_t *font, int ls)
{
    if (!lb) {
        return;
    }
    lv_obj_set_style_text_font(lb, font, 0);
    lv_obj_set_style_text_letter_space(lb, ls, 0);
}

static int text_width(lv_obj_t *lb)
{
    const char *t;
    const lv_font_t *f;
    int32_t ls;
    if (!lb) {
        return 0;
    }
    t = lv_label_get_text(lb);
    f = lv_obj_get_style_text_font(lb, LV_PART_MAIN);
    ls = lv_obj_get_style_text_letter_space(lb, LV_PART_MAIN);
    if (!t || !f) {
        return 0;
    }
    return (int)lv_text_get_width(t, (uint32_t)strlen(t), f, ls);
}

static uint32_t utf8_next(const char *s, uint32_t i)
{
    unsigned char c;
    if (!s || !s[i]) {
        return i;
    }
    c = (unsigned char)s[i];
    if (c < 0x80) {
        return i + 1;
    }
    if ((c & 0xE0) == 0xC0 && s[i + 1]) {
        return i + 2;
    }
    if ((c & 0xF0) == 0xE0 && s[i + 1] && s[i + 2]) {
        return i + 3;
    }
    if ((c & 0xF8) == 0xF0 && s[i + 1] && s[i + 2] && s[i + 3]) {
        return i + 4;
    }
    return i + 1;
}

/* Bytes of the next line inside s[0, nbytes) that fit in max_w.
 * Breaks on the last space that fits. A word wider than the line breaks
 * on a character boundary. Returns at least one character when nbytes > 0
 * so the caller always advances. */
static uint32_t wrap_line(const char *s, uint32_t nbytes, const lv_font_t *font, int ls, int max_w)
{
    uint32_t i = 0;
    uint32_t last_space = 0;
    uint32_t last_fit = 0;
    int have_space = 0;
    if (!s || nbytes == 0 || !font || max_w < 1) {
        return 0;
    }
    while (i < nbytes && s[i]) {
        uint32_t n;
        int w;
        if (s[i] == '\n') {
            return i;
        }
        n = utf8_next(s, i);
        if (n == i || n > nbytes) {
            break;
        }
        w = (int)lv_text_get_width(s, n, font, ls);
        if (w > max_w) {
            if (have_space && last_space > 0) {
                return last_space;
            }
            if (last_fit > 0) {
                return last_fit;
            }
            return n;
        }
        last_fit = n;
        if (s[n - 1] == ' ') {
            last_space = n;
            have_space = 1;
        }
        i = n;
    }
    return i > 0 ? i : 0;
}

/* The space that ends a line is the break. When it did not fit on that line,
 * the next line must not draw it. */
static const char *skip_break_space(const char *p)
{
    if (!p) {
        return "";
    }
    while (*p == ' ') {
        p++;
    }
    return p;
}

/* One line, word-boundary ellipsis. A single word wider than the line uses
 * a character ellipsis. Does not call fit_wrapped. */
static void ellipsize_line(char *dst, size_t cap, const char *src, const lv_font_t *font, int ls, int max_w)
{
    char buf[512];
    char cand[512];
    const char *p;
    const char *start;
    size_t best = 0;
    size_t o = 0;
    int any = 0;
    if (!dst || cap == 0) {
        return;
    }
    dst[0] = 0;
    if (!src || !font || max_w < 1) {
        return;
    }
    for (; src[o] && o + 1 < sizeof buf; o++) {
        buf[o] = (src[o] == '\n') ? ' ' : src[o];
    }
    buf[o] = 0;
    p = buf;
    while (*p == ' ') {
        p++;
    }
    if (!*p) {
        return;
    }
    if (text_px(p, font, ls) <= max_w) {
        copy_cap(dst, cap, p);
        return;
    }
    start = p;
    while (*p) {
        const char *q = p;
        size_t n;
        while (*q && *q != ' ') {
            q++;
        }
        n = (size_t)(q - start);
        if (n + ZK_TEXT_ELLIPSIS_LEN + 1 >= sizeof cand) {
            break;
        }
        memcpy(cand, start, n);
        memcpy(cand + n, ZK_TEXT_ELLIPSIS, ZK_TEXT_ELLIPSIS_LEN);
        cand[n + ZK_TEXT_ELLIPSIS_LEN] = 0;
        if (text_px(cand, font, ls) <= max_w) {
            best = n;
            any = 1;
        } else {
            break;
        }
        while (*q == ' ') {
            q++;
        }
        p = q;
    }
    if (any && best > 0 && best + ZK_TEXT_ELLIPSIS_LEN < cap) {
        memcpy(dst, start, best);
        memcpy(dst + best, ZK_TEXT_ELLIPSIS, ZK_TEXT_ELLIPSIS_LEN);
        dst[best + ZK_TEXT_ELLIPSIS_LEN] = 0;
        return;
    }
    {
        const char *q = start;
        char word[512];
        size_t wn;
        fit_u_t u;
        while (*q && *q != ' ') {
            q++;
        }
        wn = (size_t)(q - start);
        if (wn >= sizeof word) {
            wn = sizeof word - 1;
        }
        memcpy(word, start, wn);
        word[wn] = 0;
        if (text_px(word, font, ls) > max_w) {
            u.font = font;
            u.ls = ls;
            if (zk_text_fit(dst, cap, word, max_w, fit_width, &u) != 0) {
                dst[0] = 0;
            }
            return;
        }
        if (text_px(ZK_TEXT_ELLIPSIS, font, ls) <= max_w) {
            copy_cap(dst, cap, ZK_TEXT_ELLIPSIS);
        }
    }
}

static void append_chars(char *dst, size_t cap, size_t *used, const char *s, uint32_t n)
{
    uint32_t i = 0;
    if (!dst || !used || cap == 0) {
        return;
    }
    if (!s) {
        dst[*used] = 0;
        return;
    }
    while (i < n && s[i]) {
        uint32_t next = utf8_next(s, i);
        uint32_t take;
        if (next <= i || next > n) {
            break;
        }
        take = next - i;
        if (*used + take + 1 > cap) {
            break;
        }
        memcpy(dst + *used, s + i, take);
        *used += take;
        i = next;
    }
    dst[*used] = 0;
}

/* Visual lines. Spaced wraps stay in the original string unless force_breaks
 * or the line widths differ. A word wider than its line gets a newline.
 * Ellipsis is a whole word, or a character cut when that one word is wider
 * than the line. Returns 1 when the ellipsis was used. */
static int fit_wrapped(char *dst, size_t cap, const char *src, const lv_font_t *font, int ls, int first_w, int rest_w,
                       int max_lines, int force_breaks, int *nlines_out)
{
    enum { SEG_MAX = 8 };
    struct {
        uint32_t off;
        uint32_t n;
        int hard;
    } seg[SEG_MAX];
    const char *p;
    int nlines = 0;
    int overflow = 0;
    int any_hard = 0;
    int i;
    if (!dst || cap == 0) {
        return 0;
    }
    dst[0] = 0;
    if (!src) {
        src = "";
    }
    if (!font || max_lines < 1 || first_w < 1) {
        copy_cap(dst, cap, src);
        if (nlines_out) {
            *nlines_out = src[0] ? 1 : 0;
        }
        return 0;
    }
    if (rest_w < 1) {
        rest_w = first_w;
    }
    if (max_lines > SEG_MAX) {
        max_lines = SEG_MAX;
    }
    p = src;
    while (*p && nlines < max_lines) {
        int w = nlines == 0 ? first_w : rest_w;
        uint32_t adv;
        while (*p == '\n') {
            p++;
        }
        if (!*p) {
            break;
        }
        if (w < 1) {
            w = first_w;
        }
        adv = wrap_line(p, (uint32_t)strlen(p), font, ls, w);
        if (adv == 0) {
            break;
        }
        seg[nlines].off = (uint32_t)(p - src);
        seg[nlines].n = adv;
        seg[nlines].hard = (p[adv] != '\0' && p[adv] != '\n' && p[adv - 1] != ' ') ? 1 : 0;
        any_hard |= seg[nlines].hard;
        p += adv;
        p = skip_break_space(p);
        if (*p == '\n') {
            p++;
            p = skip_break_space(p);
        }
        nlines++;
    }
    overflow = *p != '\0';
    if (nlines < 1) {
        copy_cap(dst, cap, src);
        if (nlines_out) {
            *nlines_out = src[0] ? 1 : 0;
        }
        return 0;
    }
    if (!overflow && !any_hard && !force_breaks && (first_w == rest_w || nlines <= 1)) {
        copy_cap(dst, cap, src);
        if (nlines_out) {
            *nlines_out = nlines;
        }
        return 0;
    }
    {
        size_t used = 0;
        int clamped = 0;
        for (i = 0; i < nlines; i++) {
            const char *s = src + seg[i].off;
            uint32_t n = seg[i].n;
            char ell[512];
            int last = (i == nlines - 1);
            if (last && overflow) {
                int w = nlines <= 1 ? first_w : rest_w;
                ellipsize_line(ell, sizeof ell, s, font, ls, w);
                s = ell;
                n = (uint32_t)strlen(ell);
                clamped = 1;
            } else {
                while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\n')) {
                    n--;
                }
            }
            if (i > 0 && used + 1 < cap) {
                dst[used++] = '\n';
                dst[used] = 0;
            }
            append_chars(dst, cap, &used, s, n);
        }
        if (nlines_out) {
            *nlines_out = nlines;
        }
        return clamped;
    }
}

/* 1 when src word-wraps into max_lines. A word wider than its line fails.
 * One fitting line, or keep_src with equal line widths, copies src unchanged
 * so LVGL wraps at the same spaces. Otherwise those spaces become newlines. */
static int wrap_words(char *dst, size_t cap, const char *src, const lv_font_t *font, int first_w, int rest_w,
                      int max_lines, int keep_src, int *nlines_out)
{
    const char *p;
    char buf[384];
    size_t used = 0;
    int nlines = 0;
    if (nlines_out) {
        *nlines_out = 0;
    }
    if (!dst || cap == 0) {
        return 0;
    }
    dst[0] = 0;
    if (!src || !src[0]) {
        return 1;
    }
    if (!font || max_lines < 1 || first_w < 1) {
        return 0;
    }
    if (rest_w < 1) {
        rest_w = first_w;
    }
    p = src;
    buf[0] = 0;
    while (*p) {
        int w = nlines == 0 ? first_w : rest_w;
        uint32_t i = 0;
        uint32_t last_space = 0;
        uint32_t nbytes = (uint32_t)strlen(p);
        int have_space = 0;
        uint32_t adv;
        uint32_t ncopy;
        if (nlines >= max_lines) {
            return 0;
        }
        while (i < nbytes && p[i] && p[i] != '\n') {
            uint32_t n = utf8_next(p, i);
            int lw;
            if (n <= i || n > nbytes) {
                return 0;
            }
            lw = (int)lv_text_get_width(p, n, font, 0);
            if (lw > w) {
                if (have_space && last_space > 0) {
                    break;
                }
                /* The word fits. The space after it does not. Still a word break. */
                if (i > 0 && p[i] == ' ') {
                    break;
                }
                return 0;
            }
            if (p[n - 1] == ' ') {
                last_space = n;
                have_space = 1;
            }
            i = n;
        }
        adv = i;
        if (have_space && i < nbytes && p[i] && p[i] != '\n') {
            adv = last_space;
        }
        if (adv == 0) {
            return 0;
        }
        ncopy = adv;
        while (ncopy > 0 && p[ncopy - 1] == ' ') {
            ncopy--;
        }
        if (nlines > 0) {
            if (used + 1 >= sizeof buf) {
                return 0;
            }
            buf[used++] = '\n';
        }
        if (used + ncopy >= sizeof buf) {
            return 0;
        }
        memcpy(buf + used, p, ncopy);
        used += ncopy;
        buf[used] = 0;
        p += adv;
        p = skip_break_space(p);
        if (*p == '\n') {
            p++;
            p = skip_break_space(p);
        }
        nlines++;
    }
    if (nlines < 1) {
        return 0;
    }
    if (nlines <= 1 || (keep_src && first_w == rest_w)) {
        copy_cap(dst, cap, src);
    } else {
        copy_cap(dst, cap, buf);
    }
    if (nlines_out) {
        *nlines_out = nlines;
    }
    return 1;
}

/* Longest prefix that fits. Does not retreat to a space, so the next word
 * continues on a line that broke in the middle of the previous word. */
static uint32_t wrap_fill_line(const char *s, uint32_t nbytes, const lv_font_t *font, int max_w)
{
    uint32_t i = 0;
    uint32_t last_fit = 0;
    if (!s || nbytes == 0 || !font || max_w < 1) {
        return 0;
    }
    while (i < nbytes && s[i]) {
        uint32_t n;
        int w;
        if (s[i] == '\n') {
            return i;
        }
        n = utf8_next(s, i);
        if (n == i || n > nbytes) {
            break;
        }
        w = (int)lv_text_get_width(s, n, font, 0);
        if (w > max_w) {
            if (last_fit > 0) {
                return last_fit;
            }
            return n;
        }
        last_fit = n;
        i = n;
    }
    return i > 0 ? i : 0;
}

/* Character breaks, no ellipsis. Used only when a single word is wider than the
 * line at the floor size. Each line stays full: the rest of that word and the
 * following words continue on it. */
static int wrap_chars(char *dst, size_t cap, const char *src, const lv_font_t *font, int first_w, int rest_w,
                      int max_lines, int *nlines_out)
{
    const char *p;
    char buf[384];
    size_t used = 0;
    int nlines = 0;
    if (nlines_out) {
        *nlines_out = 0;
    }
    if (!dst || cap == 0) {
        return 0;
    }
    dst[0] = 0;
    if (!src || !src[0]) {
        return 1;
    }
    if (!font || max_lines < 1 || first_w < 1) {
        return 0;
    }
    if (rest_w < 1) {
        rest_w = first_w;
    }
    p = src;
    buf[0] = 0;
    while (*p) {
        int w = nlines == 0 ? first_w : rest_w;
        uint32_t adv;
        uint32_t ncopy;
        if (nlines >= max_lines || w < 1) {
            return 0;
        }
        adv = wrap_fill_line(p, (uint32_t)strlen(p), font, w);
        if (adv == 0) {
            return 0;
        }
        ncopy = adv;
        while (ncopy > 0 && (p[ncopy - 1] == ' ' || p[ncopy - 1] == '\n')) {
            ncopy--;
        }
        if (ncopy == 0) {
            return 0;
        }
        if (nlines > 0) {
            if (used + 1 >= sizeof buf) {
                return 0;
            }
            buf[used++] = '\n';
        }
        if (used + ncopy >= sizeof buf) {
            return 0;
        }
        memcpy(buf + used, p, ncopy);
        used += ncopy;
        buf[used] = 0;
        p += adv;
        p = skip_break_space(p);
        if (*p == '\n') {
            p++;
            p = skip_break_space(p);
        }
        nlines++;
    }
    if (nlines < 1) {
        return 0;
    }
    if (nlines <= 1) {
        copy_cap(dst, cap, src);
    } else {
        copy_cap(dst, cap, buf);
    }
    if (nlines_out) {
        *nlines_out = nlines;
    }
    return 1;
}

static void copy_span(char *dst, size_t cap, const char *s, uint32_t n)
{
    if (!dst || cap == 0) {
        return;
    }
    if (!s) {
        dst[0] = 0;
        return;
    }
    while (n > 0 && s[n - 1] == ' ') {
        n--;
    }
    zk_utf8_ncopy(dst, cap, s, n);
}

static void center_pair(lv_obj_t *btn, lv_obj_t *icon, int iw, int ih, lv_obj_t *word, int gap)
{
    int bw;
    int bh;
    int tw;
    int th;
    int total;
    int x;
    int y;
    int wy;
    if (!btn || !word) {
        return;
    }
    /* place() writes the style size. Coords stay stale until a layout pass,
     * and a previous sheet (352 px Cancel) would center into the wrong box. */
    lv_obj_update_layout(btn);
    bw = (int)lv_obj_get_width(btn);
    bh = (int)lv_obj_get_height(btn);
    tw = text_width(word);
    th = (int)lv_font_get_line_height(lv_obj_get_style_text_font(word, LV_PART_MAIN));
    if (tw < 1) {
        tw = 1;
    }
    if (th < 1) {
        th = 1;
    }
    lv_label_set_long_mode(word, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(word, tw, th);
    wy = (bh - th) / 2;
    if (wy < 0) {
        wy = 0;
    }
    if (icon && iw > 0) {
        total = iw + gap + tw;
        x = (bw - total) / 2;
        if (x < 4) {
            x = 4;
        }
        y = (bh - ih) / 2;
        if (y < 0) {
            y = 0;
        }
        lv_obj_set_pos(icon, x, y);
        lv_obj_set_pos(word, x + iw + gap, wy);
        show(icon, 1);
    } else {
        x = (bw - tw) / 2;
        if (x < 0) {
            x = 0;
        }
        lv_obj_set_pos(word, x, wy);
        if (icon) {
            show(icon, 0);
        }
    }
}

/* Icon over the word. The 120 px Schedules button cannot fit them side by side. */
static void stack_pair(lv_obj_t *btn, lv_obj_t *icon, int iw, int ih, lv_obj_t *word, int gap)
{
    int bw;
    int bh;
    int tw;
    int th;
    int total;
    int x;
    int y;
    if (!btn || !word) {
        return;
    }
    lv_obj_update_layout(btn);
    bw = (int)lv_obj_get_width(btn);
    bh = (int)lv_obj_get_height(btn);
    tw = text_width(word);
    th = (int)lv_font_get_line_height(lv_obj_get_style_text_font(word, LV_PART_MAIN));
    if (tw < 1) {
        tw = 1;
    }
    if (th < 1) {
        th = 1;
    }
    if (tw > bw - 8) {
        tw = bw - 8;
    }
    if (tw < 1) {
        tw = 1;
    }
    lv_label_set_long_mode(word, LV_LABEL_LONG_CLIP);
    lv_obj_set_size(word, tw, th);
    total = (icon && iw > 0 ? ih + gap : 0) + th;
    y = (bh - total) / 2;
    if (y < 2) {
        y = 2;
    }
    x = (bw - tw) / 2;
    if (x < 2) {
        x = 2;
    }
    if (icon && iw > 0) {
        int ix = (bw - iw) / 2;
        if (ix < 0) {
            ix = 0;
        }
        lv_obj_set_pos(icon, ix, y);
        lv_obj_set_pos(word, x, y + ih + gap);
        show(icon, 1);
    } else {
        lv_obj_set_pos(word, x, y);
        if (icon) {
            show(icon, 0);
        }
    }
}

static int listed(enum zk_target_id id)
{
    int i;
    for (i = 0; i < g_ntg; i++) {
        if (g_tg[i].id == id) {
            return 1;
        }
    }
    return 0;
}

static int bar_home_screen(int screen)
{
    return screen == (int)ZK_SCREEN_SCHEDULES || screen == (int)ZK_SCREEN_DIAGNOSTICS ||
           screen == (int)ZK_SCREEN_SHEET_RESTART || screen == (int)ZK_SCREEN_SHEET_POWEROFF;
}

static enum zk_target_id wid_of(const lv_obj_t *o)
{
    int i;
    if (!o) {
        return ZK_TARGET_NONE;
    }
    if (o == g_w.hero) {
        return ZK_TARGET_HERO;
    }
    if (o == g_w.pause) {
        return g_paused ? ZK_TARGET_RESUME : ZK_TARGET_PAUSE;
    }
    if (o == g_w.sched_btn) {
        return bar_home_screen((int)g_screen) ? ZK_TARGET_HOME : ZK_TARGET_SCHEDULES;
    }
    if (o == g_w.restart) {
        return ZK_TARGET_RESTART;
    }
    if (o == g_w.shutdown) {
        return ZK_TARGET_SHUTDOWN;
    }
    if (o == g_w.confirm) {
        return ZK_TARGET_POWER_CONFIRM;
    }
    if (o == g_w.next) {
        return ZK_TARGET_SCHED_NEXT;
    }
    if (o == g_w.diag_btn) {
        return ZK_TARGET_DIAG;
    }
    if (o == g_w.details) {
        return ZK_TARGET_DETAILS;
    }
    if (o == g_w.stop) {
        return ZK_TARGET_STOP;
    }
    if (o == g_w.minus) {
        return ZK_TARGET_MINUS;
    }
    if (o == g_w.plus) {
        return ZK_TARGET_PLUS;
    }
    if (o == g_w.cancel) {
        return ZK_TARGET_CANCEL;
    }
    if (o == g_w.run) {
        return ZK_TARGET_RUN;
    }
    if (o == g_w.stop_all) {
        return ZK_TARGET_STOP_ALL;
    }
    if (o == g_w.ok) {
        return ZK_TARGET_OK;
    }
    for (i = 0; i < ZK_MAX_SHOWN; i++) {
        if (o == g_w.tile[i]) {
            return (enum zk_target_id)(ZK_TARGET_TILE0 + i);
        }
    }
    return ZK_TARGET_NONE;
}

static int sheet_kind_of(enum zk_screen screen)
{
    switch (screen) {
    case ZK_SCREEN_SHEET_RUN:
        return ZK_SHEET_RUN;
    case ZK_SCREEN_SHEET_ANYWAY:
        return ZK_SHEET_ANYWAY;
    case ZK_SCREEN_SHEET_STOP_STATION:
        return ZK_SHEET_STOP_STATION;
    case ZK_SCREEN_SHEET_STOP_ALL:
        return ZK_SHEET_STOP_ALL;
    case ZK_SCREEN_SHEET_OVERLAP:
        return ZK_SHEET_OVERLAP;
    case ZK_SCREEN_SHEET_RESTART:
        return ZK_SHEET_RESTART;
    case ZK_SCREEN_SHEET_POWEROFF:
        return ZK_SHEET_POWEROFF;
    default:
        return ZK_SHEET_NONE;
    }
}

/* Hero, rain, and tiles hide under a confirm sheet, the schedules list, and diagnostics. */
static int top_covered(void)
{
    return sheet_kind_of(g_screen) != ZK_SHEET_NONE || g_screen == ZK_SCREEN_SCHEDULES ||
           g_screen == ZK_SCREEN_DIAGNOSTICS;
}

static int unreachable_of(const zk_snapshot_t *s)
{
    return !s->have_kiosk || s->api_state != ZK_API_OK || s->stale;
}

static int watering_of(const zk_snapshot_t *s)
{
    const zk_kiosk_t *k;
    if (!s->have_kiosk) {
        return 0;
    }
    k = &s->kiosk;
    return (k->watering || k->has_run || k->n_on > 0 || k->current_station[0]) ? 1 : 0;
}

static int manual_of(const zk_snapshot_t *s)
{
    if (!s->have_kiosk || !s->kiosk.has_run) {
        return 0;
    }
    if (strcmp(s->kiosk.run.kind, "manual") == 0) {
        return 1;
    }
    return strcmp(s->kiosk.run.program, "manual") == 0;
}

static void note_actions(const zk_snapshot_t *s)
{
    zk_action_result_t r;
    zk_data_action_result(&r);
    if (!r.done) {
        return;
    }
    if (g_seen_ok && r.seq == g_seen_seq) {
        return;
    }
    g_seen_ok = 1;
    g_seen_seq = r.seq;
    if (r.kind != ZK_ACT_STOP || g_stop_hold >= 0) {
        return;
    }
    zk_stop_http(&g_stop, r.code == ZK_OK);
    if (g_stop.phase == ZK_STOP_WAIT && s) {
        g_ack_gen = s->kiosk_gen;
    }
}

static void submit_stop_now(void)
{
    zk_data_submit_action(ZK_ACT_STOP, NULL);
    zk_stop_mark_sent(&g_stop, zk_platform_mono_ms());
}

static void advance_stop(const zk_snapshot_t *s, int unreachable, int watering)
{
    zk_stop_snap_t snap;
    if (g_stop_hold >= 0 || !s) {
        return;
    }
    if (g_stop.phase != ZK_STOP_WAIT && g_stop.phase != ZK_STOP_QUEUED) {
        return;
    }
    if (g_stop.inflight) {
        return;
    }
    if (unreachable) {
        /* Unreachable is sticky across frames. Move WAIT onto the retry
         * queue. maybe_retry is the only resend; this function does not POST. */
        if (g_stop.phase == ZK_STOP_WAIT) {
            g_stop.phase = ZK_STOP_QUEUED;
            g_stop.failed = 1;
            g_stop.inflight = 0;
            g_stop.again = 0;
            return;
        }
        snap = ZK_STOP_SNAP_UNAVAILABLE;
    } else if (s->kiosk_gen == g_ack_gen) {
        /* The poll visible at ack time is not a decision. A later parse is. */
        return;
    } else {
        snap = watering ? ZK_STOP_SNAP_STILL_ON : ZK_STOP_SNAP_CLEAR;
    }
    zk_stop_snapshot(&g_stop, snap);
    if (g_stop.phase == ZK_STOP_CONFIRMED) {
        g_confirmed_reachable = unreachable ? 0 : 1;
        g_confirmed_at = s->wall;
        g_has_confirmed_at = 1;
    }
}

static void maybe_clear_confirmed(int unreachable, int watering, int manual, int paused)
{
    int lost;
    if (g_stop_hold >= 0 || g_stop.phase != ZK_STOP_CONFIRMED || !g_have_prev_flags) {
        return;
    }
    lost = g_confirmed_reachable && !g_prev_unreach && unreachable;
    if (watering || manual || paused != g_prev_paused || lost) {
        g_stop.phase = ZK_STOP_IDLE;
        g_stop.inflight = 0;
        g_stop.again = 0;
        g_stop.failed = 0;
        g_has_confirmed_at = 0;
    }
}

static void maybe_retry(void)
{
    if (g_stop_hold >= 0) {
        return;
    }
    if (!zk_stop_retry_due(&g_stop, zk_platform_mono_ms())) {
        return;
    }
    if (!zk_stop_retry(&g_stop)) {
        return;
    }
    submit_stop_now();
    g_retry_pulse = 1;
    note_actions(&g_snap);
}

void zk_ui_note_touch(void);

static void apply_id(enum zk_target_id id)
{
    zk_flow_tile_t tile;
    zk_flow_out_t out;
    int64_t now;
    int ti;
    if (id == ZK_TARGET_NONE || !listed(id)) {
        return;
    }
    now = zk_platform_mono_ms();
    if (!zk_flow_debounce_ok(g_last_tap, now)) {
        return;
    }
    memset(&tile, 0, sizeof tile);
    tile.paused = g_paused;
    if (id >= ZK_TARGET_TILE0 && id <= ZK_TARGET_TILE5) {
        ti = (int)id - (int)ZK_TARGET_TILE0;
        if (ti >= 0 && ti < g_view.n_tiles && g_view.tiles[ti].vis == ZK_TILE_ON) {
            tile.tile_on = 1;
        }
    }
    zk_flow_tap(id, &tile, &out);
    if (out.effect == ZK_TAP_NONE) {
        return;
    }
    g_last_tap = now;
    zk_ui_note_touch();
    switch (out.effect) {
    case ZK_TAP_OPEN_RUN:
    case ZK_TAP_OPEN_ANYWAY:
        if (id >= ZK_TARGET_TILE0 && id <= ZK_TARGET_TILE5) {
            g_station = (int)id - (int)ZK_TARGET_TILE0;
        }
        g_screen = out.effect == ZK_TAP_OPEN_ANYWAY ? ZK_SCREEN_SHEET_ANYWAY : ZK_SCREEN_SHEET_RUN;
        g_min_key = -999;
        break;
    case ZK_TAP_OPEN_STOP_STATION:
        if (id >= ZK_TARGET_TILE0 && id <= ZK_TARGET_TILE5) {
            g_station = (int)id - (int)ZK_TARGET_TILE0;
        }
        g_screen = ZK_SCREEN_SHEET_STOP_STATION;
        break;
    case ZK_TAP_OPEN_STOP_ALL:
        if (g_screen == ZK_SCREEN_SCHEDULES) {
            g_under = ZK_SCREEN_SCHEDULES;
        } else if (g_screen == ZK_SCREEN_DIAGNOSTICS || g_screen == ZK_SCREEN_SHEET_RESTART ||
                   g_screen == ZK_SCREEN_SHEET_POWEROFF) {
            g_under = ZK_SCREEN_DIAGNOSTICS;
        } else {
            g_under = ZK_SCREEN_HOME;
        }
        g_screen = ZK_SCREEN_SHEET_STOP_ALL;
        break;
    case ZK_TAP_OPEN_DIAG:
        g_power_sent = 0;
        g_screen = ZK_SCREEN_DIAGNOSTICS;
        break;
    case ZK_TAP_OPEN_RESTART:
        g_power_sent = 0;
        g_under = ZK_SCREEN_DIAGNOSTICS;
        g_screen = ZK_SCREEN_SHEET_RESTART;
        break;
    case ZK_TAP_OPEN_SHUTDOWN:
        g_power_sent = 0;
        g_under = ZK_SCREEN_DIAGNOSTICS;
        g_screen = ZK_SCREEN_SHEET_POWEROFF;
        break;
    case ZK_TAP_OPEN_OVERLAP:
        g_screen = ZK_SCREEN_SHEET_OVERLAP;
        break;
    case ZK_TAP_OPEN_SCHEDULES:
        g_sched_i = 0;
        g_screen = ZK_SCREEN_SCHEDULES;
        break;
    case ZK_TAP_HOME:
        g_power_sent = 0;
        g_screen = ZK_SCREEN_HOME;
        g_under = ZK_SCREEN_HOME;
        break;
    case ZK_TAP_SCHED_NEXT: {
        int nsch = g_snap.have_schedules ? g_snap.schedules.n : 0;
        g_sched_i += 2;
        if (nsch <= 0 || g_sched_i >= nsch) {
            g_sched_i = 0;
        }
        break;
    }
    case ZK_TAP_CLOSE:
        g_power_sent = 0;
        g_screen = g_under;
        g_under = ZK_SCREEN_HOME;
        break;
    case ZK_TAP_CONFIRM_POWER:
        if (!g_power_sent) {
            zk_sys_action_t act = g_screen == ZK_SCREEN_SHEET_POWEROFF ? ZK_SYS_POWEROFF : ZK_SYS_REBOOT;
            if (zk_sys_go(act) == 0) {
                g_power_sent = 1;
            }
        }
        break;
    case ZK_TAP_STEPPER:
        g_minutes += out.minutes_delta;
        if (g_minutes < 1) {
            g_minutes = 1;
        }
        if (g_minutes > 60) {
            g_minutes = 60;
        }
        break;
    case ZK_TAP_SUBMIT_RUN: {
        char body[192];
        const char *sid = "";
        int preempt = 0;
        if (g_snap.have_kiosk && g_station >= 0 && g_station < g_snap.kiosk.n_stations) {
            sid = g_snap.kiosk.stations[g_station].id;
            preempt = watering_of(&g_snap);
        }
        if (zk_action_run_body(body, sizeof body, sid, g_minutes * 60, preempt) == ZK_OK) {
            zk_data_submit_action(ZK_ACT_RUN, body);
        }
        g_screen = ZK_SCREEN_HOME;
        g_under = ZK_SCREEN_HOME;
        note_actions(&g_snap);
        break;
    }
    case ZK_TAP_SUBMIT_STOP:
        if (g_stop_hold < 0 && zk_stop_confirm(&g_stop)) {
            submit_stop_now();
            note_actions(&g_snap);
            advance_stop(&g_snap, unreachable_of(&g_snap), watering_of(&g_snap));
        }
        g_screen = g_under;
        g_under = ZK_SCREEN_HOME;
        break;
    case ZK_TAP_SUBMIT_PAUSE:
        zk_data_submit_action(ZK_ACT_PAUSE, ZK_PAUSE_BODY);
        break;
    case ZK_TAP_SUBMIT_RESUME:
        zk_data_submit_action(ZK_ACT_RESUME, NULL);
        break;
    default:
        break;
    }
}

static void on_click(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) {
        return;
    }
    apply_id(wid_of(lv_event_get_target(e)));
}

static int run_index(const zk_view_t *v)
{
    int i;
    for (i = 0; i < v->n_tiles; i++) {
        if (v->tiles[i].vis == ZK_TILE_ON) {
            return i;
        }
    }
    return -1;
}

static int pick_event(const frame_t *prev, const frame_t *now, zk_repaint_ctx_t *ctx)
{
    int i;
    memset(ctx, 0, sizeof *ctx);
    ctx->tile_a = -1;
    ctx->tile_b = -1;
    ctx->n_stations = now->n_stations;
    if (!prev->valid) {
        return ZK_EVT_BOOT;
    }
    if (prev->screen != (int)ZK_SCREEN_SHEET_STOP_ALL && now->screen == (int)ZK_SCREEN_SHEET_STOP_ALL) {
        return ZK_EVT_OPEN_STOP_ALL;
    }
    if (prev->screen == (int)ZK_SCREEN_SHEET_STOP_ALL && now->screen != (int)ZK_SCREEN_SHEET_STOP_ALL) {
        if (now->phase == (int)ZK_STOP_QUEUED && now->unreach) {
            return ZK_EVT_OFFLINE_CONFIRM;
        }
        return ZK_EVT_CLOSE_FULL_SHEET;
    }
    if (prev->screen != now->screen && (bar_home_screen(prev->screen) || bar_home_screen(now->screen))) {
        return ZK_EVT_SCHEDULES;
    }
    if (prev->screen != now->screen) {
        return ZK_EVT_SHEET;
    }
    if (!prev->unreach && now->unreach) {
        return ZK_EVT_CONTROLLER_LOST;
    }
    if (prev->unreach && !now->unreach) {
        return ZK_EVT_RETURN_ONLINE;
    }
    if (prev->phase != (int)ZK_STOP_CONFIRMED && now->phase == (int)ZK_STOP_CONFIRMED) {
        return ZK_EVT_ACK;
    }
    if (prev->paused != now->paused) {
        return ZK_EVT_PAUSE_RESUME;
    }
    if (prev->style != now->style) {
        if (prev->style == (int)ZK_HERO_MANUAL || now->style == (int)ZK_HERO_MANUAL) {
            ctx->tile_a = now->run_tile >= 0 ? now->run_tile : prev->run_tile;
            return ZK_EVT_MANUAL;
        }
        if (prev->style == (int)ZK_HERO_OVERLAP || now->style == (int)ZK_HERO_OVERLAP) {
            return ZK_EVT_OVERLAP;
        }
        ctx->tile_a = now->run_tile >= 0 ? now->run_tile : prev->run_tile;
        return ZK_EVT_IDLE_WATER;
    }
    if (prev->overlap != now->overlap) {
        return ZK_EVT_OVERLAP;
    }
    if (prev->run_tile != now->run_tile) {
        ctx->tile_a = prev->run_tile;
        ctx->tile_b = now->run_tile;
        return ZK_EVT_NEXT_STATION;
    }
    if (prev->minutes != now->minutes &&
        (now->screen == (int)ZK_SCREEN_SHEET_RUN || now->screen == (int)ZK_SCREEN_SHEET_ANYWAY)) {
        ctx->stepper_cross = (prev->minutes <= 1) != (now->minutes <= 1);
        return ZK_EVT_STEPPER;
    }
    ctx->rain = (prev->rain_on != now->rain_on || strcmp(prev->rain_text, now->rain_text) != 0) ? 1 : 0;
    for (i = 0; i < ZK_MAX_SHOWN; i++) {
        if (strcmp(prev->slots[i], now->slots[i]) != 0) {
            ctx->soil_mask |= (1u << i);
        }
    }
    if (ctx->soil_mask || ctx->rain) {
        return ZK_EVT_SOIL_RAIN;
    }
    if (now->n_stations >= 0 && g_retry_pulse) {
        return ZK_EVT_RETRY_TICK;
    }
    if (strcmp(prev->time_line, now->time_line) != 0) {
        ctx->tile_a = now->run_tile;
        return ZK_EVT_MINUTE_TICK;
    }
    return -1;
}

static void log_dirty(int ev, const zk_repaint_ctx_t *ctx)
{
    zk_rect rects[16];
    int n;
    int i;
    const char *env;
    if (ev < 0) {
        return;
    }
    env = getenv("ZK_DIRTY_LOG");
    if (!env || !env[0] || strcmp(env, "0") == 0) {
        return;
    }
    zk_repaint_log((zk_repaint_event_t)ev, ctx);
    if (!g_disp) {
        return;
    }
    n = zk_repaint_rects((zk_repaint_event_t)ev, ctx, rects, 16);
    for (i = 0; i < n; i++) {
        lv_area_t a;
        if (rects[i].w <= 0 || rects[i].h <= 0) {
            continue;
        }
        a.x1 = rects[i].x;
        a.y1 = rects[i].y;
        a.x2 = rects[i].x + rects[i].w - 1;
        a.y2 = rects[i].y + rects[i].h - 1;
        lv_inv_area(g_disp, &a);
    }
}

static void capture(frame_t *f)
{
    int i;
    memset(f, 0, sizeof *f);
    f->valid = 1;
    f->screen = (int)g_screen;
    f->unreach = g_lin.offline;
    f->phase = g_stop_hold >= 0 ? g_stop_hold : (int)g_stop.phase;
    f->paused = g_paused;
    f->style = (int)g_view.hero.style;
    f->overlap = g_view.overlap;
    f->run_tile = run_index(&g_view);
    f->minutes = g_minutes;
    f->rain_on = g_view.hero.rain;
    copy_cap(f->rain_text, sizeof f->rain_text, g_view.hero.rain_text);
    copy_cap(f->time_line, sizeof f->time_line, g_view.hero.time_line);
    f->n_stations = g_lin.n_stations;
    for (i = 0; i < g_view.n_tiles && i < ZK_MAX_SHOWN; i++) {
        copy_cap(f->slots[i], sizeof f->slots[i], g_view.tiles[i].slot);
    }
}

/* Wrapped block height at this width. 0 for empty text. */
static int text_block_h(const char *text, const lv_font_t *font, int letter_sp, int line_sp, int max_w)
{
    lv_point_t sz;
    if (!text || !text[0] || !font || max_w < 1) {
        return 0;
    }
    lv_text_get_size(&sz, text, font, letter_sp, line_sp, max_w, LV_TEXT_FLAG_NONE);
    return (int)sz.y;
}

/* Light heroes keep the cream-card gauge: no track tint, teal outline, teal
 * fill. The paused hero is plum. Its label is plum ink, the outline and the
 * scale are plum dim, the track is empty so the plum card shows through, and
 * the fill is the running-tile mint. Every one of those is opaque. */
static void apply_rain_chrome(int dark)
{
    uint32_t track = dark ? COL_PLUM : COL_CREAM;
    uint32_t edge = dark ? COL_PLUM_DIM : COL_TEAL_INK;
    uint32_t fill = dark ? COL_ON_FILL : COL_TEAL_INK;
    text_color(g_w.rain_tx, dark ? COL_PLUM_INK : COL_TEXT);
    text_color(g_w.rain_0, dark ? COL_PLUM_DIM : COL_MUTED);
    text_color(g_w.rain_1, dark ? COL_PLUM_DIM : COL_MUTED);
    paint_box(g_w.rain_meter, track, edge, 2, 5, LV_BORDER_SIDE_FULL);
    /* No bed. TRANSP is empty, not a scrim. The card behind the bar shows through. */
    lv_obj_set_style_bg_opa(g_w.rain_meter, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(g_w.rain_meter, LV_OPA_TRANSP, LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(g_w.rain_meter, LV_OPA_COVER, 0);
    lv_obj_set_style_border_opa(g_w.rain_meter, LV_OPA_COVER, LV_STATE_PRESSED);
    paint_box(g_w.rain_fill, fill, fill, 0, 2, LV_BORDER_SIDE_NONE);
}

static void apply_hero(void)
{
    const zk_hero_copy_t *h = &g_view.hero;
    uint32_t bg = COL_CREAM;
    uint32_t edge = COL_EDGE;
    uint32_t lc = COL_LABEL;
    uint32_t hc = COL_INK;
    uint32_t sc = COL_MUTED;
    uint32_t tc = COL_TEXT;
    char fitted[192];
    char broken[384];
    const char *head_txt;
    int clamped;
    int head_h;
    int head_x;
    int head_w;
    int y;
    int sub_x;
    int sub_w;
    int sub_h;
    int label_lines;
    int label_h;
    int label_ls;
    int label_lh;
    int time_on;
    int time_h;
    int time_lh;
    int sub_on;
    int gap;
    int lead;
    int line_sp;
    int rain_top;
    const lv_font_t *hf = &zk_font_lit_48;
    const lv_font_t *sf;

    g_rain_yield = 0;

    switch (h->style) {
    case ZK_HERO_PAUSED:
        bg = COL_PLUM;
        edge = COL_PLUM;
        lc = COL_PLUM_MUT;
        hc = COL_PLUM_INK;
        sc = COL_PLUM_MUT;
        tc = COL_PLUM_INK;
        break;
    case ZK_HERO_OFFLINE:
    case ZK_HERO_STOP_PENDING:
        edge = COL_ERR;
        lc = COL_ERR;
        break;
    case ZK_HERO_OVERLAP:
        edge = COL_TERRA;
        lc = COL_TERRA_INK;
        sc = COL_TERRA_INK;
        break;
    case ZK_HERO_WATERING:
    case ZK_HERO_MANUAL:
    case ZK_HERO_STOP_CONFIRMED:
        lc = COL_TEAL_INK;
        break;
    case ZK_HERO_IDLE:
        lc = COL_TERRA_INK;
        break;
    default:
        break;
    }
    apply_rain_chrome(h->style == ZK_HERO_PAUSED);
    show(g_w.hero, !top_covered());
    paint_box(g_w.hero, bg, edge, 2, 16, LV_BORDER_SIDE_FULL);
    /* CSS label tracking is 1.4 px. 2 px is what wraps "WEEKDAYS AM" onto
     * the second line inside the 332 px slot, matching the spec screens. */
    use_font(g_w.h_label, &zk_font_sb_18, 2);
    text_color(g_w.h_label, lc);
    clamped = fit_text(fitted, sizeof fitted, h->label, &zk_font_sb_18, 2, 332, 2);
    set_tracked(g_w.h_label, fitted, clamped);
    /* lv_text_get_width stops at the first newline, so a wrapped label would
     * count as one line. The fitter already inserted the breaks. */
    label_lines = 1;
    {
        const char *p;
        for (p = fitted; *p; p++) {
            if (*p == '\n') {
                label_lines++;
            }
        }
        if (label_lines > 2) {
            label_lines = 2;
        }
    }
    label_ls = 4;
    label_lh = (int)lv_font_get_line_height(&zk_font_sb_18);
    /* 22 px is the label line box used on every screen that fits (18 px face + 4 px gap). */
    label_h = label_lines * 22;
    time_lh = (int)lv_font_get_line_height(&zk_font_sb_36);
    time_h = 40;

    /* Headline box stays inset 22 / width 332. A name that needs a fourth
     * line is ellipsized at three. The box does not grow into the hero.
     * An explicit newline is the line break. This Literata 48 draws
     * "confirmed yet" at 334 px, so that authored line may use up to 16 px
     * more and still ends inside the hero. */
    head_x = 22;
    head_w = 332;
    if (h->headline[0] && strchr(h->headline, '\n')) {
        const char *p = h->headline;
        int need = 0;
        while (*p) {
            const char *nl = strchr(p, '\n');
            uint32_t n = nl ? (uint32_t)(nl - p) : (uint32_t)strlen(p);
            int lw = (int)lv_text_get_width(p, n, hf, 0);
            if (lw > need) {
                need = lw;
            }
            if (!nl) {
                break;
            }
            p = nl + 1;
        }
        if (need > head_w && need <= 332 + 16) {
            head_w = need;
        }
    }
    clamped = 0;
    broken[0] = 0;
    if (h->headline[0] && strchr(h->headline, '\n')) {
        /* Authored break (pending headline). Keep Literata 48 and the text. */
        hf = &zk_font_lit_48;
        copy_cap(broken, sizeof broken, h->headline);
    } else {
        static const lv_font_t *faces[] = {&zk_font_lit_48, &zk_font_lit_40, &zk_font_lit_32};
        int fi;
        int nlines = 0;
        int ok = 0;
        /* Word-wrap at the largest size. Step 48, then 40, then 32 before any
         * character break. At 32 a word wider than the line breaks by
         * characters and that line stays full. Ellipsis is the last fallback. */
        for (fi = 0; fi < 3; fi++) {
            if (wrap_words(broken, sizeof broken, h->headline, faces[fi], head_w, head_w, 3, 1, &nlines)) {
                hf = faces[fi];
                ok = 1;
                break;
            }
        }
        if (!ok && wrap_chars(broken, sizeof broken, h->headline, &zk_font_lit_32, head_w, head_w, 3, &nlines)) {
            hf = &zk_font_lit_32;
            ok = 1;
        }
        if (!ok) {
            hf = &zk_font_lit_32;
            clamped = fit_wrapped(broken, sizeof broken, h->headline, hf, 0, head_w, head_w, 3, 1, &nlines);
        }
    }
    head_txt = broken[0] ? broken : (h->headline[0] ? h->headline : "");
    use_font(g_w.h_head, hf, 0);
    text_color(g_w.h_head, hc);
    set_tracked(g_w.h_head, head_txt, clamped);

    sub_x = 22;
    sub_w = 332;
    sub_on = h->secondary[0] ? 1 : 0;
    if (h->style == ZK_HERO_OVERLAP) {
        sub_x = 48;
        sub_w = 306;
        sf = &zk_font_sb_24;
    } else {
        sf = &zk_font_r_26;
    }
    use_font(g_w.h_sub, sf, 0);
    text_color(g_w.h_sub, sc);
    set_tracked(g_w.h_sub, h->secondary, 0);
    sub_h = (int)lv_font_get_line_height(sf);
    if (sub_on) {
        lv_point_t sz;
        lv_text_get_size(&sz, h->secondary, sf, 0, 0, sub_w, LV_TEXT_FLAG_NONE);
        if ((int)sz.y > sub_h) {
            sub_h = (int)sz.y;
        }
    }
    if (sub_h < 26) {
        sub_h = 26;
    }

    time_on = h->time_line[0] ? 1 : 0;
    if (time_on) {
        use_font(g_w.h_time, &zk_font_sb_36, 0);
        text_color(g_w.h_time, tc);
        set_tracked(g_w.h_time, h->time_line, 0);
    }

    /* Rain stays at screen y 264. Children sit inside the hero's 2 px border,
     * so the local limit is 264 - (hero y + border). When the block crosses
     * that line, the rain meter yields before the ends/next line (secondary).
     * The secondary is dropped only if the hero itself cannot hold it.
     * The headline box is never shorter than its text. */
    rain_top = ZK_RAIN_Y - (ZK_HERO_Y + 2);
    lead = 9;
    gap = 8;
    line_sp = 6;
    {
        int label_gap = 8;
        int guard = 0;
        int hero_bottom = ZK_HERO_H - 4;
        int details_on = g_screen == ZK_SCREEN_HOME && h->style == ZK_HERO_OFFLINE;
        int details_top = ZK_DETAILS_Y - (ZK_HERO_Y + 2);
        while (guard < 8) {
            int bottom;
            int y_time;
            int y_sub;
            int limit;
            y = 18 + label_h + label_gap + lead;
            lv_obj_set_style_text_line_space(g_w.h_head, line_sp, 0);
            head_h = text_block_h(head_txt && head_txt[0] ? head_txt : " ", hf, 0, line_sp, head_w);
            if (head_h < 52) {
                head_h = 52;
            }
            y_time = y + head_h + gap;
            y_sub = time_on ? y_time + time_h + gap : y + head_h + gap;
            bottom = y + head_h;
            if (time_on) {
                bottom = y_time + time_h;
            }
            if (sub_on) {
                bottom = y_sub + sub_h;
            }
            limit = (h->rain && !g_rain_yield && !details_on) ? rain_top : hero_bottom;
            /* Details sits on the rain row. Keep the copy above that button. */
            if (details_on && details_top < limit) {
                limit = details_top;
            }
            if (bottom <= limit) {
                break;
            }
            if (lead != 0 || line_sp != 0 || gap > 4 || label_gap != 0) {
                lead = 0;
                line_sp = 0;
                gap = 4;
                label_gap = 0;
                guard++;
                continue;
            }
            if (h->rain && !g_rain_yield && !details_on) {
                /* Rain yields before the ends/next line. Offline keeps it beside Details. */
                g_rain_yield = 1;
                guard++;
                continue;
            }
            if (sub_on) {
                sub_on = 0;
                guard++;
                continue;
            }
            if (label_ls != 0 || gap != 0 || time_h != time_lh) {
                label_ls = 0;
                label_h = label_lines * (label_lh > 0 ? label_lh : 18);
                if (label_h < 1) {
                    label_h = 1;
                }
                time_h = time_lh > 0 ? time_lh : 36;
                gap = 0;
                guard++;
                continue;
            }
            /* More than three lines (a run of 40 M's). Keep whole lines that
             * fit above the time. The label still holds the full string. */
            {
                int y0 = 18 + label_h + label_gap + lead;
                int room_lim = (h->rain && !g_rain_yield && !details_on) ? rain_top : hero_bottom;
                int room;
                if (details_on && details_top < room_lim) {
                    room_lim = details_top;
                }
                room = room_lim - y0;
                int lh = (int)lv_font_get_line_height(hf);
                int lines;
                int whole;
                if (time_on) {
                    room -= time_h + gap;
                }
                if (lh < 1) {
                    lh = 52;
                }
                if (room < 1) {
                    room = 1;
                }
                lines = room / lh;
                if (lines < 1) {
                    head_h = room;
                } else {
                    whole = lines * lh;
                    if (line_sp > 0) {
                        whole += (lines - 1) * line_sp;
                    }
                    if (whole > room || head_h > whole) {
                        head_h = whole > room ? room : whole;
                    }
                }
            }
            break;
        }
    }
    lv_obj_set_style_text_line_space(g_w.h_label, label_ls, 0);
    place(g_w.h_label, 22, 18, 332, label_h);
    place(g_w.h_head, head_x, y, head_w, head_h);
    y = y + head_h + gap;
    if (time_on) {
        place(g_w.h_time, 22, y, 332, time_h);
        show(g_w.h_time, 1);
        y += time_h + gap;
    } else {
        show(g_w.h_time, 0);
    }
    if (h->style == ZK_HERO_OVERLAP) {
        place(g_w.warn, 22, y, 22, 22);
        recolor(g_w.warn, COL_TERRA_INK);
        show(g_w.warn, sub_on);
    } else {
        show(g_w.warn, 0);
    }
    place(g_w.h_sub, sub_x, y, sub_w, sub_on ? sub_h : 26);
    show(g_w.h_sub, sub_on);
    clickable(g_w.hero, listed(ZK_TARGET_HERO));
}

static void apply_rain(void)
{
    /* Hidden when the hero needed the rain row for the ends/next line. */
    int show_it = g_view.hero.rain && !top_covered() && !g_rain_yield;
    int details = g_screen == ZK_SCREEN_HOME && g_view.hero.style == ZK_HERO_OFFLINE;
    int rx = ZK_RAIN_X;
    int rw = ZK_RAIN_W;
    int inner;
    int fw;
    show(g_w.rain, show_it);
    if (!show_it) {
        return;
    }
    /* Offline Details covers the left of the rain row. Shift right, still inside the old rect. */
    if (details) {
        rx = ZK_DETAILS_X + ZK_DETAILS_W + ZK_GAP_MIN;
        rw = (ZK_RAIN_X + ZK_RAIN_W) - rx;
        if (rw < 60) {
            rw = 60;
        }
    }
    place(g_w.rain, rx, ZK_RAIN_Y, rw, ZK_RAIN_H);
    place(g_w.rain_tx, 0, 0, rw, 22);
    place(g_w.rain_meter, 0, 26, rw, 10);
    place(g_w.rain_0, 0, 40, 40, 20);
    place(g_w.rain_1, rw - 60, 40, 60, 20);
    set_tracked(g_w.rain_tx, g_view.hero.rain_text, 0);
    /* Plum: 2 px border + 2 px gap on both sides (screen x 44..363). Light keeps its old cap. */
    inner = rw - (g_view.hero.style == ZK_HERO_PAUSED ? 8 : 4);
    if (inner < 1) {
        inner = 1;
    }
    fw = g_view.hero.rain_fill_px * inner / ZK_RAIN_TRACK;
    if (fw < 0) {
        fw = 0;
    }
    if (fw > inner) {
        fw = inner;
    }
    /* Child y is added to the parent's content origin, and that origin already
     * includes the border width (lv_obj_get_style_space_top = pad + border).
     * Border opacity is not part of the sum. y = 2 is therefore 4 px down and
     * the 6 px fill covers the bottom outline. Light heroes keep y = 2: the
     * fill and the outline are the same teal, so that overlap does not show.
     * The plum hero uses y = 0, which is the inner band (screen y 292..297).
     * x stays 2 on both, so the horizontal inset does not change. */
    place(g_w.rain_fill, 2, g_view.hero.style == ZK_HERO_PAUSED ? 0 : 2, fw > 0 ? fw : 1, 6);
    show(g_w.rain_fill, fw > 0);
}

static void apply_tiles(const zk_layout_rects *L)
{
    int i;
    int six = L->n_tiles > 4;
    const lv_font_t *big_f = six ? &zk_font_lit_20 : &zk_font_lit_26;
    const lv_font_t *floor_f = six ? &zk_font_lit_18 : &zk_font_lit_20;
    const lv_font_t *nf;
    int big_lines = six ? 2 : 3;
    int floor_lines = six ? 3 : 4;
    int lines;
    int sheet = top_covered();
    int nscan = L->n_tiles;
    int all_big = 1;
    /* One size for the whole grid: the largest face on which every name
     * word-wraps. 4-up is 26 (3 lines) or the floor 20 (4 lines). 6-up is 20
     * (2 lines) or the floor 18 (3 lines). A character break is not a fit at
     * the larger size. Ellipsis is only after the floor break fails. */
    if (nscan > ZK_MAX_SHOWN) {
        nscan = ZK_MAX_SHOWN;
    }
    for (i = 0; i < nscan; i++) {
        char scratch[384];
        int tw = L->tiles[i].w - 2 * ZK_TILE_PAD_X;
        int nlines = 0;
        if (tw < 40) {
            tw = 40;
        }
        if (!wrap_words(scratch, sizeof scratch, g_view.tiles[i].name, big_f, tw, tw, big_lines, 1, &nlines)) {
            all_big = 0;
            break;
        }
    }
    nf = all_big ? big_f : floor_f;
    lines = all_big ? big_lines : floor_lines;
    g_w.n_tiles = L->n_tiles;
    for (i = 0; i < ZK_MAX_SHOWN; i++) {
        const zk_tile_copy_t *c;
        int title_w;
        int title_x;
        int th;
        int y0;
        int lh;
        int on;
        int un;
        char wrapped[256];
        int clamped;
        int nlines = 1;
        int slot_x;
        int slot_y;
        int slot_w;
        int slot_h;
        uint32_t bg;
        uint32_t bd;
        uint32_t nc;
        uint32_t sc;
        if (i >= L->n_tiles || sheet) {
            show(g_w.tile[i], 0);
            show(g_w.title_ln[i], 0);
            show(g_w.title_rest[i], 0);
            continue;
        }
        c = &g_view.tiles[i];
        on = c->vis == ZK_TILE_ON;
        un = c->vis == ZK_TILE_UNAVAILABLE;
        bg = on ? COL_TEAL : (un ? COL_DIM : COL_TILE);
        bd = on ? COL_TEAL : (un ? COL_DIM : COL_LINE);
        show(g_w.tile[i], 1);
        place(g_w.tile[i], L->tiles[i].x, L->tiles[i].y, L->tiles[i].w, L->tiles[i].h);
        paint_box(g_w.tile[i], bg, bd, 2, 16, LV_BORDER_SIDE_FULL);
        clickable(g_w.tile[i], listed((enum zk_target_id)(ZK_TARGET_TILE0 + i)));

        /* 10 px from each outer edge. Children sit inside the 2 px border, so
         * the widget x is 8 and the measured box is 164. */
        title_w = L->tiles[i].w - 2 * ZK_TILE_PAD_X;
        title_x = ZK_TILE_PAD_X - 2;
        if (title_w < 40) {
            title_w = 40;
            title_x = 2;
        }
        if (title_x < 0) {
            title_x = 0;
        }
        wrapped[0] = 0;
        nlines = 1;
        clamped = 0;
        use_font(g_w.title[i], nf, 0);
        use_font(g_w.title_ln[i], nf, 0);
        use_font(g_w.title_rest[i], nf, 0);
        nc = on ? COL_WHITE : COL_INK;
        if (un) {
            nc = COL_MUTED;
        }
        text_color(g_w.title[i], nc);
        text_color(g_w.title_ln[i], nc);
        text_color(g_w.title_rest[i], nc);
        lh = (int)lv_font_get_line_height(nf);
        slot_x = L->slots[i].x - L->tiles[i].x;
        slot_y = L->slots[i].y - L->tiles[i].y;
        slot_w = L->slots[i].w;
        slot_h = L->slots[i].h;
        if (slot_w <= 0 || slot_h <= 0) {
            slot_x = ZK_SLOT_INSET;
            slot_y = six ? (ZK_SLOT_Y6 - ZK_GRID_Y) : ZK_SLOT_DY4;
            slot_w = ZK_SLOT_W;
            slot_h = ZK_SLOT_H;
        }
        /* LVGL places children inside the 2 px border. Shift so the slot's
         * screen rect is the layout slot (tile x+10, 164x24). */
        slot_x -= 2;
        slot_y -= 2;
        if (slot_x < 0) {
            slot_x = 0;
        }
        if (slot_y < 0) {
            slot_y = 0;
        }
        {
            int name_gap = 4;
            int name_bottom;
            /* Child y 2 is tile y+4 (2 px border + 2). A short name stays
             * bottom-aligned on the rest slot. A taller name starts here and
             * pushes the slot down. 6-up at 3 lines of 22 lands the slot at
             * tile y+74, with 2 px clear of the inner bottom. */
            int top_min = 2;
            /* Word-wrap at this grid's size. Break a word only when it is
             * wider than the line here, then fill that line. */
            if (!wrap_words(wrapped, sizeof wrapped, c->name, nf, title_w, title_w, lines, 1, &nlines) &&
                !wrap_chars(wrapped, sizeof wrapped, c->name, nf, title_w, title_w, lines, &nlines)) {
                clamped = fit_wrapped(wrapped, sizeof wrapped, c->name, nf, 0, title_w, title_w, lines, 1, &nlines);
            }
            if (nlines < 1) {
                nlines = 1;
            }
            if (nlines > lines) {
                nlines = lines;
            }
            name_bottom = slot_y - name_gap;
            if (name_bottom < lh) {
                name_bottom = lh;
            }
            {
                /* 2 px clear of the inner bottom (content height minus the slot). */
                int content_h = L->tiles[i].h - 4;
                int slot_max = content_h - slot_h - 2;
                th = lh * nlines;
                y0 = name_bottom - th;
                if (y0 < top_min) {
                    int shift = top_min - y0;
                    y0 = top_min;
                    slot_y += shift;
                    if (slot_y > slot_max && slot_max > 0) {
                        slot_y = slot_max;
                    }
                }
            }
            set_tracked(g_w.title[i], wrapped[0] ? wrapped : " ", clamped);
            lv_obj_set_style_pad_left(g_w.title[i], 0, 0);
            lv_label_set_long_mode(g_w.title[i], LV_LABEL_LONG_WRAP);
            place(g_w.title[i], title_x, y0, title_w, th);
            show(g_w.title[i], 1);
            show(g_w.title_ln[i], 0);
            show(g_w.title_rest[i], 0);
        }

        place(g_w.slot[i], slot_x, slot_y, slot_w, slot_h);
        show(g_w.slot[i], c->slot[0] ? 1 : 0);
        sc = on ? COL_WHITE : (c->muted_slot || un ? COL_MUTED : COL_TEXT);
        if (c->soil == ZK_SOIL_VALUE && !on) {
            use_font(g_w.slot_tx[i], &zk_font_sb_18, 0);
        } else if (c->soil == ZK_SOIL_NONE || c->soil == ZK_SOIL_STALE) {
            use_font(g_w.slot_tx[i], &zk_font_m_18, 0);
        } else {
            use_font(g_w.slot_tx[i], &zk_font_r_20, 0);
        }
        text_color(g_w.slot_tx[i], sc);
        set_tracked(g_w.slot_tx[i], c->slot, 0);
        /* Running tiles keep the full name width. The 20 px drop sits on this
         * line, then a gap, then the status text. Shrink the gap to 2 px if
         * icon + text would leave the 164 px slot. */
        {
            enum { DROP_PX = 20 };
            int gap = 6;
            int tw = text_width(g_w.slot_tx[i]);
            int lead = 0;
            int show_drop = on;
            if (tw < 0) {
                tw = 0;
            }
            if (show_drop) {
                while (DROP_PX + gap + tw > slot_w && gap > 2) {
                    gap--;
                }
                lead = DROP_PX + gap;
                if (lead > slot_w) {
                    lead = slot_w;
                }
                recolor(g_w.drop[i], COL_WHITE);
                place(g_w.drop[i], slot_x, slot_y + (slot_h - DROP_PX) / 2, DROP_PX, DROP_PX);
                show(g_w.drop[i], 1);
            } else {
                show(g_w.drop[i], 0);
            }
            if (c->soil == ZK_SOIL_NONE) {
                int bar_w = 20;
                int text_gap = 4;
                int tx;
                int lw;
                /* The words stay inside the slot. Shrink the gap, then the empty bar. */
                while (lead + bar_w + text_gap + tw > slot_w && text_gap > 0) {
                    text_gap--;
                }
                while (lead + bar_w + text_gap + tw > slot_w && bar_w > 0) {
                    bar_w--;
                }
                tx = lead + bar_w + text_gap;
                lw = tw > 0 ? tw : slot_w - tx;
                if (tx >= slot_w) {
                    tx = lead < slot_w ? lead : 0;
                    lw = slot_w - tx;
                } else if (lw > slot_w - tx) {
                    lw = slot_w - tx;
                }
                if (lw < 1) {
                    lw = 1;
                }
                paint_box(g_w.bar[i], COL_CREAM, on ? COL_WHITE : COL_LINE, 2, 2, LV_BORDER_SIDE_FULL);
                lv_obj_set_style_bg_opa(g_w.bar[i], LV_OPA_TRANSP, 0);
                place(g_w.bar[i], lead, 7, bar_w > 0 ? bar_w : 1, 10);
                show(g_w.bar[i], bar_w > 0);
                show(g_w.fill[i], 0);
                place(g_w.slot_tx[i], tx, 3, lw, 18);
            } else if (c->soil == ZK_SOIL_VALUE || c->soil == ZK_SOIL_STALE) {
                int bw = 56;
                int tx;
                int lw;
                int fw = c->percent < 0 ? 0 : c->percent * bw / 100;
                uint32_t track = on ? COL_ON_TRACK : COL_TRACK;
                uint32_t fill = on ? COL_ON_FILL : (c->soil == ZK_SOIL_STALE ? COL_STALE : COL_TEAL);
                paint_box(g_w.bar[i], track, track, 0, 4, LV_BORDER_SIDE_NONE);
                place(g_w.bar[i], lead, 8, bw, 8);
                show(g_w.bar[i], 1);
                paint_box(g_w.fill[i], fill, fill, 0, 4, LV_BORDER_SIDE_NONE);
                place(g_w.fill[i], 0, 0, fw > 0 ? fw : 1, 8);
                show(g_w.fill[i], fw > 0);
                tx = lead + bw + 8;
                lw = slot_w - tx;
                if (lw < 1) {
                    lw = 1;
                    if (tx >= slot_w) {
                        tx = 0;
                        lw = slot_w;
                    }
                }
                place(g_w.slot_tx[i], tx, 2, lw, 20);
            } else {
                int lw = slot_w - lead;
                show(g_w.bar[i], 0);
                show(g_w.fill[i], 0);
                if (lw < 1) {
                    lw = 1;
                }
                place(g_w.slot_tx[i], lead, 2, lw, 20);
            }
        }
    }
}

static void apply_bar(const zk_layout_rects *L)
{
    int full = sheet_kind_of(g_screen) == ZK_SHEET_STOP_ALL;
    int resume = g_view.bar_is_resume;
    int dis = g_view.bar_disabled;
    uint32_t bg;
    uint32_t fg;
    uint32_t bd;
    const lv_font_t *font;
    const void *icon;
    int iw;
    int ih;
    show(g_w.pause, !full);
    show(g_w.stop, !full);
    show(g_w.sched_btn, !full);
    if (full) {
        return;
    }
    place(g_w.pause, L->pause.x, L->pause.y, L->pause.w, L->pause.h);
    place(g_w.stop, L->stop.x, L->stop.y, L->stop.w, L->stop.h);
    /* A sheet does not dim the bar. Offline and a pending stop still do. */
    if (dis) {
        bg = COL_DIM;
        fg = COL_MUTED;
        bd = COL_DIM;
        font = &zk_font_m_26;
    } else if (resume) {
        bg = COL_TEAL;
        fg = COL_WHITE;
        bd = COL_TEAL;
        font = &zk_font_sb_26;
    } else {
        bg = COL_CREAM;
        fg = COL_INK;
        bd = COL_LINE;
        font = &zk_font_m_26;
    }
    paint_box(g_w.pause, bg, bd, 2, 16, LV_BORDER_SIDE_FULL);
    use_font(g_w.pause_tx, font, 0);
    text_color(g_w.pause_tx, fg);
    set_tracked(g_w.pause_tx, g_view.bar_word, 0);
    if (resume && !dis) {
        icon = &g_play30_dsc;
        iw = 30;
        ih = 30;
    } else {
        icon = &zk_icon_cloud_36;
        iw = 36;
        ih = 36;
    }
    lv_image_set_src(g_w.pause_ic, icon);
    recolor(g_w.pause_ic, fg);
    center_pair(g_w.pause, g_w.pause_ic, iw, ih, g_w.pause_tx, 10);
    clickable(g_w.pause, listed(resume ? ZK_TARGET_RESUME : ZK_TARGET_PAUSE));

    if (g_view.stop_filled) {
        paint_box(g_w.stop, COL_STOP, COL_BAND, 4, 16, LV_BORDER_SIDE_BOTTOM);
        fg = COL_WHITE;
    } else {
        paint_box(g_w.stop, COL_CREAM, COL_STOP, 2, 16, LV_BORDER_SIDE_FULL);
        fg = COL_STOP;
    }
    use_font(g_w.stop_tx, &zk_font_b_36, 3);
    text_color(g_w.stop_tx, fg);
    set_tracked(g_w.stop_tx, ZK_WORD_STOP, 0);
    recolor(g_w.stop_ic, fg);
    center_pair(g_w.stop, g_w.stop_ic, 44, 44, g_w.stop_tx, 12);
    clickable(g_w.stop, listed(ZK_TARGET_STOP));

    {
        int on_list = bar_home_screen((int)g_screen);
        /* Offline with nothing cached dims Schedules. A sheet does not. */
        int dim = g_lin.offline && !g_lin.sched_cached && !on_list;
        const char *word = on_list ? ZK_WORD_HOME : ZK_WORD_SCHEDULES;
        const void *icon = on_list ? (const void *)&g_back28_dsc : (const void *)&g_cal28_dsc;
        place(g_w.sched_btn, L->sched.x, L->sched.y, L->sched.w, L->sched.h);
        if (dim) {
            bg = COL_DIM;
            fg = COL_MUTED;
            bd = COL_DIM;
        } else {
            bg = COL_CREAM;
            fg = COL_INK;
            bd = COL_LINE;
        }
        paint_box(g_w.sched_btn, bg, bd, 2, 16, LV_BORDER_SIDE_FULL);
        use_font(g_w.sched_tx, &zk_font_r_22, 0);
        text_color(g_w.sched_tx, fg);
        set_tracked(g_w.sched_tx, word, 0);
        lv_image_set_src(g_w.sched_ic, icon);
        recolor(g_w.sched_ic, fg);
        stack_pair(g_w.sched_btn, g_w.sched_ic, 28, 28, g_w.sched_tx, 4);
        clickable(g_w.sched_btn, listed(on_list ? ZK_TARGET_HOME : ZK_TARGET_SCHEDULES));
    }
}

static void rel(const zk_rect *sheet, const zk_rect *r, lv_obj_t *o)
{
    if (!o || r->w <= 0) {
        return;
    }
    /* Children sit inside the 2 px border. Subtract it so the outer rect
     * matches the layout hit rect. */
    place(o, r->x - sheet->x - 2, r->y - sheet->y - 2, r->w, r->h);
}

static void sheet_at(const zk_rect *sheet, int x, int y, int w, int h, lv_obj_t *o)
{
    zk_rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    rel(sheet, &r, o);
}

static void paint_bar(lv_obj_t *o, int x, int y, int w, int h, uint32_t col)
{
    if (!o) {
        return;
    }
    place(o, x, y, w, h);
    paint_box(o, col, col, 0, 0, LV_BORDER_SIDE_NONE);
    show(o, 1);
}

static void apply_sheet(const zk_layout_rects *L)
{
    int kind = sheet_kind_of(g_screen);
    int full = kind == ZK_SHEET_STOP_ALL;
    int run = kind == ZK_SHEET_RUN || kind == ZK_SHEET_ANYWAY;
    int power = kind == ZK_SHEET_RESTART || kind == ZK_SHEET_POWEROFF;
    uint32_t edge = kind == ZK_SHEET_OVERLAP ? COL_TERRA : COL_EDGE;
    uint32_t lc = COL_LABEL;
    char value[32];
    if (kind == ZK_SHEET_NONE) {
        show(g_w.sheet, 0);
        return;
    }
    show(g_w.sheet, 1);
    place(g_w.sheet, L->sheet.x, L->sheet.y, L->sheet.w, L->sheet.h);
    paint_box(g_w.sheet, COL_CREAM, edge, 2, full ? 24 : 16, LV_BORDER_SIDE_FULL);
    clickable(g_w.sheet, 1);
    if (kind == ZK_SHEET_ANYWAY) {
        lc = COL_PLUM;
    } else if (kind == ZK_SHEET_STOP_ALL && g_lin.offline) {
        lc = COL_ERR;
    } else if (kind == ZK_SHEET_OVERLAP) {
        lc = COL_TERRA_INK;
    }
    show(g_w.s_time, kind == ZK_SHEET_STOP_STATION);
    if (kind == ZK_SHEET_STOP_STATION) {
        char fitted[240];
        int nlines = 0;
        int ell;
        use_font(g_w.s_label, &zk_font_sb_18, 1);
        text_color(g_w.s_label, lc);
        set_tracked(g_w.s_label, g_view.sheet.label, 0);
        sheet_at(&L->sheet, 36, 34, 728, 22, g_w.s_label);
        {
            const lv_font_t *sfnt = &zk_font_lit_32;
            /* Word-wrap at 32, then 26. A single over-wide word may break at 26.
             * Ellipsis is the last fallback. The box stays 728 px. */
            if (wrap_words(fitted, sizeof fitted, g_view.sheet.title, &zk_font_lit_32, 728, 728, 2, 1, &nlines)) {
                ell = 0;
            } else if (wrap_words(fitted, sizeof fitted, g_view.sheet.title, &zk_font_lit_26, 728, 728, 2, 1,
                                  &nlines)) {
                sfnt = &zk_font_lit_26;
                ell = 0;
            } else if (wrap_chars(fitted, sizeof fitted, g_view.sheet.title, &zk_font_lit_26, 728, 728, 2, &nlines)) {
                sfnt = &zk_font_lit_26;
                ell = 0;
            } else {
                sfnt = &zk_font_lit_26;
                ell = fit_wrapped(fitted, sizeof fitted, g_view.sheet.title, sfnt, 0, 728, 728, 2, 1, &nlines);
            }
            use_font(g_w.s_title, sfnt, 0);
        }
        text_color(g_w.s_title, COL_INK);
        set_tracked(g_w.s_title, fitted[0] ? fitted : g_view.sheet.title, ell);
        sheet_at(&L->sheet, 36, 62, 728, 80, g_w.s_title);
        use_font(g_w.s_time, &zk_font_sb_36, 0);
        text_color(g_w.s_time, COL_TEXT);
        set_tracked(g_w.s_time, g_view.sheet.time_line, 0);
        sheet_at(&L->sheet, 36, 150, 728, 40, g_w.s_time);
        use_font(g_w.s_body, &zk_font_r_22, 0);
        text_color(g_w.s_body, COL_MUTED);
        set_tracked(g_w.s_body, g_view.sheet.body, 0);
        sheet_at(&L->sheet, 36, 196, 728, 28, g_w.s_body);
    } else {
        use_font(g_w.s_label, &zk_font_sb_18, 1);
        text_color(g_w.s_label, lc);
        set_tracked(g_w.s_label, g_view.sheet.label, 0);
        place(g_w.s_label, full ? 24 : 20, full ? 22 : 18, 728, 28);

        use_font(g_w.s_title, full ? &zk_font_lit_48 : &zk_font_lit_32, 0);
        text_color(g_w.s_title, COL_INK);
        set_tracked(g_w.s_title, g_view.sheet.title, 0);
        place(g_w.s_title, full ? 24 : 20, full ? 52 : 46, 728, full ? 70 : 80);

        use_font(g_w.s_body, full ? &zk_font_r_24 : &zk_font_r_22, 0);
        text_color(g_w.s_body, COL_MUTED);
        set_tracked(g_w.s_body, g_view.sheet.body, 0);
        /* Overlap title is one line, so the body starts at sheet-y+100. */
        place(g_w.s_body, full ? 24 : 20, kind == ZK_SHEET_OVERLAP ? 100 : (full ? 126 : 132), 728,
              kind == ZK_SHEET_OVERLAP ? 90 : (full ? 120 : 72));
    }

    show(g_w.minus, run);
    show(g_w.plus, run);
    show(g_w.value_box, run);
    show(g_w.value, run);
    show(g_w.run, run);
    show(g_w.stop_all, full);
    show(g_w.ok, kind == ZK_SHEET_OVERLAP || kind == ZK_SHEET_STOP_STATION);
    show(g_w.cancel, run || full || power);
    show(g_w.confirm, power);
    show(g_w.minus_tx, 0);
    show(g_w.plus_tx, 0);
    if (!run) {
        show(g_w.minus_bar, 0);
        show(g_w.plus_h, 0);
        show(g_w.plus_v, 0);
    }

    if (run) {
        int minus_on = g_view.sheet.minus_enabled;
        uint32_t mc = minus_on ? COL_INK : COL_MUTED;
        rel(&L->sheet, &L->minus, g_w.minus);
        rel(&L->sheet, &L->plus, g_w.plus);
        rel(&L->sheet, &L->value, g_w.value_box);
        rel(&L->sheet, &L->cancel, g_w.cancel);
        rel(&L->sheet, &L->run, g_w.run);
        paint_box(g_w.minus, minus_on ? COL_CREAM : COL_DIM, minus_on ? COL_LINE : COL_DIM, 2, 16, LV_BORDER_SIDE_FULL);
        /* Flat bars, centred in the 92 px content box inside the 2 px border. */
        paint_bar(g_w.minus_bar, 37, 44, 18, 4, mc);
        clickable(g_w.minus, listed(ZK_TARGET_MINUS));
        paint_box(g_w.plus, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
        paint_bar(g_w.plus_h, 37, 44, 18, 4, COL_INK);
        paint_bar(g_w.plus_v, 44, 37, 4, 18, COL_INK);
        clickable(g_w.plus, listed(ZK_TARGET_PLUS));
        snprintf(value, sizeof value, "%d min", g_view.sheet.minutes);
        set_tracked(g_w.value, value, 0);
        center_pair(g_w.value_box, NULL, 0, 0, g_w.value, 0);
        paint_box(g_w.run, COL_TEAL, COL_TEAL, 2, 16, LV_BORDER_SIDE_FULL);
        text_color(g_w.run_tx, COL_WHITE);
        set_tracked(g_w.run_tx, ZK_WORD_RUN, 0);
        recolor(g_w.run_ic, COL_WHITE);
        center_pair(g_w.run, g_w.run_ic, 28, 28, g_w.run_tx, 8);
        clickable(g_w.run, listed(ZK_TARGET_RUN));
    }
    if (full) {
        rel(&L->sheet, &L->cancel, g_w.cancel);
        rel(&L->sheet, &L->stop_all, g_w.stop_all);
        paint_box(g_w.stop_all, COL_STOP, COL_BAND, 4, 16, LV_BORDER_SIDE_BOTTOM);
        text_color(g_w.stop_all_tx, COL_WHITE);
        use_font(g_w.stop_all_tx, &zk_font_b_30, 1);
        set_tracked(g_w.stop_all_tx, ZK_WORD_STOP_ALL, 0);
        recolor(g_w.stop_all_ic, COL_WHITE);
        center_pair(g_w.stop_all, g_w.stop_all_ic, 40, 40, g_w.stop_all_tx, 10);
        clickable(g_w.stop_all, listed(ZK_TARGET_STOP_ALL));
        use_font(g_w.cancel_tx, &zk_font_m_28, 0);
    } else {
        use_font(g_w.cancel_tx, &zk_font_m_26, 0);
    }
    if (run || full || power) {
        if (power) {
            rel(&L->sheet, &L->cancel, g_w.cancel);
        }
        paint_box(g_w.cancel, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
        text_color(g_w.cancel_tx, COL_INK);
        set_tracked(g_w.cancel_tx, ZK_WORD_CANCEL, 0);
        center_pair(g_w.cancel, NULL, 0, 0, g_w.cancel_tx, 0);
        clickable(g_w.cancel, listed(ZK_TARGET_CANCEL));
    }
    if (power) {
        rel(&L->sheet, &L->confirm, g_w.confirm);
        paint_box(g_w.confirm, COL_STOP, COL_BAND, 4, 16, LV_BORDER_SIDE_BOTTOM);
        use_font(g_w.confirm_tx, &zk_font_sb_26, 0);
        text_color(g_w.confirm_tx, COL_WHITE);
        set_tracked(g_w.confirm_tx, ZK_WORD_CONFIRM, 0);
        center_pair(g_w.confirm, NULL, 0, 0, g_w.confirm_tx, 0);
        clickable(g_w.confirm, listed(ZK_TARGET_POWER_CONFIRM));
    }
    if (kind == ZK_SHEET_OVERLAP || kind == ZK_SHEET_STOP_STATION) {
        rel(&L->sheet, &L->ok, g_w.ok);
        paint_box(g_w.ok, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
        use_font(g_w.ok_tx, &zk_font_m_26, 0);
        text_color(g_w.ok_tx, COL_INK);
        set_tracked(g_w.ok_tx, ZK_WORD_OK, 0);
        center_pair(g_w.ok, NULL, 0, 0, g_w.ok_tx, 0);
        clickable(g_w.ok, listed(ZK_TARGET_OK));
    }
}

/* Absolute y of a sheet child: sheet y 16 + 2 px border + local. */
enum {
    SCHED_ORG = 18,
    SCHED_NAME0 = 66,
    SCHED_LH = 35,
    SCHED_META_H = 22,
    SCHED_GAP_META = 4,
    SCHED_GAP_AFTER = 8,
    SCHED_NEXT_CLEAR = 224,
    SCHED_W = 728,
    SCHED_W_NEXT = 350,
    SCHED_X = 20
};

static int sched_w(int abs_y, int line_h, int next_on)
{
    int w = SCHED_W;
    /* Text origin is the sheet content edge plus SCHED_X. Stop before the Diagnostics control. */
    if (abs_y < ZK_DIAG_BTN_Y + ZK_DIAG_BTN_H && abs_y + line_h > ZK_DIAG_BTN_Y) {
        int cap = ZK_DIAG_BTN_X - ZK_GAP_MIN - (SCHED_ORG + SCHED_X);
        if (cap < w) {
            w = cap;
        }
    }
    if (next_on && abs_y + line_h > SCHED_NEXT_CLEAR && SCHED_W_NEXT < w) {
        w = SCHED_W_NEXT;
    }
    return w;
}

static void apply_sched(const zk_layout_rects *L)
{
    const zk_sched_copy_t *sc = &g_view.sched;
    int on = g_screen == ZK_SCREEN_SCHEDULES;
    int i;
    int abs_y = SCHED_NAME0;
    char lab[160];
    int lab_ell;
    place(g_w.sched, ZK_SHEET_X, ZK_SHEET_Y, ZK_SHEET_W, ZK_SHEET_H);
    /* Next is a screen sibling, not a sheet child: the sheet border would inset it by 2 px. */
    if (L->next.w > 0) {
        place(g_w.next, L->next.x, L->next.y, L->next.w, L->next.h);
    }
    show(g_w.sched, on);
    if (!on) {
        show(g_w.next, 0);
        return;
    }
    paint_box(g_w.sched, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
    clickable(g_w.sched, 1);
    use_font(g_w.sc_label, &zk_font_sb_18, 1);
    text_color(g_w.sc_label, COL_LABEL);
    lab_ell = fit_text(lab, sizeof lab, sc->label, &zk_font_sb_18, 1, SCHED_W, 1);
    set_tracked(g_w.sc_label, lab[0] ? lab : sc->label, lab_ell);
    lv_label_set_long_mode(g_w.sc_label, LV_LABEL_LONG_WRAP);
    place(g_w.sc_label, SCHED_X, 18, SCHED_W, SCHED_META_H);
    show(g_w.sc_label, 1);
    for (i = 0; i < 2; i++) {
        int row = i < sc->n_rows && sc->rows[i].on;
        char broken[192];
        char line1[192];
        char line2[192];
        char meta[192];
        int nlines = 0;
        int first_w;
        int rest_w;
        int ell;
        int name_h;
        int local_y;
        int meta_w;
        const char *nl;
        uint32_t ink;
        show(g_w.sc_name[i], 0);
        show(g_w.sc_name2[i], 0);
        show(g_w.sc_meta[i], 0);
        if (!row) {
            continue;
        }
        first_w = sched_w(abs_y, SCHED_LH, sc->next_on);
        rest_w = sched_w(abs_y + SCHED_LH, SCHED_LH, sc->next_on);
        ell = fit_wrapped(broken, sizeof broken, sc->rows[i].name, &zk_font_lit_32, 0, first_w, rest_w, 2, 1, &nlines);
        if (nlines < 1) {
            nlines = 1;
        }
        if (nlines > 2) {
            nlines = 2;
        }
        name_h = nlines * SCHED_LH;
        local_y = abs_y - SCHED_ORG;
        ink = sc->rows[i].enabled ? COL_INK : COL_MUTED;
        nl = strchr(broken, '\n');
        use_font(g_w.sc_name[i], &zk_font_lit_32, 0);
        use_font(g_w.sc_name2[i], &zk_font_lit_32, 0);
        text_color(g_w.sc_name[i], ink);
        text_color(g_w.sc_name2[i], ink);
        lv_label_set_long_mode(g_w.sc_name[i], LV_LABEL_LONG_WRAP);
        lv_label_set_long_mode(g_w.sc_name2[i], LV_LABEL_LONG_WRAP);
        if (nlines == 2 && nl && first_w != rest_w) {
            copy_span(line1, sizeof line1, broken, (uint32_t)(nl - broken));
            copy_cap(line2, sizeof line2, nl + 1);
            set_tracked(g_w.sc_name[i], line1[0] ? line1 : " ", 0);
            set_tracked(g_w.sc_name2[i], line2[0] ? line2 : " ", ell);
            place(g_w.sc_name[i], SCHED_X, local_y, first_w, SCHED_LH);
            place(g_w.sc_name2[i], SCHED_X, local_y + SCHED_LH, rest_w, SCHED_LH);
            show(g_w.sc_name[i], 1);
            show(g_w.sc_name2[i], 1);
        } else {
            int w = nlines <= 1 ? first_w : (first_w < rest_w ? first_w : rest_w);
            set_tracked(g_w.sc_name[i], broken[0] ? broken : " ", ell);
            place(g_w.sc_name[i], SCHED_X, local_y, w, name_h);
            show(g_w.sc_name[i], 1);
            show(g_w.sc_name2[i], 0);
        }
        abs_y += name_h + SCHED_GAP_META;
        meta_w = sched_w(abs_y, SCHED_META_H, sc->next_on);
        ellipsize_line(meta, sizeof meta, sc->rows[i].meta, &zk_font_r_22, 0, meta_w);
        use_font(g_w.sc_meta[i], &zk_font_r_22, 0);
        text_color(g_w.sc_meta[i], COL_MUTED);
        lv_label_set_long_mode(g_w.sc_meta[i], LV_LABEL_LONG_WRAP);
        set_tracked(g_w.sc_meta[i], meta[0] ? meta : " ", strstr(meta, ZK_TEXT_ELLIPSIS) != NULL);
        place(g_w.sc_meta[i], SCHED_X, abs_y - SCHED_ORG, meta_w, SCHED_META_H);
        show(g_w.sc_meta[i], 1);
        abs_y += SCHED_META_H + SCHED_GAP_AFTER;
    }
    show(g_w.sc_empty, sc->n_rows == 0);
    show(g_w.sc_empty_body, sc->n_rows == 0);
    if (sc->n_rows == 0) {
        use_font(g_w.sc_empty, &zk_font_lit_32, 0);
        text_color(g_w.sc_empty, COL_INK);
        set_tracked(g_w.sc_empty, sc->empty_title, 0);
        place(g_w.sc_empty, SCHED_X, 48, SCHED_W, 36);
        use_font(g_w.sc_empty_body, &zk_font_r_22, 0);
        text_color(g_w.sc_empty_body, COL_MUTED);
        set_tracked(g_w.sc_empty_body, sc->empty_body, 0);
        place(g_w.sc_empty_body, SCHED_X, 88, SCHED_W, SCHED_META_H);
    }
    /* Pinned beside Diagnostics. x=0 is the sheet content edge (absolute 18), so the line fits. */
    {
        int note_y = ZK_DIAG_BTN_Y + (ZK_DIAG_BTN_H - SCHED_META_H) / 2 - SCHED_ORG;
        int note_w = ZK_DIAG_BTN_X - ZK_GAP_MIN - SCHED_ORG;
        use_font(g_w.sc_note, &zk_font_m_18, 0);
        text_color(g_w.sc_note, COL_MUTED);
        lv_label_set_long_mode(g_w.sc_note, LV_LABEL_LONG_CLIP);
        set_tracked(g_w.sc_note, sc->note, 0);
        place(g_w.sc_note, 0, note_y, note_w, SCHED_META_H);
    }
    show(g_w.sc_note, 1);
    show(g_w.next, sc->next_on);
    if (sc->next_on) {
        paint_box(g_w.next, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
        use_font(g_w.next_tx, &zk_font_m_26, 0);
        text_color(g_w.next_tx, COL_INK);
        set_tracked(g_w.next_tx, ZK_WORD_NEXT, 0);
        center_pair(g_w.next, NULL, 0, 0, g_w.next_tx, 0);
        clickable(g_w.next, listed(ZK_TARGET_SCHED_NEXT));
    }
}

static const char *diag_key(int i)
{
    static const char *keys[] = {"Wi-Fi", "Signal", "Link rate", "Address", "Gateway", "Loopback",
                                 "LAN",   "Last poll", "Uptime", "Kiosk",   "Daemon"};
    if (i < 0 || i >= DIAG_ROWS) {
        return "";
    }
    return keys[i];
}

static const char *diag_value(const zk_diag_view_t *v, int i)
{
    if (!v) {
        return "";
    }
    switch (i) {
    case 0:
        return v->wifi;
    case 1:
        return v->signal;
    case 2:
        return v->rate;
    case 3:
        return v->address;
    case 4:
        return v->gateway;
    case 5:
        return v->loopback;
    case 6:
        return v->lan;
    case 7:
        return v->last_poll;
    case 8:
        return v->uptime;
    case 9:
        return v->kiosk_ver;
    case 10:
        return v->daemon_ver;
    default:
        return "";
    }
}

/* Status rows plus Restart and Shut down. The bar still has Home, Pause or Resume, and STOP. */
static void apply_diag(void)
{
    int on_btn = g_screen == ZK_SCREEN_SCHEDULES;
    int on = g_screen == ZK_SCREEN_DIAGNOSTICS;
    zk_rect card;
    zk_diag_view_t view;
    int ready = 0;
    int i;
    show(g_w.diag_btn, on_btn);
    show(g_w.diag, on);
    if (on_btn && g_w.diag_btn) {
        place(g_w.diag_btn, ZK_DIAG_BTN_X, ZK_DIAG_BTN_Y, ZK_DIAG_BTN_W, ZK_DIAG_BTN_H);
        paint_box(g_w.diag_btn, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
        use_font(g_w.diag_tx, &zk_font_m_18, 0);
        text_color(g_w.diag_tx, COL_INK);
        set_tracked(g_w.diag_tx, ZK_WORD_DIAGNOSTICS, 0);
        center_pair(g_w.diag_btn, NULL, 0, 0, g_w.diag_tx, 0);
        clickable(g_w.diag_btn, listed(ZK_TARGET_DIAG));
    }
    if (!on) {
        return;
    }
    zk_diag_live_copy(&view, &ready);
    place(g_w.diag, ZK_SHEET_X, ZK_SHEET_Y, ZK_SHEET_W, ZK_SHEET_H);
    paint_box(g_w.diag, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
    clickable(g_w.diag, 1);
    use_font(g_w.diag_title, &zk_font_sb_18, 1);
    text_color(g_w.diag_title, COL_LABEL);
    set_tracked(g_w.diag_title, ZK_DIAG_TITLE, 0);
    place(g_w.diag_title, 20, 14, 510, 22);
    show(g_w.diag_title, 1);
    for (i = 0; i < DIAG_ROWS; i++) {
        const char *val = ready ? diag_value(&view, i) : "Checking";
        int y = 44 + i * 24;
        use_font(g_w.diag_k[i], &zk_font_m_18, 0);
        text_color(g_w.diag_k[i], COL_MUTED);
        set_tracked(g_w.diag_k[i], diag_key(i), 0);
        place(g_w.diag_k[i], 20, y, 148, 22);
        show(g_w.diag_k[i], 1);
        use_font(g_w.diag_v[i], &zk_font_r_20, 0);
        text_color(g_w.diag_v[i], COL_INK);
        set_tracked(g_w.diag_v[i], val && val[0] ? val : "Checking", 0);
        place(g_w.diag_v[i], 180, y, 350, 22);
        show(g_w.diag_v[i], 1);
    }
    card.x = ZK_SHEET_X;
    card.y = ZK_SHEET_Y;
    card.w = ZK_SHEET_W;
    card.h = ZK_SHEET_H;
    sheet_at(&card, ZK_PWR_BTN_X, ZK_PWR_RESTART_Y, ZK_PWR_BTN_W, ZK_PWR_BTN_H, g_w.restart);
    sheet_at(&card, ZK_PWR_BTN_X, ZK_PWR_SHUT_Y, ZK_PWR_BTN_W, ZK_PWR_BTN_H, g_w.shutdown);
    paint_box(g_w.restart, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
    paint_box(g_w.shutdown, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
    use_font(g_w.restart_tx, &zk_font_m_20, 0);
    use_font(g_w.shutdown_tx, &zk_font_m_20, 0);
    text_color(g_w.restart_tx, COL_INK);
    text_color(g_w.shutdown_tx, COL_INK);
    set_tracked(g_w.restart_tx, ZK_WORD_RESTART_PI, 0);
    set_tracked(g_w.shutdown_tx, ZK_WORD_SHUTDOWN_PI, 0);
    center_pair(g_w.restart, NULL, 0, 0, g_w.restart_tx, 0);
    center_pair(g_w.shutdown, NULL, 0, 0, g_w.shutdown_tx, 0);
    clickable(g_w.restart, listed(ZK_TARGET_RESTART));
    clickable(g_w.shutdown, listed(ZK_TARGET_SHUTDOWN));
    show(g_w.restart, 1);
    show(g_w.shutdown, 1);
}

/* Shown only while the hero headline is "Can't reach controller". */
static void apply_details(void)
{
    int on = g_screen == ZK_SCREEN_HOME && g_view.hero.style == ZK_HERO_OFFLINE;
    show(g_w.details, on);
    if (!on || !g_w.details) {
        return;
    }
    place(g_w.details, ZK_DETAILS_X, ZK_DETAILS_Y, ZK_DETAILS_W, ZK_DETAILS_H);
    paint_box(g_w.details, COL_CREAM, COL_LINE, 2, 16, LV_BORDER_SIDE_FULL);
    use_font(g_w.details_tx, &zk_font_m_18, 0);
    text_color(g_w.details_tx, COL_INK);
    set_tracked(g_w.details_tx, ZK_WORD_DETAILS, 0);
    center_pair(g_w.details, NULL, 0, 0, g_w.details_tx, 0);
    clickable(g_w.details, listed(ZK_TARGET_DETAILS));
}

static void sync_hits(void)
{
    int i;
    memset(g_w.hit, 0, sizeof g_w.hit);
    g_w.hit[ZK_TARGET_HERO] = g_w.hero;
    g_w.hit[ZK_TARGET_PAUSE] = g_w.pause;
    g_w.hit[ZK_TARGET_RESUME] = g_w.pause;
    g_w.hit[ZK_TARGET_STOP] = g_w.stop;
    g_w.hit[ZK_TARGET_SCHEDULES] = g_w.sched_btn;
    g_w.hit[ZK_TARGET_HOME] = g_w.sched_btn;
    g_w.hit[ZK_TARGET_SCHED_NEXT] = g_w.next;
    g_w.hit[ZK_TARGET_DIAG] = g_w.diag_btn;
    g_w.hit[ZK_TARGET_DETAILS] = g_w.details;
    g_w.hit[ZK_TARGET_MINUS] = g_w.minus;
    g_w.hit[ZK_TARGET_PLUS] = g_w.plus;
    g_w.hit[ZK_TARGET_CANCEL] = g_w.cancel;
    g_w.hit[ZK_TARGET_RUN] = g_w.run;
    g_w.hit[ZK_TARGET_STOP_ALL] = g_w.stop_all;
    g_w.hit[ZK_TARGET_OK] = g_w.ok;
    g_w.hit[ZK_TARGET_RESTART] = g_w.restart;
    g_w.hit[ZK_TARGET_SHUTDOWN] = g_w.shutdown;
    g_w.hit[ZK_TARGET_POWER_CONFIRM] = g_w.confirm;
    for (i = 0; i < ZK_MAX_SHOWN; i++) {
        g_w.hit[ZK_TARGET_TILE0 + i] = g_w.tile[i];
    }
}

static void build_tree(lv_obj_t *scr)
{
    int i;
    blit_a8(&zk_icon_stop_oct_84, 44, 44, g_oct44, &g_oct44_dsc);
    blit_a8(&zk_icon_stop_oct_84, 40, 40, g_oct40, &g_oct40_dsc);
    blit_a8(&zk_icon_play_44, 30, 30, g_play30, &g_play30_dsc);
    blit_a8(&zk_icon_play_44, 28, 28, g_play28, &g_play28_dsc);
    blit_a8(&zk_icon_drop_30, 20, 20, g_drop20, &g_drop20_dsc);
    blit_a8(&zk_icon_list_52, 28, 28, g_cal28, &g_cal28_dsc);
    blit_a8(&zk_icon_back_44, 28, 28, g_back28, &g_back28_dsc);
    build_warn();
    tracks_reset();

    g_w.hero = make_box(scr);
    place(g_w.hero, ZK_HERO_X, ZK_HERO_Y, ZK_HERO_W, ZK_HERO_H);
    listen(g_w.hero);
    mark_lab("hero_label", 0);
    g_w.h_label = make_label(g_w.hero, &zk_font_sb_18, COL_LABEL);
    mark_lab("hero_headline", 0);
    g_w.h_head = make_label(g_w.hero, &zk_font_lit_48, COL_INK);
    mark_lab("hero_time", 0);
    g_w.h_time = make_label(g_w.hero, &zk_font_sb_36, COL_TEXT);
    mark_lab("hero_secondary", 0);
    g_w.h_sub = make_label(g_w.hero, &zk_font_r_26, COL_MUTED);
    g_w.warn = make_icon(g_w.hero, &g_warn_dsc);

    g_w.rain = make_box(scr);
    lv_obj_set_style_bg_opa(g_w.rain, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(g_w.rain, 0, 0);
    place(g_w.rain, ZK_RAIN_X, ZK_RAIN_Y, ZK_RAIN_W, ZK_RAIN_H);
    mark_lab("rain_text", 0);
    g_w.rain_tx = make_label(g_w.rain, &zk_font_m_20, COL_TEXT);
    place(g_w.rain_tx, 0, 0, 328, 22);
    g_w.rain_meter = make_box(g_w.rain);
    place(g_w.rain_meter, 0, 26, ZK_RAIN_TRACK, 10);
    paint_box(g_w.rain_meter, COL_CREAM, COL_TEAL_INK, 2, 5, LV_BORDER_SIDE_FULL);
    lv_obj_set_style_bg_opa(g_w.rain_meter, LV_OPA_TRANSP, 0);
    g_w.rain_fill = make_box(g_w.rain_meter);
    paint_box(g_w.rain_fill, COL_TEAL_INK, COL_TEAL_INK, 0, 2, LV_BORDER_SIDE_NONE);
    mark_lab("rain_0", 0);
    g_w.rain_0 = make_label(g_w.rain, &zk_font_m_18, COL_MUTED);
    set_tracked(g_w.rain_0, "0", 0);
    place(g_w.rain_0, 0, 40, 40, 20);
    mark_lab("rain_1", 0);
    g_w.rain_1 = make_label(g_w.rain, &zk_font_m_18, COL_MUTED);
    set_tracked(g_w.rain_1, "1 in", 0);
    place(g_w.rain_1, 268, 40, 60, 20);
    lv_obj_set_style_text_align(g_w.rain_1, LV_TEXT_ALIGN_RIGHT, 0);

    for (i = 0; i < ZK_MAX_SHOWN; i++) {
        g_w.tile[i] = make_box(scr);
        listen(g_w.tile[i]);
        mark_lab_n("tile_title", i, 0);
        g_w.title[i] = make_label(g_w.tile[i], &zk_font_lit_26, COL_INK);
        mark_lab_n("tile_ln", i, 0);
        g_w.title_ln[i] = make_quiet_label(g_w.tile[i], &zk_font_lit_26, COL_INK);
        remember(g_w.title_ln[i]);
        mark_lab_n("tile_rest", i, 0);
        g_w.title_rest[i] = make_quiet_label(g_w.tile[i], &zk_font_lit_26, COL_INK);
        remember(g_w.title_rest[i]);
        g_w.slot[i] = make_box(g_w.tile[i]);
        lv_obj_set_style_bg_opa(g_w.slot[i], LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(g_w.slot[i], 0, 0);
        g_w.bar[i] = make_box(g_w.slot[i]);
        g_w.fill[i] = make_box(g_w.bar[i]);
        mark_lab_n("tile_slot", i, 0);
        g_w.slot_tx[i] = make_label(g_w.slot[i], &zk_font_r_20, COL_MUTED);
        lv_label_set_long_mode(g_w.slot_tx[i], LV_LABEL_LONG_CLIP);
        /* On the status line, not in front of the name. 20 px, spec v1.2.
         * A tile child, so it stays visible when the slot has no text. */
        g_w.drop[i] = make_icon(g_w.tile[i], &g_drop20_dsc);
        show(g_w.drop[i], 0);
    }

    g_w.pause = make_box(scr);
    listen(g_w.pause);
    g_w.pause_ic = make_icon(g_w.pause, &zk_icon_cloud_36);
    mark_lab("pause_word", 0);
    g_w.pause_tx = make_label(g_w.pause, &zk_font_m_26, COL_INK);
    lv_label_set_long_mode(g_w.pause_tx, LV_LABEL_LONG_CLIP);

    g_w.stop = make_box(scr);
    listen(g_w.stop);
    g_w.stop_ic = make_icon(g_w.stop, &g_oct44_dsc);
    mark_lab("stop_word", 0);
    g_w.stop_tx = make_label(g_w.stop, &zk_font_b_36, COL_STOP);
    lv_label_set_long_mode(g_w.stop_tx, LV_LABEL_LONG_CLIP);

    g_w.sched_btn = make_box(scr);
    listen(g_w.sched_btn);
    g_w.sched_ic = make_icon(g_w.sched_btn, &g_cal28_dsc);
    mark_lab("sched_word", 0);
    g_w.sched_tx = make_label(g_w.sched_btn, &zk_font_r_22, COL_INK);
    lv_label_set_long_mode(g_w.sched_tx, LV_LABEL_LONG_CLIP);

    g_w.sched = make_box(scr);
    listen(g_w.sched);
    mark_lab("sched_label", 0);
    g_w.sc_label = make_label(g_w.sched, &zk_font_sb_18, COL_LABEL);
    lv_label_set_long_mode(g_w.sc_label, LV_LABEL_LONG_WRAP);
    mark_lab("sched_name0", 0);
    g_w.sc_name[0] = make_label(g_w.sched, &zk_font_lit_32, COL_INK);
    lv_label_set_long_mode(g_w.sc_name[0], LV_LABEL_LONG_WRAP);
    mark_lab("sched_name0b", 0);
    g_w.sc_name2[0] = make_label(g_w.sched, &zk_font_lit_32, COL_INK);
    lv_label_set_long_mode(g_w.sc_name2[0], LV_LABEL_LONG_WRAP);
    show(g_w.sc_name2[0], 0);
    mark_lab("sched_meta0", 0);
    g_w.sc_meta[0] = make_label(g_w.sched, &zk_font_r_22, COL_MUTED);
    lv_label_set_long_mode(g_w.sc_meta[0], LV_LABEL_LONG_WRAP);
    mark_lab("sched_name1", 0);
    g_w.sc_name[1] = make_label(g_w.sched, &zk_font_lit_32, COL_INK);
    lv_label_set_long_mode(g_w.sc_name[1], LV_LABEL_LONG_WRAP);
    mark_lab("sched_name1b", 0);
    g_w.sc_name2[1] = make_label(g_w.sched, &zk_font_lit_32, COL_INK);
    lv_label_set_long_mode(g_w.sc_name2[1], LV_LABEL_LONG_WRAP);
    show(g_w.sc_name2[1], 0);
    mark_lab("sched_meta1", 0);
    g_w.sc_meta[1] = make_label(g_w.sched, &zk_font_r_22, COL_MUTED);
    lv_label_set_long_mode(g_w.sc_meta[1], LV_LABEL_LONG_WRAP);
    mark_lab("sched_note", 0);
    g_w.sc_note = make_label(g_w.sched, &zk_font_r_22, COL_MUTED);
    lv_label_set_long_mode(g_w.sc_note, LV_LABEL_LONG_WRAP);
    mark_lab("sched_empty", 0);
    g_w.sc_empty = make_label(g_w.sched, &zk_font_lit_32, COL_INK);
    lv_label_set_long_mode(g_w.sc_empty, LV_LABEL_LONG_CLIP);
    mark_lab("sched_empty_body", 0);
    g_w.sc_empty_body = make_label(g_w.sched, &zk_font_r_22, COL_MUTED);
    lv_label_set_long_mode(g_w.sc_empty_body, LV_LABEL_LONG_CLIP);
    g_w.next = make_box(scr);
    listen(g_w.next);
    mark_lab("next_word", 0);
    g_w.next_tx = make_label(g_w.next, &zk_font_m_26, COL_INK);
    lv_label_set_long_mode(g_w.next_tx, LV_LABEL_LONG_CLIP);
    show(g_w.next, 0);
    show(g_w.sched, 0);

    g_w.diag_btn = make_box(scr);
    listen(g_w.diag_btn);
    mark_lab("diag_word", 0);
    g_w.diag_tx = make_label(g_w.diag_btn, &zk_font_m_18, COL_INK);
    lv_label_set_long_mode(g_w.diag_tx, LV_LABEL_LONG_CLIP);
    show(g_w.diag_btn, 0);

    g_w.diag = make_box(scr);
    listen(g_w.diag);
    mark_lab("diag_title", 0);
    g_w.diag_title = make_label(g_w.diag, &zk_font_sb_18, COL_LABEL);
    lv_label_set_long_mode(g_w.diag_title, LV_LABEL_LONG_CLIP);
    for (i = 0; i < DIAG_ROWS; i++) {
        mark_lab_n("diag_k", i, 0);
        g_w.diag_k[i] = make_label(g_w.diag, &zk_font_m_18, COL_MUTED);
        lv_label_set_long_mode(g_w.diag_k[i], LV_LABEL_LONG_CLIP);
        mark_lab_n("diag_v", i, 0);
        g_w.diag_v[i] = make_label(g_w.diag, &zk_font_r_20, COL_INK);
        lv_label_set_long_mode(g_w.diag_v[i], LV_LABEL_LONG_CLIP);
    }
    g_w.restart = make_box(g_w.diag);
    listen(g_w.restart);
    mark_lab("restart_word", 0);
    g_w.restart_tx = make_label(g_w.restart, &zk_font_m_20, COL_INK);
    lv_label_set_long_mode(g_w.restart_tx, LV_LABEL_LONG_CLIP);
    g_w.shutdown = make_box(g_w.diag);
    listen(g_w.shutdown);
    mark_lab("shutdown_word", 0);
    g_w.shutdown_tx = make_label(g_w.shutdown, &zk_font_m_20, COL_INK);
    lv_label_set_long_mode(g_w.shutdown_tx, LV_LABEL_LONG_CLIP);
    show(g_w.restart, 0);
    show(g_w.shutdown, 0);
    show(g_w.diag, 0);

    g_w.details = make_box(scr);
    listen(g_w.details);
    mark_lab("details_word", 0);
    g_w.details_tx = make_label(g_w.details, &zk_font_m_18, COL_INK);
    lv_label_set_long_mode(g_w.details_tx, LV_LABEL_LONG_CLIP);
    show(g_w.details, 0);

    g_w.sheet = make_box(scr);
    listen(g_w.sheet);
    mark_lab("sheet_label", 0);
    g_w.s_label = make_label(g_w.sheet, &zk_font_sb_18, COL_LABEL);
    mark_lab("sheet_title", 0);
    g_w.s_title = make_label(g_w.sheet, &zk_font_lit_32, COL_INK);
    mark_lab("sheet_time", 0);
    g_w.s_time = make_label(g_w.sheet, &zk_font_sb_36, COL_TEXT);
    mark_lab("sheet_body", 0);
    g_w.s_body = make_label(g_w.sheet, &zk_font_r_22, COL_MUTED);

    g_w.minus = make_box(g_w.sheet);
    listen(g_w.minus);
    g_w.minus_bar = make_box(g_w.minus);
    mark_lab("minus_word", 0);
    g_w.minus_tx = make_label(g_w.minus, &zk_font_m_28, COL_INK);
    g_w.plus = make_box(g_w.sheet);
    listen(g_w.plus);
    g_w.plus_h = make_box(g_w.plus);
    g_w.plus_v = make_box(g_w.plus);
    mark_lab("plus_word", 0);
    g_w.plus_tx = make_label(g_w.plus, &zk_font_m_28, COL_INK);
    g_w.value_box = make_box(g_w.sheet);
    lv_obj_set_style_bg_opa(g_w.value_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(g_w.value_box, 0, 0);
    lv_obj_set_style_border_opa(g_w.value_box, LV_OPA_TRANSP, 0);
    g_w.value = make_label(g_w.value_box, &zk_font_lit_40, COL_INK);
    lv_label_set_long_mode(g_w.value, LV_LABEL_LONG_CLIP);

    g_w.cancel = make_box(g_w.sheet);
    listen(g_w.cancel);
    mark_lab("cancel_word", 0);
    g_w.cancel_tx = make_label(g_w.cancel, &zk_font_m_26, COL_INK);
    g_w.confirm = make_box(g_w.sheet);
    listen(g_w.confirm);
    mark_lab("confirm_word", 0);
    g_w.confirm_tx = make_label(g_w.confirm, &zk_font_sb_26, COL_WHITE);
    lv_label_set_long_mode(g_w.confirm_tx, LV_LABEL_LONG_CLIP);
    show(g_w.confirm, 0);
    g_w.run = make_box(g_w.sheet);
    listen(g_w.run);
    g_w.run_ic = make_icon(g_w.run, &g_play28_dsc);
    mark_lab("run_word", 0);
    g_w.run_tx = make_label(g_w.run, &zk_font_sb_26, COL_WHITE);
    g_w.stop_all = make_box(g_w.sheet);
    listen(g_w.stop_all);
    g_w.stop_all_ic = make_icon(g_w.stop_all, &g_oct40_dsc);
    mark_lab("stop_all_word", 0);
    g_w.stop_all_tx = make_label(g_w.stop_all, &zk_font_b_30, COL_WHITE);
    g_w.ok = make_box(g_w.sheet);
    listen(g_w.ok);
    mark_lab("ok_word", 0);
    g_w.ok_tx = make_label(g_w.ok, &zk_font_m_26, COL_INK);

    g_w.hit[ZK_TARGET_HERO] = g_w.hero;
    g_built = 1;
}

static void log_hero(void);

static void paint(void)
{
    zk_layout_rects L;
    zk_repaint_ctx_t ctx;
    frame_t now;
    int ev;
    int i;
    zk_layout_rects_of(g_screen, &g_lin, &L);
    g_ntg = zk_layout_targets(g_screen, &g_lin, g_tg, TG_MAX);
    if (g_ntg > TG_MAX) {
        g_ntg = TG_MAX;
    }
    apply_hero();
    apply_rain();
    apply_tiles(&L);
    apply_bar(&L);
    apply_sched(&L);
    apply_sheet(&L);
    apply_diag();
    apply_details();
    sync_hits();
    for (i = 1; i < HIT_N; i++) {
        if (g_w.hit[i]) {
            lv_obj_remove_state(g_w.hit[i], LV_STATE_PRESSED);
        }
    }
    capture(&now);
    ev = pick_event(&g_prev, &now, &ctx);
    log_dirty(ev, &ctx);
    g_prev = now;
    g_retry_pulse = 0;
    g_ready = 1;
    log_hero();
}

/* One log line. A drawn break and a non-breaking space still read as the sentence. */
static void flatten_hero_log(char *s)
{
    char *r;
    char *w;
    if (!s) {
        return;
    }
    r = s;
    w = s;
    while (*r) {
        if (*r == '\n') {
            *w++ = ' ';
            r++;
            continue;
        }
        if ((unsigned char)r[0] == 0xC2 && (unsigned char)r[1] == 0xA0) {
            *w++ = ' ';
            r += 2;
            continue;
        }
        *w++ = *r++;
    }
    *w = 0;
}

static void log_hero(void)
{
    const char *env;
    static char prev[512];
    char line[512];
    env = getenv("ZK_HERO_LOG");
    if (!env || strcmp(env, "1") != 0) {
        return;
    }
    snprintf(line, sizeof line, "HERO %s | %s", g_view.hero.headline, g_view.hero.secondary);
    flatten_hero_log(line);
    if (strcmp(prev, line) == 0) {
        return;
    }
    snprintf(prev, sizeof prev, "%s", line);
    fprintf(stderr, "%s\n", line);
    fflush(stderr);
}

void zk_ui_debug_set_stop(int phase)
{
    g_stop_hold = phase;
}

void zk_ui_debug_tap(int x, int y)
{
    apply_id(zk_hit_test(g_tg, g_ntg, x, y));
    zk_ui_refresh();
}

int zk_ui_debug_label_boxes(zk_ui_label_box_t *out, int cap)
{
    lv_obj_t *scr;
    int i;
    if (g_lab_overflow || !out || cap < g_nlabs) {
        return -1;
    }
    scr = lv_screen_active();
    if (scr) {
        lv_obj_update_layout(scr);
    }
    for (i = 0; i < g_nlabs; i++) {
        zk_ui_label_box_t *b = &out[i];
        lv_obj_t *o = g_labs[i].obj;
        lv_obj_t *p;
        lv_area_t a;
        lv_area_t pa;
        const char *t;
        memset(b, 0, sizeof *b);
        copy_cap(b->id, sizeof b->id, g_labs[i].id);
        b->clamped = g_labs[i].clamped;
        if (!o) {
            continue;
        }
        b->visible = lv_obj_is_visible(o) ? 1 : 0;
        b->y_rel = (int)lv_obj_get_y(o);
        lv_obj_get_coords(o, &a);
        b->x = (int)a.x1;
        b->y = (int)a.y1;
        b->w = (int)lv_area_get_width(&a);
        b->h = (int)lv_area_get_height(&a);
        p = lv_obj_get_parent(o);
        if (p) {
            lv_obj_get_coords(p, &pa);
            b->parent_x = (int)pa.x1;
            b->parent_y = (int)pa.y1;
            b->parent_w = (int)lv_area_get_width(&pa);
            b->parent_h = (int)lv_area_get_height(&pa);
        }
        t = lv_label_get_text(o);
        copy_cap(b->text, sizeof b->text, t);
        b->font = lv_obj_get_style_text_font(o, LV_PART_MAIN);
        b->line_space = (int)lv_obj_get_style_text_line_space(o, LV_PART_MAIN);
        b->rgb = lv_color_to_u32(lv_obj_get_style_text_color(o, LV_PART_MAIN)) & 0xFFFFFFu;
    }
    return g_nlabs;
}

int zk_ui_debug_tile(int index, zk_ui_tile_dbg_t *out)
{
    lv_obj_t *tile;
    lv_color_t bg;
    lv_color_t bd;
    if (!out) {
        return 0;
    }
    memset(out, 0, sizeof *out);
    if (index < 0 || index >= g_w.n_tiles || index >= ZK_MAX_SHOWN) {
        return 0;
    }
    tile = g_w.tile[index];
    if (!tile || lv_obj_has_flag(tile, LV_OBJ_FLAG_HIDDEN)) {
        return 0;
    }
    {
        lv_obj_t *scr = lv_screen_active();
        if (scr) {
            lv_obj_update_layout(scr);
        }
    }
    out->present = 1;
    bg = lv_obj_get_style_bg_color(tile, LV_PART_MAIN);
    bd = lv_obj_get_style_border_color(tile, LV_PART_MAIN);
    out->bg = lv_color_to_u32(bg) & 0xFFFFFFu;
    out->border = lv_color_to_u32(bd) & 0xFFFFFFu;
    out->border_w = (int)lv_obj_get_style_border_width(tile, LV_PART_MAIN);
    out->on = out->bg == COL_TEAL ? 1 : 0;
    out->drop_visible = (g_w.drop[index] && lv_obj_is_visible(g_w.drop[index])) ? 1 : 0;
    if (out->drop_visible) {
        lv_area_t a;
        lv_obj_get_coords(g_w.drop[index], &a);
        out->drop_x = (int)a.x1;
        out->drop_y = (int)a.y1;
        out->drop_w = (int)lv_area_get_width(&a);
        out->drop_h = (int)lv_area_get_height(&a);
    }
    if (g_w.title_ln[index] && lv_obj_is_visible(g_w.title_ln[index])) {
        /* The first-line label is already placed past the icon. */
        out->line1_pad = 0;
    } else if (g_w.title[index]) {
        out->line1_pad = (int)lv_obj_get_style_pad_left(g_w.title[index], LV_PART_MAIN);
    }
    if (g_w.title[index]) {
        lv_color_t tc = lv_obj_get_style_text_color(g_w.title[index], LV_PART_MAIN);
        out->title_w = (int)lv_obj_get_width(g_w.title[index]);
        out->name_rgb = lv_color_to_u32(tc) & 0xFFFFFFu;
    }
    out->tile_w = (int)lv_obj_get_width(tile);
    return 1;
}

void zk_ui_set_fixture(const char *dir)
{
    if (!dir || !dir[0]) {
        g_fix[0] = 0;
        g_app.fixture_dir = NULL;
        return;
    }
    snprintf(g_fix, sizeof g_fix, "%s", dir);
    g_app.fixture_dir = g_fix;
}

void zk_ui_note_touch(void)
{
    g_idle_from = zk_platform_mono_ms();
    g_idle_ready = 1;
}

void zk_ui_debug_set_minutes(int minutes)
{
    g_minutes_hold = (minutes >= 1 && minutes <= 60) ? minutes : -1;
}

void zk_ui_debug_set_sched(int index)
{
    g_sched_hold = index;
}

static void fill_glyph(lv_obj_t *o, zk_ui_glyph_dbg_t *out)
{
    lv_area_t a;
    lv_color_t c;
    if (!out) {
        return;
    }
    memset(out, 0, sizeof *out);
    if (!o || !lv_obj_is_visible(o)) {
        return;
    }
    out->present = 1;
    lv_obj_get_coords(o, &a);
    out->x = (int)a.x1;
    out->y = (int)a.y1;
    out->w = (int)lv_area_get_width(&a);
    out->h = (int)lv_area_get_height(&a);
    c = lv_obj_get_style_bg_color(o, LV_PART_MAIN);
    out->color = lv_color_to_u32(c) & 0xFFFFFFu;
}

int zk_ui_debug_rain(zk_ui_rain_dbg_t *out)
{
    lv_color_t c;
    lv_area_t a;
    lv_obj_t *scr;
    if (!out) {
        return 0;
    }
    memset(out, 0, sizeof *out);
    if (!g_w.rain_meter || !g_w.rain_fill) {
        return 0;
    }
    scr = lv_screen_active();
    if (scr) {
        lv_obj_update_layout(scr);
    }
    out->present = 1;
    c = lv_obj_get_style_bg_color(g_w.rain_meter, LV_PART_MAIN);
    out->track_rgb = lv_color_to_u32(c) & 0xFFFFFFu;
    out->track_opa = (int)lv_obj_get_style_bg_opa(g_w.rain_meter, LV_PART_MAIN);
    c = lv_obj_get_style_border_color(g_w.rain_meter, LV_PART_MAIN);
    out->border_rgb = lv_color_to_u32(c) & 0xFFFFFFu;
    out->border_opa = (int)lv_obj_get_style_border_opa(g_w.rain_meter, LV_PART_MAIN);
    out->border_w = (int)lv_obj_get_style_border_width(g_w.rain_meter, LV_PART_MAIN);
    c = lv_obj_get_style_bg_color(g_w.rain_fill, LV_PART_MAIN);
    out->fill_rgb = lv_color_to_u32(c) & 0xFFFFFFu;
    out->fill_opa = (int)lv_obj_get_style_bg_opa(g_w.rain_fill, LV_PART_MAIN);
    out->text_opa = g_w.rain_tx ? (int)lv_obj_get_style_text_opa(g_w.rain_tx, LV_PART_MAIN) : 0;
    lv_obj_get_coords(g_w.rain_meter, &a);
    out->meter_x = (int)a.x1;
    out->meter_y = (int)a.y1;
    out->meter_w = (int)lv_area_get_width(&a);
    out->meter_h = (int)lv_area_get_height(&a);
    lv_obj_get_coords(g_w.rain_fill, &a);
    out->fill_x = (int)a.x1;
    out->fill_y = (int)a.y1;
    out->fill_w = (int)lv_area_get_width(&a);
    out->fill_h = (int)lv_area_get_height(&a);
    return 1;
}

int zk_ui_debug_glyphs(zk_ui_glyph_dbg_t *minus, zk_ui_glyph_dbg_t *plus_h, zk_ui_glyph_dbg_t *plus_v)
{
    lv_obj_t *scr = lv_screen_active();
    if (scr) {
        lv_obj_update_layout(scr);
    }
    fill_glyph(g_w.minus_bar, minus);
    fill_glyph(g_w.plus_h, plus_h);
    fill_glyph(g_w.plus_v, plus_v);
    return 1;
}

void zk_ui_debug_clear_override(void)
{
    g_override = -1;
    zk_ui_note_touch();
}

void zk_ui_debug_set_view(int screen, int pressed_target, int pick_chip)
{
    g_override = screen;
    g_power_sent = 0;
    g_pressed = pressed_target;
    g_minutes_hold = -1;
    g_sched_hold = -1;
    if (pick_chip >= 0) {
        g_station = pick_chip;
    }
    if (screen >= 0) {
        g_screen = (enum zk_screen)screen;
    } else {
        g_screen = ZK_SCREEN_HOME;
    }
    if (g_screen == ZK_SCREEN_SCHEDULES) {
        g_sched_i = 0;
    }
    g_min_key = -999;
}

static int width_r22(const char *text, size_t n, void *user)
{
    const lv_font_t *font = user ? (const lv_font_t *)user : &zk_font_r_22;
    if (!text || n == 0) {
        return 0;
    }
    return (int)lv_text_get_width(text, (uint32_t)n, font, 0);
}

void zk_ui_tick(void)
{
    zk_copy_src_t src;
    zk_view_in_t vin;
    zk_stop_phase_t phase;
    int unreachable;
    int watering;
    int manual;
    int paused;
    int key;
    lv_obj_t *scr;

    if (!g_built) {
        scr = lv_screen_active();
        if (!scr) {
            return;
        }
        build_tree(scr);
    }
    zk_data_get(&g_snap);
    unreachable = unreachable_of(&g_snap);
    watering = watering_of(&g_snap);
    manual = manual_of(&g_snap);
    paused = (g_snap.have_kiosk && g_snap.kiosk.pause.paused) ? 1 : 0;
    maybe_clear_confirmed(unreachable, watering, manual, paused);
    note_actions(&g_snap);
    advance_stop(&g_snap, unreachable, watering);
    maybe_retry();
    advance_stop(&g_snap, unreachable, watering);

    if (g_override >= 0) {
        g_screen = (enum zk_screen)g_override;
    } else if (g_stop_hold < 0) {
        int64_t now = zk_platform_mono_ms();
        int64_t limit = zk_idle_home_ms();
        if (!g_idle_ready) {
            g_idle_from = now;
            g_idle_ready = 1;
        } else if (now >= g_idle_from && zk_flow_idle_returns_home_limit(g_screen, now - g_idle_from, limit)) {
            /* Back to Home. Stop all is not confirmed. */
            g_screen = ZK_SCREEN_HOME;
            g_under = ZK_SCREEN_HOME;
            g_idle_from = now;
        }
    }
    key = (g_screen == ZK_SCREEN_SHEET_RUN || g_screen == ZK_SCREEN_SHEET_ANYWAY) ? ((int)g_screen * 100 + g_station)
                                                                                    : -1;
    memset(&src, 0, sizeof src);
    src.kiosk = g_snap.have_kiosk ? &g_snap.kiosk : NULL;
    src.have_kiosk = g_snap.have_kiosk;
    src.schedules = &g_snap.schedules;
    src.have_schedules = g_snap.have_schedules;
    src.unreachable = unreachable;
    src.wall = g_snap.wall;
    src.soil_doc = g_snap.have_soil_doc ? &g_snap.soil_doc : NULL;
    src.lasts = g_snap.lasts;
    src.n_lasts = g_snap.n_lasts;
    if (key != g_min_key) {
        g_min_key = key;
        if (key >= 0) {
            g_minutes = zk_usual_minutes(&src, g_station);
        }
    }
    if (g_minutes_hold >= 1 && g_minutes_hold <= 60) {
        g_minutes = g_minutes_hold;
    }
    phase = g_stop_hold >= 0 ? (zk_stop_phase_t)g_stop_hold : g_stop.phase;
    memset(&vin, 0, sizeof vin);
    vin.sheet_kind = sheet_kind_of(g_screen);
    vin.station_index = g_station;
    vin.minutes = g_minutes;
    vin.stop_phase = phase;
    /* Pending from the first in-flight POST, reachable or not. Copy picks the sentence. */
    vin.offline_pending = (phase == ZK_STOP_QUEUED || phase == ZK_STOP_WAIT) ? 1 : 0;
    vin.width_px = width_r22;
    vin.width_user = (void *)&zk_font_r_22;
    if (g_stop_hold < 0 && g_has_confirmed_at) {
        vin.confirmed_at = g_confirmed_at;
        vin.has_confirmed_at = 1;
    }
    vin.soil_cfg = &g_soil;
    if (g_sched_hold >= 0) {
        g_sched_i = g_sched_hold;
    }
    if (!g_snap.have_schedules || g_snap.schedules.n <= 0 || g_sched_i < 0 || g_sched_i >= g_snap.schedules.n) {
        g_sched_i = 0;
    }
    vin.sched_index = g_sched_i;
    zk_view_build(&src, &vin, &g_view);

    memset(&g_lin, 0, sizeof g_lin);
    g_lin.n_stations = g_snap.have_kiosk ? g_snap.kiosk.n_stations : 0;
    g_lin.paused = paused;
    g_lin.offline = unreachable;
    g_lin.stop_pending = g_view.hero.style == ZK_HERO_STOP_PENDING ? 1 : 0;
    g_lin.details = g_view.hero.style == ZK_HERO_OFFLINE ? 1 : 0;
    g_lin.overlap = g_view.overlap;
    g_lin.minutes = g_minutes;
    g_lin.sched_cached = g_snap.have_schedules ? 1 : 0;
    g_lin.n_schedules = g_snap.have_schedules ? g_snap.schedules.n : 0;
    g_paused = paused;
    g_prev_paused = paused;
    g_prev_unreach = unreachable;
    g_have_prev_flags = 1;
    paint();
}

void zk_ui_refresh(void)
{
    int i;
    zk_ui_tick();
    for (i = 1; i < HIT_N; i++) {
        if (g_w.hit[i]) {
            lv_obj_remove_state(g_w.hit[i], LV_STATE_PRESSED);
        }
    }
    if (g_pressed > 0 && g_pressed < HIT_N && g_w.hit[g_pressed]) {
        lv_obj_add_state(g_w.hit[g_pressed], LV_STATE_PRESSED);
    }
    if (g_disp) {
        lv_refr_now(g_disp);
    }
}

void zk_ui_init(lv_display_t *disp, const zk_app_t *app)
{
    lv_obj_t *scr;
    g_disp = disp;
    memset(&g_app, 0, sizeof g_app);
    if (app) {
        g_app = *app;
        if (app->fixture_dir && app->fixture_dir[0]) {
            zk_ui_set_fixture(app->fixture_dir);
        } else {
            g_app.fixture_dir = NULL;
        }
    }
    zk_soil_cfg_load(&g_soil, NULL);
    zk_sys_set_api(app ? app->api : NULL, app ? app->allow_writes : 0);
    g_override = -1;
    g_power_sent = 0;
    g_pressed = 0;
    g_screen = ZK_SCREEN_HOME;
    g_under = ZK_SCREEN_HOME;
    g_sched_i = 0;
    g_station = 0;
    g_minutes = 10;
    g_min_key = -999;
    g_ready = 0;
    g_stop_hold = -1;
    g_minutes_hold = -1;
    g_sched_hold = -1;
    g_idle_from = zk_platform_mono_ms();
    g_idle_ready = 1;
    memset(&g_stop, 0, sizeof g_stop);
    memset(&g_prev, 0, sizeof g_prev);
    scr = lv_screen_active();
    if (scr) {
        lv_obj_set_style_bg_color(scr, hex(COL_SAND), 0);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
        lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(scr, LV_SCROLLBAR_MODE_OFF);
    }
    zk_ui_refresh();
}

int zk_ui_hit_is_stop(int x, int y)
{
    if (!g_ready) {
        return 0;
    }
    return zk_layout_hit_is_stop(g_screen, &g_lin, x, y);
}

void zk_ui_power_inputs(zk_power_inputs_t *out)
{
    if (!out) {
        return;
    }
    memset(out, 0, sizeof *out);
    if (!g_snap.have_kiosk || g_snap.api_state != ZK_API_OK || g_snap.stale) {
        out->unreachable = 1;
    }
    if (g_snap.have_kiosk) {
        out->watering = watering_of(&g_snap);
        out->lockout = g_snap.kiosk.lockout ? 1 : 0;
        out->fault = (g_snap.kiosk.fault || g_snap.kiosk.last_error[0] || strcmp(g_snap.kiosk.phase, "Fault") == 0) ? 1
                                                                                                                    : 0;
        out->paused = g_snap.kiosk.pause.paused ? 1 : 0;
    }
    if (sheet_kind_of(g_screen) != ZK_SHEET_NONE) {
        out->modal_open = 1;
    }
}
