/**
 * @file ces_settings.c
 * @brief Settings sheet: UI language, volume, reduced motion, version.
 */

#include "ces_settings.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ces_attract.h"
#include "ces_audio.h"
#include "ces_key.h"
#include "ces_bright.h"
#include "ces_hw.h"
#include "ces_i18n.h"
#include "ces_mode.h"
#include "ces_theme.h"
#include "ces_ui.h"
#include "ces_wifi.h"
#include "tal_api.h"
#include "tuya_config.h"
#include "tuya_iot.h"

#ifndef LVGL_PC_SIMULATOR
#include "lv_vendor.h"
#endif

#ifndef PROJECT_VERSION
#define PROJECT_VERSION "0.1.0"
#endif

/***********************************************************
************************macro define************************
***********************************************************/
#define SHEET_W       420
#define SHEET_PAD     32
#define ROW_H         40
#define SHEET_ANIM_MS 220
#define HW_POLL_MS    2000
#define ACTION_W      172
#define ACTION_H      38
#define ACTION_Y      1216
#define SHEET_PAD_BTM 64

#define KV_MOTION "ces_motion"

#define KIOSK_CHIP_W 77
#define KIOSK_CHIP_GAP 16
#define TALK_CHIP_W  108 /* 3 chips + 2 gaps fill 32..388 of the 420-wide sheet */

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    lv_obj_t *scrim;
    lv_obj_t *sheet;
    lv_obj_t *title;
    lv_obj_t *close;
    lv_obj_t *lang_title;
    lv_obj_t *vol_title;
    lv_obj_t *bright_title;
    lv_obj_t *kiosk_title;
    lv_obj_t *kiosk_btn[4];
    lv_obj_t *kiosk_lab[4];
    lv_obj_t *talk_title;
    lv_obj_t *talk_btn[3];
    lv_obj_t *talk_lab[3];
    lv_obj_t *wake_title;
    lv_obj_t *wake_btn;
    lv_obj_t *wake_val;
    lv_obj_t *motion_title;
    lv_obj_t *hw_title;
    lv_obj_t *hw_audio;
    lv_obj_t *hw_audio_val;
    lv_obj_t *hw_kb;
    lv_obj_t *hw_kb_val;
    lv_obj_t *wifi_title;
    lv_obj_t *wifi_btn;
    lv_obj_t *wifi_val;
    lv_obj_t *dev_title;
    lv_obj_t *link_title;
    lv_obj_t *link_val;
    lv_obj_t *link_btn;
    lv_obj_t *uuid_title;
    lv_obj_t *uuid_val;
    lv_obj_t *auth_title;
    lv_obj_t *auth_val;
    lv_obj_t *audio_title;
    lv_obj_t *audio_in_btn;
    lv_obj_t *audio_in_lab;
    lv_obj_t *audio_in_val;
    lv_obj_t *audio_out_btn;
    lv_obj_t *audio_out_lab;
    lv_obj_t *audio_out_val;
    lv_obj_t *audio_rescan_btn;
    lv_obj_t *audio_rescan_lab;
    CES_AUDIO_LIST_T audio_list;
    lv_obj_t *qr_lab;
    lv_obj_t *btn_reset;
    lv_obj_t *btn_restart;
    lv_obj_t *reset_lab;
    lv_obj_t *restart_lab;
    lv_obj_t *version_value;
    lv_obj_t *vol_value;
    lv_obj_t *bright_value;
    lv_obj_t *lang_row[CES_LANG_MAX];
    lv_obj_t *lang_dot[CES_LANG_MAX];
    lv_obj_t *slider;
    lv_obj_t *bright_slider;
    lv_obj_t *sw;
    lv_timer_t *hw_timer;
    CES_HW_STATUS_T hw;
    bool      open;
    bool      reduce_motion;
} SHEET_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static SHEET_T s_sh;

static const int s_kiosk_sec[4] = {15, 30, 60, 0}; /* 0 = screensaver off */

/***********************************************************
***********************function define**********************
***********************************************************/
static void sheet_slide_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_x((lv_obj_t *)var, v, 0);
}

static void scrim_fade_cb(void *var, int32_t v)
{
    lv_obj_set_style_bg_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void close_done_cb(lv_anim_t *a)
{
    (void)a;
    lv_obj_add_flag(s_sh.scrim, LV_OBJ_FLAG_HIDDEN);
}

static void anim_start(lv_anim_exec_xcb_t cb, void *var, int32_t from, int32_t to, lv_anim_completed_cb_t done)
{
    lv_anim_t a;

    lv_anim_init(&a);
    lv_anim_set_var(&a, var);
    lv_anim_set_exec_cb(&a, cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, s_sh.reduce_motion ? 0 : SHEET_ANIM_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&a, done);
    lv_anim_start(&a);
}

static void lang_row_cb(lv_event_t *e)
{
    CES_LANG_E lang = (CES_LANG_E)(intptr_t)lv_event_get_user_data(e);

    ces_lang_set(lang);
    ces_settings_refresh();
    ces_ui_on_language_changed();
}

static void close_draw_cb(lv_event_t *e)
{
    lv_obj_t         *obj   = lv_event_get_target(e);
    lv_layer_t       *layer = lv_event_get_layer(e);
    lv_area_t         a;
    int32_t           cx, cy, k = 8;
    lv_draw_line_dsc_t d;

    lv_obj_get_coords(obj, &a);
    cx = (a.x1 + a.x2) / 2;
    cy = (a.y1 + a.y2) / 2;

    lv_draw_line_dsc_init(&d);
    d.color       = CES_C(CES_COLOR_INK);
    d.width       = 2;
    d.opa         = LV_OPA_COVER;
    d.round_start = 1;
    d.round_end   = 1;

    d.p1.x = cx - k;
    d.p1.y = cy - k;
    d.p2.x = cx + k;
    d.p2.y = cy + k;
    lv_draw_line(layer, &d);
    d.p1.x = cx + k;
    d.p1.y = cy - k;
    d.p2.x = cx - k;
    d.p2.y = cy + k;
    lv_draw_line(layer, &d);
}

static void close_cb(lv_event_t *e)
{
    (void)e;
    ces_settings_close();
}

static void slider_cb(lv_event_t *e)
{
    int32_t vol = lv_slider_get_value(lv_event_get_target(e));

    lv_label_set_text_fmt(s_sh.vol_value, "%d", (int)vol);
    ces_ui_on_volume_changed((int)vol);
}

static void bright_cb(lv_event_t *e)
{
    int32_t v = lv_slider_get_value(lv_event_get_target(e));

    lv_label_set_text_fmt(s_sh.bright_value, "%d", (int)v);
    ces_bright_set((int)v);
}

static void motion_cb(lv_event_t *e)
{
    uint8_t val = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED) ? 1 : 0;

    s_sh.reduce_motion = (val != 0);
    tal_kv_set(KV_MOTION, &val, sizeof(val));
    ces_settings_refresh();
}

static void kiosk_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    int      idx  = (int)(intptr_t)lv_obj_get_user_data(btn);

    if ((idx < 0) || (idx > 3)) {
        return;
    }
    ces_attract_set_idle_sec(s_kiosk_sec[idx]);
    ces_settings_refresh();
}

static void talk_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    int      idx  = (int)(intptr_t)lv_obj_get_user_data(btn);

    if ((idx < 0) || (idx > 2)) {
        return;
    }
    ces_talk_mode_set((CES_TALK_MODE_E)idx);
    ces_settings_refresh();
    ces_ui_on_talk_mode_changed();
}

static void wake_key_recorded(int code)
{
    (void)code;
#ifndef LVGL_PC_SIMULATOR
    /* Completed from the SDL input thread; LVGL runs on its own thread,
     * so hold the vendor display lock while refreshing its widgets. */
    lv_vendor_disp_lock();
#endif
    ces_settings_refresh();
#ifndef LVGL_PC_SIMULATOR
    lv_vendor_disp_unlock();
#endif
}

/* First tap arms the recorder; the next keyboard key becomes the wake key.
 * A second tap cancels. */
static void wake_key_cb(lv_event_t *e)
{
    (void)e;
    if (ces_key_record_active()) {
        ces_key_record_cancel();
    } else {
        ces_key_record_begin(wake_key_recorded);
    }
    ces_settings_refresh();
}

static void reset_pair_cb(lv_event_t *e)
{
    (void)e;
    ces_ui_toast(ces_str(CES_STR_TOAST_RESET));
    tuya_iot_reset(tuya_iot_client_get());
}

static void restart_do_cb(lv_timer_t *timer)
{
    (void)timer;
    ces_ui_restart_app();
}

static void restart_cb(lv_event_t *e)
{
    lv_timer_t *timer;

    (void)e;
    ces_ui_toast(ces_str(CES_STR_TOAST_RESTART));
    /* Give the toast one frame before the process image is replaced. */
    timer = lv_timer_create(restart_do_cb, 700, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void link_row_cb(lv_event_t *e)
{
    (void)e;
    ces_ui_show_pairing_qr();
}

static void qr_cb(lv_event_t *e)
{
    (void)e;
    ces_ui_show_pairing_qr();
}

static void wifi_row_cb(lv_event_t *e)
{
    (void)e;
    ces_ui_show_wifi();
}

static lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);

    lv_label_set_text(lab, "");
    lv_obj_set_style_text_font(lab, font, 0);
    lv_obj_set_style_text_color(lab, CES_C(color), 0);
    return lab;
}

static lv_obj_t *action_create(lv_obj_t *parent, lv_event_cb_t cb, int32_t x, int32_t y, int32_t w)
{
    lv_obj_t *btn = lv_button_create(parent);

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, w, ACTION_H);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    return btn;
}

/* "uuid140b...af47" style: enough to tell licenses apart without showing them. */
static void cred_mask(char *out, size_t outsz, const char *cred, size_t head, size_t tail)
{
    size_t len = strlen(cred);

    if (len <= head + tail + 1) {
        snprintf(out, outsz, "%s", cred);
    } else {
        snprintf(out, outsz, "%.*s\u2026%s", (int)head, cred, cred + len - tail);
    }
}

/* A button with no theme chrome. */
static lv_obj_t *row_create(lv_obj_t *parent, lv_event_cb_t cb, void *user)
{
    lv_obj_t *btn = lv_button_create(parent);

    lv_obj_set_size(btn, SHEET_W - 2 * SHEET_PAD, ROW_H);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 10, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    return btn;
}

static void hairline(lv_obj_t *parent, int32_t y)
{
    lv_obj_t *line = lv_obj_create(parent);

    lv_obj_remove_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(line, SHEET_W - 2 * SHEET_PAD, 1);
    lv_obj_set_pos(line, SHEET_PAD, y);
    lv_obj_set_style_bg_color(line, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(line, 0, 0);
    lv_obj_set_style_pad_all(line, 0, 0);
    lv_obj_set_style_radius(line, 0, 0);
}

static void label_set_if_changed(lv_obj_t *label, const char *text)
{
    const char *cur = lv_label_get_text(label);

    if ((cur == NULL) || (strcmp(cur, text) != 0)) {
        lv_label_set_text(label, text);
    }
}

static void hw_apply(void)
{
    lv_color_t ok_col   = CES_C(CES_COLOR_INK_SOFT);
    lv_color_t miss_col = CES_C(CES_COLOR_ACCENT_DEEP);

    lv_label_set_text(s_sh.hw_audio_val, ces_str(s_sh.hw.audio ? CES_STR_HW_OK : CES_STR_HW_MISSING));
    lv_obj_set_style_text_color(s_sh.hw_audio_val, s_sh.hw.audio ? ok_col : miss_col, 0);
    lv_label_set_text(s_sh.hw_kb_val, ces_str(s_sh.hw.keyboard ? CES_STR_HW_OK : CES_STR_HW_MISSING));
    lv_obj_set_style_text_color(s_sh.hw_kb_val, s_sh.hw.keyboard ? ok_col : miss_col, 0);
}

/* "Auto · USB Audio Device" or the picked card's name; falls back to the
 * raw ALSA device string when the stored pick is no longer plugged in. */
static void audio_sel_text(bool capture, char *buf, size_t sz)
{
    char        sel[24];
    char        auto_dev[24];
    const char *want;
    const char *name = NULL;
    int         i;

    ces_audio_sel_get(capture, sel, sizeof(sel));
    ces_audio_auto_dev(&s_sh.audio_list, capture, auto_dev, sizeof(auto_dev));
    want = (sel[0] != '\0') ? sel : auto_dev;
    for (i = 0; i < s_sh.audio_list.count; i++) {
        if (strcmp(s_sh.audio_list.dev[i].dev, want) == 0) {
            name = s_sh.audio_list.dev[i].name;
            break;
        }
    }
    if (name == NULL) {
        name = want;
    }
    if (sel[0] == '\0') {
        snprintf(buf, sz, "%s \u00B7 %s", ces_str(CES_STR_AUDIO_AUTO), name);
    } else {
        snprintf(buf, sz, "%s", name);
    }
}

static void audio_apply(void)
{
    char buf[128];

    audio_sel_text(true, buf, sizeof(buf));
    label_set_if_changed(s_sh.audio_in_val, buf);
    audio_sel_text(false, buf, sizeof(buf));
    label_set_if_changed(s_sh.audio_out_val, buf);
}

/* Tap cycles: Auto -> every capable card -> Auto. Applied on next start. */
static void audio_cycle(bool capture)
{
    char sel[24];
    int  cand[CES_AUDIO_MAX_DEV];
    int  n = 0, cur = -1, next, i;

    ces_audio_sel_get(capture, sel, sizeof(sel));
    for (i = 0; i < s_sh.audio_list.count; i++) {
        if (capture ? s_sh.audio_list.dev[i].capture : s_sh.audio_list.dev[i].playback) {
            cand[n++] = i;
        }
    }
    for (i = 0; (i < n) && (sel[0] != '\0'); i++) {
        if (strcmp(s_sh.audio_list.dev[cand[i]].dev, sel) == 0) {
            cur = i;
            break;
        }
    }
    next = ((cur + 1) >= n) ? -1 : (cur + 1);
    ces_audio_sel_set(capture, (next < 0) ? "" : s_sh.audio_list.dev[cand[next]].dev);
    ces_ui_toast(ces_str(CES_STR_AUDIO_RESTART));
    ces_settings_refresh();
}

static void audio_in_cb(lv_event_t *e)
{
    (void)e;
    audio_cycle(true);
}

static void audio_out_cb(lv_event_t *e)
{
    (void)e;
    audio_cycle(false);
}

static void audio_rescan_cb(lv_event_t *e)
{
    (void)e;
    ces_audio_scan(&s_sh.audio_list);
    ces_ui_toast(ces_str(CES_STR_AUDIO_SCANNED));
    ces_settings_refresh();
}

static void hw_poll_now(void)
{
    CES_HW_STATUS_T hw;

    ces_hw_poll(&hw);
    if ((hw.audio != s_sh.hw.audio) || (hw.keyboard != s_sh.hw.keyboard)) {
        s_sh.hw = hw;
        hw_apply();
    }
}

static void link_apply(void)
{
    char        buf[96];
    const char *text;
    lv_color_t  col;

    if (ces_ui_is_online()) {
        text = ces_str(CES_STR_NET_ONLINE);
        col  = CES_C(CES_COLOR_INK_SOFT);
    } else if (ces_ui_is_pairing()) {
        text = ces_str(CES_STR_LINK_PAIRING);
        col  = CES_C(CES_COLOR_ACCENT_DEEP);
    } else {
        text = ces_str(CES_STR_NET_OFFLINE);
        col  = CES_C(CES_COLOR_ACCENT_DEEP);
    }
    /* " · QR" marks the tappable row that opens the binding QR code. */
    snprintf(buf, sizeof(buf), "%s \u00B7 QR", text);
    label_set_if_changed(s_sh.link_val, buf);
    lv_obj_set_style_text_color(s_sh.link_val, col, 0);
}

static void wifi_apply(void)
{
    char        buf[96];
    const char *ssid = ces_wifi_current_ssid();

    if (ssid[0] != '\0') {
        snprintf(buf, sizeof(buf), "%s \u00B7 %s", ssid, ces_str(CES_STR_WIFI_CONFIGURE));
    } else {
        snprintf(buf, sizeof(buf), "%s", ces_str(CES_STR_WIFI_CONFIGURE));
    }
    label_set_if_changed(s_sh.wifi_val, buf);
}

static void hw_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    hw_poll_now();
    link_apply();
    wifi_apply();
}

/***********************************************************
********************public function*************************
***********************************************************/
void ces_settings_create(lv_obj_t *parent)
{
    int32_t  i, y;
    uint8_t *val = NULL;
    size_t   len = 0;

    memset(&s_sh, 0, sizeof(s_sh));
    if ((OPRT_OK == tal_kv_get(KV_MOTION, &val, &len)) && (val != NULL) && (len == 1)) {
        s_sh.reduce_motion = (val[0] != 0);
    }
    if (val != NULL) {
        tal_kv_free(val);
    }

    /* Scrim: dims the conversation and closes the sheet on tap. */
    s_sh.scrim = lv_obj_create(parent);
    lv_obj_remove_flag(s_sh.scrim, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_sh.scrim, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_sh.scrim, 0, 0);
    lv_obj_set_style_bg_color(s_sh.scrim, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_bg_opa(s_sh.scrim, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_sh.scrim, 0, 0);
    lv_obj_set_style_pad_all(s_sh.scrim, 0, 0);
    lv_obj_set_style_radius(s_sh.scrim, 0, 0);
    lv_obj_add_event_cb(s_sh.scrim, close_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(s_sh.scrim, LV_OBJ_FLAG_HIDDEN);

    s_sh.sheet = lv_obj_create(s_sh.scrim);
    lv_obj_add_flag(s_sh.sheet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_sh.sheet, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_sh.sheet, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_size(s_sh.sheet, SHEET_W, CES_SCREEN_H);
    lv_obj_set_pos(s_sh.sheet, CES_SCREEN_W - SHEET_W, 0);
    lv_obj_set_style_bg_color(s_sh.sheet, CES_C(CES_COLOR_SURFACE), 0);
    lv_obj_set_style_bg_opa(s_sh.sheet, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_sh.sheet, 1, 0);
    lv_obj_set_style_border_side(s_sh.sheet, LV_BORDER_SIDE_LEFT, 0);
    lv_obj_set_style_border_color(s_sh.sheet, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_pad_all(s_sh.sheet, 0, 0);
    /* Breathing room below the last row when scrolled to the end. */
    lv_obj_set_style_pad_bottom(s_sh.sheet, SHEET_PAD_BTM, 0);
    lv_obj_set_style_radius(s_sh.sheet, 0, 0);

    s_sh.title = label_create(s_sh.sheet, ces_fonts->sans_24, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.title, SHEET_PAD, 16);

    s_sh.version_value = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_label_set_text(s_sh.version_value, PROJECT_VERSION);
    lv_obj_set_width(s_sh.version_value, 100);
    lv_obj_set_style_text_align(s_sh.version_value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(s_sh.version_value, SHEET_W - SHEET_PAD - 44 - 12 - 100, 22);

    /* Close: an X drawn with two strokes. */
    s_sh.close = row_create(s_sh.sheet, close_cb, NULL);
    lv_obj_set_size(s_sh.close, 44, 44);
    lv_obj_set_pos(s_sh.close, SHEET_W - SHEET_PAD - 8, 16);
    lv_obj_set_style_pad_all(s_sh.close, 14, 0);
    lv_obj_add_event_cb(s_sh.close, close_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_sh.lang_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.lang_title, SHEET_PAD, 56);

    y = 76;
    for (i = 0; i < CES_LANG_MAX; i++) {
        lv_obj_t *lab;

        s_sh.lang_row[i] = row_create(s_sh.sheet, lang_row_cb, (void *)(intptr_t)i);
        lv_obj_set_pos(s_sh.lang_row[i], SHEET_PAD, y);
        lab = label_create(s_sh.lang_row[i], ces_fonts->sans_20, CES_COLOR_INK);
        lv_label_set_text(lab, ces_lang_name((CES_LANG_E)i));
        lv_obj_align(lab, LV_ALIGN_LEFT_MID, 4, 0);

        s_sh.lang_dot[i] = lv_obj_create(s_sh.lang_row[i]);
        lv_obj_remove_flag(s_sh.lang_dot[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(s_sh.lang_dot[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(s_sh.lang_dot[i], 12, 12);
        lv_obj_align(s_sh.lang_dot[i], LV_ALIGN_RIGHT_MID, -6, 0);
        lv_obj_set_style_radius(s_sh.lang_dot[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(s_sh.lang_dot[i], 0, 0);
        lv_obj_set_style_pad_all(s_sh.lang_dot[i], 0, 0);

        y += ROW_H;
    }

    hairline(s_sh.sheet, 244);

    s_sh.vol_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.vol_title, SHEET_PAD, 252);

    s_sh.vol_value = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.vol_value, SHEET_W - SHEET_PAD - 60, 248);
    lv_obj_set_width(s_sh.vol_value, 60);
    lv_obj_set_style_text_align(s_sh.vol_value, LV_TEXT_ALIGN_RIGHT, 0);

    /* Slider gets extra air above (title row) and below (motion row). */
    s_sh.slider = lv_slider_create(s_sh.sheet);
    lv_obj_set_size(s_sh.slider, SHEET_W - 2 * SHEET_PAD, 12);
    lv_obj_set_pos(s_sh.slider, SHEET_PAD, 294);
    lv_slider_set_range(s_sh.slider, 0, 100);
    lv_obj_set_style_bg_color(s_sh.slider, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_sh.slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_sh.slider, CES_C(CES_COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_sh.slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_sh.slider, CES_C(CES_COLOR_BG), LV_PART_KNOB);
    lv_obj_set_style_border_color(s_sh.slider, CES_C(CES_COLOR_ACCENT), LV_PART_KNOB);
    lv_obj_set_style_border_width(s_sh.slider, 2, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_sh.slider, 6, LV_PART_KNOB);
    lv_obj_add_event_cb(s_sh.slider, slider_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_sh.motion_title = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.motion_title, SHEET_PAD, 320);

    s_sh.sw = lv_switch_create(s_sh.sheet);
    lv_obj_set_size(s_sh.sw, 52, 30);
    lv_obj_set_pos(s_sh.sw, SHEET_W - SHEET_PAD - 52, 316);
    lv_obj_set_style_bg_color(s_sh.sw, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_sh.sw, CES_C(CES_COLOR_ACCENT), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(s_sh.sw, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_sh.sw, CES_C(CES_COLOR_ON_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_sh.sw, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_add_event_cb(s_sh.sw, motion_cb, LV_EVENT_VALUE_CHANGED, NULL);

    hairline(s_sh.sheet, 358);

    s_sh.bright_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.bright_title, SHEET_PAD, 366);

    s_sh.bright_value = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.bright_value, SHEET_W - SHEET_PAD - 60, 362);
    lv_obj_set_width(s_sh.bright_value, 60);
    lv_obj_set_style_text_align(s_sh.bright_value, LV_TEXT_ALIGN_RIGHT, 0);

    s_sh.bright_slider = lv_slider_create(s_sh.sheet);
    lv_obj_set_size(s_sh.bright_slider, SHEET_W - 2 * SHEET_PAD, 12);
    lv_obj_set_pos(s_sh.bright_slider, SHEET_PAD, 408);
    lv_slider_set_range(s_sh.bright_slider, 20, 100);
    lv_obj_set_style_bg_color(s_sh.bright_slider, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_sh.bright_slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_sh.bright_slider, CES_C(CES_COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_sh.bright_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_sh.bright_slider, CES_C(CES_COLOR_BG), LV_PART_KNOB);
    lv_obj_set_style_border_color(s_sh.bright_slider, CES_C(CES_COLOR_ACCENT), LV_PART_KNOB);
    lv_obj_set_style_border_width(s_sh.bright_slider, 2, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_sh.bright_slider, 6, LV_PART_KNOB);
    lv_obj_add_event_cb(s_sh.bright_slider, bright_cb, LV_EVENT_VALUE_CHANGED, NULL);

    hairline(s_sh.sheet, 452);

    s_sh.kiosk_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.kiosk_title, SHEET_PAD, 460);

    for (i = 0; i < 4; i++) {
        lv_obj_t *btn = action_create(s_sh.sheet, kiosk_cb,
                                      SHEET_PAD + i * (KIOSK_CHIP_W + KIOSK_CHIP_GAP), 482,
                                      KIOSK_CHIP_W);

        lv_obj_set_user_data(btn, (void *)(intptr_t)i);
        s_sh.kiosk_btn[i] = btn;
        s_sh.kiosk_lab[i] = label_create(btn, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
        lv_obj_center(s_sh.kiosk_lab[i]);
    }

    hairline(s_sh.sheet, 530);

    s_sh.talk_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.talk_title, SHEET_PAD, 538);

    for (i = 0; i < 3; i++) {
        lv_obj_t *btn = action_create(s_sh.sheet, talk_cb,
                                      SHEET_PAD + i * (TALK_CHIP_W + KIOSK_CHIP_GAP), 560,
                                      TALK_CHIP_W);

        lv_obj_set_user_data(btn, (void *)(intptr_t)i);
        s_sh.talk_btn[i] = btn;
        s_sh.talk_lab[i] = label_create(btn, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
        lv_obj_center(s_sh.talk_lab[i]);
    }

    s_sh.wake_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.wake_title, SHEET_PAD, 618);

    /* Tap the row, then press any key to make it the wake button. */
    s_sh.wake_btn = row_create(s_sh.sheet, wake_key_cb, NULL);
    lv_obj_set_pos(s_sh.wake_btn, SHEET_PAD, 638);

    s_sh.wake_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.wake_val, SHEET_W - SHEET_PAD - 220, 640);
    lv_obj_set_width(s_sh.wake_val, 220);
    lv_obj_set_style_text_align(s_sh.wake_val, LV_TEXT_ALIGN_RIGHT, 0);

    hairline(s_sh.sheet, 690);

    s_sh.hw_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.hw_title, SHEET_PAD, 698);

    s_sh.hw_audio = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.hw_audio, SHEET_PAD, 720);
    s_sh.hw_audio_val = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.hw_audio_val, SHEET_W - SHEET_PAD - 220, 720);
    lv_obj_set_width(s_sh.hw_audio_val, 220);
    lv_obj_set_style_text_align(s_sh.hw_audio_val, LV_TEXT_ALIGN_RIGHT, 0);

    s_sh.hw_kb = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.hw_kb, SHEET_PAD, 752);
    s_sh.hw_kb_val = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.hw_kb_val, SHEET_W - SHEET_PAD - 220, 752);
    lv_obj_set_width(s_sh.hw_kb_val, 220);
    lv_obj_set_style_text_align(s_sh.hw_kb_val, LV_TEXT_ALIGN_RIGHT, 0);

    hairline(s_sh.sheet, 790);

    s_sh.wifi_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.wifi_title, SHEET_PAD, 798);

    /* Whole row opens the Wi-Fi scan/password panel. */
    s_sh.wifi_btn = row_create(s_sh.sheet, wifi_row_cb, NULL);
    lv_obj_set_pos(s_sh.wifi_btn, SHEET_PAD, 818);

    s_sh.wifi_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.wifi_val, SHEET_W - SHEET_PAD - 260, 820);
    lv_obj_set_width(s_sh.wifi_val, 260);
    lv_obj_set_style_text_align(s_sh.wifi_val, LV_TEXT_ALIGN_RIGHT, 0);

    hairline(s_sh.sheet, 862);

    s_sh.dev_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.dev_title, SHEET_PAD, 870);

    /* Whole link row opens the binding QR overlay. */
    s_sh.link_btn = row_create(s_sh.sheet, link_row_cb, NULL);
    lv_obj_set_pos(s_sh.link_btn, SHEET_PAD, 890);

    s_sh.link_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.link_title, SHEET_PAD, 892);
    s_sh.link_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.link_val, SHEET_W - SHEET_PAD - 220, 892);
    lv_obj_set_width(s_sh.link_val, 220);
    lv_obj_set_style_text_align(s_sh.link_val, LV_TEXT_ALIGN_RIGHT, 0);

    /* Explicit entry for the venue staff: one tap shows the binding QR. */
    {
        lv_obj_t *qr_btn = action_create(s_sh.sheet, qr_cb, SHEET_PAD, 936, SHEET_W - 2 * SHEET_PAD);

        s_sh.qr_lab = label_create(qr_btn, ces_fonts->sans_16, CES_COLOR_INK);
        lv_obj_center(s_sh.qr_lab);
    }

    s_sh.uuid_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.uuid_title, SHEET_PAD, 986);
    s_sh.uuid_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.uuid_val, SHEET_W - SHEET_PAD - 220, 986);
    lv_obj_set_width(s_sh.uuid_val, 220);
    lv_obj_set_style_text_align(s_sh.uuid_val, LV_TEXT_ALIGN_RIGHT, 0);

    s_sh.auth_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.auth_title, SHEET_PAD, 1010);
    s_sh.auth_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.auth_val, SHEET_W - SHEET_PAD - 220, 1010);
    lv_obj_set_width(s_sh.auth_val, 220);
    lv_obj_set_style_text_align(s_sh.auth_val, LV_TEXT_ALIGN_RIGHT, 0);

    {
        char               buf[64];
        const char        *uuid    = TUYA_OPENSDK_UUID;
        const char        *authkey = TUYA_OPENSDK_AUTHKEY;
#ifndef LVGL_PC_SIMULATOR
        tuya_iot_client_t *client  = tuya_iot_client_get();
        if ((client != NULL) && (client->config.uuid != NULL) && (client->config.uuid[0] != '\0')) {
            uuid = client->config.uuid;
        }
        if ((client != NULL) && (client->config.authkey != NULL) && (client->config.authkey[0] != '\0')) {
            authkey = client->config.authkey;
        }
#endif

        cred_mask(buf, sizeof(buf), uuid, 8, 4);
        lv_label_set_text(s_sh.uuid_val, buf);
        cred_mask(buf, sizeof(buf), authkey, 4, 4);
        lv_label_set_text(s_sh.auth_val, buf);
    }

    hairline(s_sh.sheet, 1050);

    s_sh.audio_title = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.audio_title, SHEET_PAD, 1058);

    /* Input/output rows cycle the persisted pick; applied on next start. */
    s_sh.audio_in_btn = row_create(s_sh.sheet, audio_in_cb, NULL);
    lv_obj_set_pos(s_sh.audio_in_btn, SHEET_PAD, 1080);
    s_sh.audio_in_lab = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.audio_in_lab, SHEET_PAD + 4, 1088);
    s_sh.audio_in_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.audio_in_val, SHEET_W - SHEET_PAD - 250, 1090);
    lv_obj_set_width(s_sh.audio_in_val, 250);
    lv_obj_set_style_text_align(s_sh.audio_in_val, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(s_sh.audio_in_val, LV_LABEL_LONG_DOT);

    s_sh.audio_out_btn = row_create(s_sh.sheet, audio_out_cb, NULL);
    lv_obj_set_pos(s_sh.audio_out_btn, SHEET_PAD, 1120);
    s_sh.audio_out_lab = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_sh.audio_out_lab, SHEET_PAD + 4, 1128);
    s_sh.audio_out_val = label_create(s_sh.sheet, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_sh.audio_out_val, SHEET_W - SHEET_PAD - 250, 1130);
    lv_obj_set_width(s_sh.audio_out_val, 250);
    lv_obj_set_style_text_align(s_sh.audio_out_val, LV_TEXT_ALIGN_RIGHT, 0);
    lv_label_set_long_mode(s_sh.audio_out_val, LV_LABEL_LONG_DOT);

    s_sh.audio_rescan_btn = row_create(s_sh.sheet, audio_rescan_cb, NULL);
    lv_obj_set_pos(s_sh.audio_rescan_btn, SHEET_PAD, 1160);
    s_sh.audio_rescan_lab = label_create(s_sh.sheet, ces_fonts->sans_20, CES_COLOR_ACCENT_DEEP);
    lv_obj_set_pos(s_sh.audio_rescan_lab, SHEET_PAD + 4, 1168);

    s_sh.btn_reset = action_create(s_sh.sheet, reset_pair_cb, SHEET_PAD, ACTION_Y, ACTION_W);
    s_sh.reset_lab = label_create(s_sh.btn_reset, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_center(s_sh.reset_lab);

    s_sh.btn_restart = action_create(s_sh.sheet, restart_cb, SHEET_PAD + ACTION_W + 12, ACTION_Y, ACTION_W);
    s_sh.restart_lab = label_create(s_sh.btn_restart, ces_fonts->sans_16, CES_COLOR_INK);
    lv_obj_center(s_sh.restart_lab);

    ces_audio_scan(&s_sh.audio_list);
    hw_poll_now();
    s_sh.hw_timer = lv_timer_create(hw_timer_cb, HW_POLL_MS, NULL);

    ces_settings_refresh();
}

void ces_settings_refresh(void)
{
    int32_t i;

    lv_label_set_text(s_sh.title, ces_str(CES_STR_SETTINGS_TITLE));
    lv_label_set_text(s_sh.lang_title, ces_str(CES_STR_SETTINGS_LANGUAGE));
    lv_label_set_text(s_sh.vol_title, ces_str(CES_STR_SETTINGS_VOLUME));
    lv_label_set_text(s_sh.bright_title, ces_str(CES_STR_SETTINGS_BRIGHTNESS));
    {
        int pct = ces_bright_get();

        lv_slider_set_value(s_sh.bright_slider, pct, LV_ANIM_OFF);
        lv_label_set_text_fmt(s_sh.bright_value, "%d", pct);
    }
    lv_label_set_text(s_sh.motion_title, ces_str(CES_STR_SETTINGS_MOTION));
    lv_label_set_text(s_sh.kiosk_title, ces_str(CES_STR_SETTINGS_KIOSK));
    {
        int cur = ces_attract_get_idle_sec();

        for (i = 0; i < 4; i++) {
            bool on = (cur == s_kiosk_sec[i]);

            label_set_if_changed(s_sh.kiosk_lab[i],
                                 ces_str((CES_STR_ID_E)(CES_STR_KIOSK_15 + i)));
            lv_obj_set_style_border_color(s_sh.kiosk_btn[i],
                                          CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_LINE), 0);
            lv_obj_set_style_bg_color(s_sh.kiosk_btn[i], CES_C(CES_COLOR_ACCENT), 0);
            lv_obj_set_style_bg_opa(s_sh.kiosk_btn[i], on ? LV_OPA_20 : LV_OPA_TRANSP, 0);
            lv_obj_set_style_text_color(s_sh.kiosk_lab[i],
                                        CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_INK_SOFT), 0);
        }
    }
    lv_label_set_text(s_sh.talk_title, ces_str(CES_STR_SETTINGS_TALK));
    {
        CES_TALK_MODE_E cur = ces_talk_mode_get();

        for (i = 0; i < 3; i++) {
            bool on = (cur == (CES_TALK_MODE_E)i);

            label_set_if_changed(s_sh.talk_lab[i],
                                 ces_str((CES_STR_ID_E)(CES_STR_TALK_HOLD + i)));
            lv_obj_set_style_border_color(s_sh.talk_btn[i],
                                          CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_LINE), 0);
            lv_obj_set_style_bg_color(s_sh.talk_btn[i], CES_C(CES_COLOR_ACCENT), 0);
            lv_obj_set_style_bg_opa(s_sh.talk_btn[i], on ? LV_OPA_20 : LV_OPA_TRANSP, 0);
            lv_obj_set_style_text_color(s_sh.talk_lab[i],
                                        CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_INK_SOFT), 0);
        }
    }
    lv_label_set_text(s_sh.wake_title, ces_str(CES_STR_SETTINGS_WAKE_KEY));
    if (ces_key_record_active()) {
        lv_label_set_text(s_sh.wake_val, ces_str(CES_STR_KEY_PRESS));
        lv_obj_set_style_text_color(s_sh.wake_val, CES_C(CES_COLOR_ACCENT), 0);
    } else {
        lv_label_set_text(s_sh.wake_val, ces_wake_key_name());
        lv_obj_set_style_text_color(s_sh.wake_val, CES_C(CES_COLOR_INK), 0);
    }
    lv_label_set_text(s_sh.hw_title, ces_str(CES_STR_SETTINGS_HARDWARE));
    lv_label_set_text(s_sh.hw_audio, ces_str(CES_STR_HW_AUDIO));
    lv_label_set_text(s_sh.hw_kb, ces_str(CES_STR_HW_KEYBOARD));
    lv_label_set_text(s_sh.wifi_title, ces_str(CES_STR_SETTINGS_WIFI));
    lv_label_set_text(s_sh.dev_title, ces_str(CES_STR_SETTINGS_DEVICE));
    lv_label_set_text(s_sh.link_title, ces_str(CES_STR_SETTINGS_LINK));
    lv_label_set_text(s_sh.uuid_title, ces_str(CES_STR_UUID));
    lv_label_set_text(s_sh.auth_title, ces_str(CES_STR_AUTHKEY));
    lv_label_set_text(s_sh.qr_lab, ces_str(CES_STR_SHOW_QR));
    lv_label_set_text(s_sh.reset_lab, ces_str(CES_STR_RESET_PAIRING));
    lv_label_set_text(s_sh.restart_lab, ces_str(CES_STR_RESTART_APP));
    lv_label_set_text(s_sh.audio_title, ces_str(CES_STR_SETTINGS_AUDIO));
    lv_label_set_text(s_sh.audio_in_lab, ces_str(CES_STR_AUDIO_IN));
    lv_label_set_text(s_sh.audio_out_lab, ces_str(CES_STR_AUDIO_OUT));
    lv_label_set_text(s_sh.audio_rescan_lab, ces_str(CES_STR_AUDIO_RESCAN));
    audio_apply();
    hw_apply();
    link_apply();
    wifi_apply();

    for (i = 0; i < CES_LANG_MAX; i++) {
        bool on = ((CES_LANG_E)i == ces_lang_get());
        lv_obj_set_style_bg_color(s_sh.lang_dot[i], CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_LINE), 0);
        lv_obj_set_style_bg_opa(s_sh.lang_dot[i], LV_OPA_COVER, 0);
    }
    if (s_sh.reduce_motion) {
        lv_obj_add_state(s_sh.sw, LV_STATE_CHECKED);
    } else {
        lv_obj_remove_state(s_sh.sw, LV_STATE_CHECKED);
    }
}

void ces_settings_set_volume(int volume)
{
    lv_slider_set_value(s_sh.slider, volume, LV_ANIM_OFF);
    lv_label_set_text_fmt(s_sh.vol_value, "%d", volume);
}

void ces_settings_open(void)
{
    if (s_sh.open) {
        return;
    }
    s_sh.open = true;
    ces_audio_scan(&s_sh.audio_list); /* cards may have been plugged/unplugged */
    ces_settings_refresh();
    hw_poll_now();
    link_apply();
    lv_obj_remove_flag(s_sh.scrim, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_translate_x(s_sh.sheet, SHEET_W, 0);
    anim_start(sheet_slide_cb, s_sh.sheet, SHEET_W, 0, NULL);
    anim_start(scrim_fade_cb, s_sh.scrim, 0, 56, NULL);
    lv_obj_move_foreground(s_sh.scrim);
}

void ces_settings_close(void)
{
    if (!s_sh.open) {
        return;
    }
    s_sh.open = false;
    if (ces_key_record_active()) {
        ces_key_record_cancel();
        ces_settings_refresh();
    }
    anim_start(sheet_slide_cb, s_sh.sheet, 0, SHEET_W, NULL);
    anim_start(scrim_fade_cb, s_sh.scrim, 56, 0, close_done_cb);
}

bool ces_settings_is_open(void)
{
    return s_sh.open;
}

bool ces_settings_reduce_motion(void)
{
    return s_sh.reduce_motion;
}
