/**
 * @file ces_ui.c
 * @brief CES demo UI: hooks between the chat stack and the on-screen interface.
 */

#include "ces_ui.h"

#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "tal_api.h"
#include "tuya_config.h"

#include "ces_attract.h"
#include "ces_bright.h"
#include "ces_i18n.h"
#include "ces_input.h"
#include "ces_orb.h"
#include "ces_pages.h"
#include "ces_settings.h"
#include "ces_text.h"
#include "ces_theme.h"
#include "ces_wave.h"
#include "ces_wifi.h"
#include "ces_wifi_icon.h"

#ifndef LVGL_PC_SIMULATOR
#include "ai_chat_main.h"
#include "ai_manage_mode.h"
#include "ai_ui_manage.h"
#include "ces_hw.h"
#include "lv_vendor.h"
#include "qrcodegen.h"
#include "svc_ai_player.h"
#include "tuya_iot.h"
#include "tuya_log.h"
#endif

/***********************************************************
************************macro define************************
***********************************************************/
#define CES_USER_TEXT_MAX 512
#define CES_TOAST_MS      2400
#define CES_LEVEL_MS      40
#define CES_CLICK_MAX_MS  250

#define CES_STATE_INIT   0
#define CES_STATE_IDLE   1
#define CES_STATE_LISTEN 2
#define CES_STATE_UPLOAD 3
#define CES_STATE_THINK  4
#define CES_STATE_SPEAK  5

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    lv_obj_t       *title;
    lv_obj_t       *net;
    lv_obj_t       *wifi;
    lv_obj_t       *gear;
    lv_obj_t       *status;
    lv_obj_t       *user;
    lv_obj_t       *tw;
    lv_obj_t       *hint;
    lv_obj_t       *ptt;
    lv_obj_t       *toast;
    lv_obj_t       *orb;
    lv_timer_t     *toast_timer;
    CES_ORB_STATE_E state;
    bool            online;
    bool            pairing;
    bool            greeting;
    bool            caret;
    char            user_text[CES_USER_TEXT_MAX];
} VIEW_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static VIEW_T s_v;
static bool   s_ui_built;

#ifndef LVGL_PC_SIMULATOR
static void qr_overlay_open_locked(void);
static void qr_overlay_close_locked(void);
#endif

static volatile float    s_mic_level;
static volatile float    s_spk_level;
static volatile uint32_t s_mic_tick;
static volatile uint32_t s_spk_tick;

static float ces_peak_to_level(uint32_t peak)
{
    float level = (float)peak / 7000.0f;

    return (level > 1.0f) ? 1.0f : level;
}

/* Hot mic mapping: ~2.8x the raw sensitivity plus a 0.65 gamma so quiet
 * speech still reaches most of the ribbon swings. */
static float ces_peak_to_mic_level(uint32_t peak)
{
    float level = (float)peak / 2500.0f;

    if (level > 1.0f) {
        level = 1.0f;
    }
    return powf(level, 0.65f);
}

#ifndef LVGL_PC_SIMULATOR
extern AI_PLAYER_CONSUMER_T g_consumer_speaker;
extern OPERATE_RET          ai_audio_volume_upload(void);

static uint8_t s_volume_value = 70;

static void ces_lock(void)
{
    lv_vendor_disp_lock();
}

static void ces_unlock(void)
{
    lv_vendor_disp_unlock();
}
#else
static void ces_lock(void)
{
}

static void ces_unlock(void)
{
}
#endif

/***********************************************************
***********************function define**********************
***********************************************************/
static void view_refresh(void)
{
    CES_ORB_STATE_E st    = s_v.state;
    const char     *status;
    const char     *hint;

    if (!s_ui_built) {
        return;
    }

    if (!s_v.online) {
        st = CES_ORB_IDLE;
        status = ces_str(s_v.pairing ? CES_STR_NET_PAIRING : CES_STR_STATUS_OFFLINE);
        hint   = "";
    } else {
        switch (s_v.state) {
        case CES_ORB_LISTEN:
            status = ces_str(CES_STR_STATUS_LISTENING);
            hint   = ces_str(CES_STR_HINT_LISTENING);
#ifndef LVGL_PC_SIMULATOR
            {
                AI_CHAT_MODE_E mode = AI_CHAT_MODE_HOLD;

                if ((OPRT_OK == ai_mode_get_curr_mode(&mode)) && (mode == AI_CHAT_MODE_FREE)) {
                    hint = ces_str(CES_STR_HINT_FREE_LISTEN);
                }
            }
#endif
            break;
        case CES_ORB_THINK:
            status = ces_str(CES_STR_STATUS_THINKING);
            hint   = ces_str(CES_STR_HINT_TAP);
            break;
        case CES_ORB_SPEAK:
            status = ces_str(CES_STR_STATUS_SPEAKING);
            hint   = ces_str(CES_STR_HINT_TAP);
            break;
        default:
            status = ces_str(CES_STR_STATUS_READY);
            hint   = ces_str(CES_STR_HINT_HOLD);
#ifndef LVGL_PC_SIMULATOR
            {
                AI_CHAT_MODE_E mode = AI_CHAT_MODE_HOLD;

                if (OPRT_OK == ai_mode_get_curr_mode(&mode)) {
                    if (mode == AI_CHAT_MODE_WAKEUP) {
                        hint = ces_str(CES_STR_HINT_WAKE);
                    } else if (mode == AI_CHAT_MODE_FREE) {
                        hint = ces_str(CES_STR_HINT_FREE);
                    }
                }
            }
#endif
            break;
        }
    }

    ces_orb_set_state(s_v.orb, st);
    lv_label_set_text(s_v.status, status);
    lv_label_set_text(s_v.hint, hint);
    lv_obj_set_style_text_opa(s_v.hint, (hint[0] == '\0') ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    if (s_v.online) {
        lv_label_set_text(s_v.net, ces_str(CES_STR_NET_ONLINE));
        lv_obj_set_style_text_color(s_v.net, CES_C(CES_COLOR_INK_SOFT), 0);
    } else {
        lv_label_set_text(s_v.net, ces_str(s_v.pairing ? CES_STR_NET_PAIRING : CES_STR_NET_OFFLINE));
        lv_obj_set_style_text_color(s_v.net, CES_C(CES_COLOR_ACCENT_DEEP), 0);
    }

    ces_wifi_icon_set_state(s_v.wifi, s_v.online ? CES_WIFI_ICON_CONNECT
                                                  : (s_v.pairing ? CES_WIFI_ICON_PENDING : CES_WIFI_ICON_OFF));
}

/* Draws a terracotta spark: eight short rays around an empty centre. */
static void brand_draw_cb(lv_event_t *e)
{
    lv_obj_t          *obj   = lv_event_get_target(e);
    lv_layer_t        *layer = lv_event_get_layer(e);
    lv_area_t          a;
    int32_t            cx, cy, i;
    lv_draw_line_dsc_t d;

    lv_obj_get_coords(obj, &a);
    cx = (a.x1 + a.x2) / 2;
    cy = (a.y1 + a.y2) / 2;

    lv_draw_line_dsc_init(&d);
    d.color       = CES_C(CES_COLOR_ACCENT);
    d.width       = 3;
    d.opa         = LV_OPA_COVER;
    d.round_start = 1;
    d.round_end   = 1;
    for (i = 0; i < 8; i++) {
        float ang = (float)i * 0.39269908f;
        float c   = cosf(ang);
        float s   = sinf(ang);
        d.p1.x    = (int32_t)(cx + c * 6.0f);
        d.p1.y    = (int32_t)(cy + s * 6.0f);
        d.p2.x    = (int32_t)(cx + c * 12.0f);
        d.p2.y    = (int32_t)(cy + s * 12.0f);
        lv_draw_line(layer, &d);
    }
}

/* Settings gear: a ring with eight teeth. */
static void gear_draw_cb(lv_event_t *e)
{
    lv_obj_t        *obj   = lv_event_get_target(e);
    lv_layer_t      *layer = lv_event_get_layer(e);
    lv_area_t        a;
    int32_t          cx, cy, i;
    lv_color_t       col = ces_settings_is_open() ? CES_C(CES_COLOR_ACCENT) : CES_C(CES_COLOR_INK);
    lv_draw_line_dsc_t line;
    lv_draw_arc_dsc_t  arc;

    lv_obj_get_coords(obj, &a);
    cx = (a.x1 + a.x2) / 2;
    cy = (a.y1 + a.y2) / 2;

    lv_draw_line_dsc_init(&line);
    line.color       = col;
    line.width       = 3;
    line.opa         = LV_OPA_COVER;
    line.round_start = 1;
    line.round_end   = 1;
    for (i = 0; i < 8; i++) {
        float ang = (float)i * 0.78539816f;
        float c   = cosf(ang);
        float s   = sinf(ang);
        line.p1.x = (int32_t)(cx + c * 8.0f);
        line.p1.y = (int32_t)(cy + s * 8.0f);
        line.p2.x = (int32_t)(cx + c * 13.0f);
        line.p2.y = (int32_t)(cy + s * 13.0f);
        lv_draw_line(layer, &line);
    }
    lv_draw_arc_dsc_init(&arc);
    arc.color       = col;
    arc.width       = 3;
    arc.opa         = LV_OPA_COVER;
    arc.center.x    = cx;
    arc.center.y    = cy;
    arc.radius      = 8;
    arc.start_angle = 0;
    arc.end_angle   = 360;
    lv_draw_arc(layer, &arc);
}

static void gear_cb(lv_event_t *e)
{
    (void)e;
    if (ces_settings_is_open()) {
        ces_settings_close();
    } else {
        ces_settings_open();
    }
    lv_obj_invalidate(s_v.gear);
}

static void toast_timer_cb(lv_timer_t *timer)
{
    lv_obj_add_flag(s_v.toast, LV_OBJ_FLAG_HIDDEN);
    lv_timer_pause(timer);
}

static void view_toast(const char *text)
{
    if ((text == NULL) || (text[0] == '\0') || !s_ui_built) {
        return;
    }
    lv_label_set_text(s_v.toast, text);
    lv_obj_remove_flag(s_v.toast, LV_OBJ_FLAG_HIDDEN);
    lv_timer_reset(s_v.toast_timer);
    lv_timer_resume(s_v.toast_timer);
}

static void tw_ai_prefix(void)
{
    char buf[16];

    snprintf(buf, sizeof(buf), "%s: ", ces_str(CES_STR_AI));
    ces_typewriter_push(s_v.tw, buf);
}

static void view_show_greeting(void)
{
    ces_typewriter_reset(s_v.tw);
    ces_typewriter_set_caret(s_v.tw, false);
    tw_ai_prefix();
    ces_typewriter_push(s_v.tw, ces_str(CES_STR_GREETING));
    ces_typewriter_flush(s_v.tw);
}

/* BIG RED button: same push-to-talk chain as the Enter key (ces_input.c). */
static uint32_t s_ptt_down_ms;
static bool     s_ptt_held;

static void ptt_start(void)
{
#ifndef LVGL_PC_SIMULATOR
    AI_CHAT_MODE_E mode = AI_CHAT_MODE_HOLD;

    if (!ces_hw_mic_present()) {
        view_toast(ces_str(CES_STR_TOAST_NO_MIC));
        return;
    }
    /* In wake and free modes the dot is a tap-to-wake button; holding has no meaning. */
    if ((OPRT_OK == ai_mode_get_curr_mode(&mode)) &&
        ((mode == AI_CHAT_MODE_WAKEUP) || (mode == AI_CHAT_MODE_FREE))) {
        ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
        return;
    }
#endif
    s_ptt_held    = true;
    s_ptt_down_ms = (uint32_t)tal_system_get_millisecond();
#ifndef LVGL_PC_SIMULATOR
    /* Break the current turn on press, not on a short release: TTS goes
     * quiet the moment the button goes down and the mic path opens right
     * away, so the first words of the new question are not dropped. */
    if (ai_mode_get_state() != AI_MODE_STATE_IDLE) {
        ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
    }
    ai_mode_handle_key(TDL_BUTTON_LONG_PRESS_START, NULL);
#endif
}

static void ptt_stop(void)
{
    uint32_t held_ms;

    if (!s_ptt_held) {
        return;
    }
    held_ms    = (uint32_t)tal_system_get_millisecond() - s_ptt_down_ms;
    s_ptt_held = false;
#ifndef LVGL_PC_SIMULATOR
    if (held_ms < CES_CLICK_MAX_MS) {
        /* The break already happened on press; cancel the listen state so a
         * quick tap does not open an empty upload session. */
        ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
    } else {
        ai_mode_handle_key(TDL_BUTTON_PRESS_UP, NULL);
    }
#endif
}

static void ptt_press_cb(lv_event_t *e)
{
    (void)e;
    ptt_start();
}

static void ptt_release_cb(lv_event_t *e)
{
    (void)e;
    ptt_stop();
}

static void view_build(void)
{
    lv_obj_t *mark;
    lv_obj_t *ptt;

    ces_theme_init();

    mark = lv_obj_create(lv_screen_active());
    lv_obj_remove_flag(mark, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(mark, 28, 28);
    lv_obj_set_pos(mark, CES_PAD_X, 30);
    lv_obj_set_style_bg_opa(mark, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(mark, 0, 0);
    lv_obj_set_style_pad_all(mark, 0, 0);
    lv_obj_set_style_radius(mark, 0, 0);
    lv_obj_add_event_cb(mark, brand_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_v.title = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.title, ces_str(CES_STR_AGENT_NAME));
    lv_obj_set_pos(s_v.title, CES_PAD_X + 44, 26);
    lv_obj_set_style_text_font(s_v.title, ces_fonts->serif_30, 0);
    lv_obj_set_style_text_color(s_v.title, CES_C(CES_COLOR_INK), 0);

    s_v.gear = lv_button_create(lv_screen_active());
    lv_obj_remove_flag(s_v.gear, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_v.gear, 44, 44);
    lv_obj_set_pos(s_v.gear, CES_SCREEN_W - CES_PAD_X - 44, 22);
    lv_obj_set_style_bg_opa(s_v.gear, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_v.gear, CES_C(CES_COLOR_SURFACE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(s_v.gear, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(s_v.gear, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_v.gear, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(s_v.gear, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_add_event_cb(s_v.gear, gear_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(s_v.gear, gear_cb, LV_EVENT_CLICKED, NULL);

    s_v.net = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.net, ces_str(CES_STR_NET_OFFLINE));
    lv_obj_set_pos(s_v.net, CES_SCREEN_W - CES_PAD_X - 44 - 16 - 30 - 10 - 200, 34);
    lv_obj_set_width(s_v.net, 200);
    lv_obj_set_style_text_align(s_v.net, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(s_v.net, ces_fonts->sans_16, 0);
    lv_obj_set_style_text_color(s_v.net, CES_C(CES_COLOR_INK_SOFT), 0);

    s_v.wifi = ces_wifi_icon_create(lv_screen_active());
    lv_obj_set_pos(s_v.wifi, CES_SCREEN_W - CES_PAD_X - 44 - 16 - 30, 31);

    ces_wave_init(lv_screen_active());
    s_v.orb = ces_orb_create(lv_screen_active());

    s_v.status = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.status, "");
    lv_obj_set_pos(s_v.status, 0, CES_STATUS_Y);
    lv_obj_set_width(s_v.status, CES_SCREEN_W);
    lv_obj_set_style_text_align(s_v.status, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_v.status, ces_fonts->sans_20, 0);
    lv_obj_set_style_text_color(s_v.status, CES_C(CES_COLOR_INK_SOFT), 0);

    s_v.user = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.user, "");
    lv_label_set_long_mode(s_v.user, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(s_v.user, CES_PAD_X, CES_USER_Y);
    lv_obj_set_size(s_v.user, CES_SCREEN_W - 2 * CES_PAD_X, 28);
    lv_obj_set_style_text_font(s_v.user, ces_fonts->sans_20, 0);
    lv_obj_set_style_text_color(s_v.user, CES_C(CES_COLOR_INK_SOFT), 0);
    lv_obj_set_style_text_align(s_v.user, LV_TEXT_ALIGN_CENTER, 0);

    s_v.tw = ces_typewriter_create(lv_screen_active());
    lv_obj_set_pos(s_v.tw, CES_PAD_X, CES_REPLY_Y);
    lv_obj_set_size(s_v.tw, CES_SCREEN_W - 2 * CES_PAD_X, CES_REPLY_H);

    s_v.hint = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.hint, "");
    lv_obj_set_pos(s_v.hint, 0, CES_HINT_Y);
    lv_obj_set_width(s_v.hint, CES_SCREEN_W);
    lv_obj_set_style_text_align(s_v.hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_v.hint, ces_fonts->sans_16, 0);
    lv_obj_set_style_text_color(s_v.hint, CES_C(CES_COLOR_INK_FAINT), 0);

    /* Small red dot in the bottom-right corner: push-to-talk in hold mode,
     * tap-to-wake in wake mode. Created before the menu pages so they cover it. */
    ptt = lv_button_create(lv_screen_active());
    lv_obj_remove_flag(ptt, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(ptt, CES_PTT_D, CES_PTT_D);
    lv_obj_set_pos(ptt, CES_PTT_CX - CES_PTT_D / 2, CES_PTT_CY - CES_PTT_D / 2);
    lv_obj_set_style_radius(ptt, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ptt, CES_C(CES_COLOR_RED), 0);
    lv_obj_set_style_bg_opa(ptt, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(ptt, CES_C(CES_COLOR_RED_DEEP), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(ptt, CES_C(CES_COLOR_RED_DEEP), 0);
    lv_obj_set_style_border_width(ptt, 2, 0);
    lv_obj_set_style_shadow_color(ptt, CES_C(CES_COLOR_RED_DEEP), 0);
    lv_obj_set_style_shadow_width(ptt, 14, 0);
    lv_obj_set_style_shadow_opa(ptt, LV_OPA_20, 0);
    lv_obj_add_event_cb(ptt, ptt_press_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(ptt, ptt_release_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(ptt, ptt_release_cb, LV_EVENT_PRESS_LOST, NULL);
    s_v.ptt = ptt;

    s_v.toast = lv_label_create(lv_screen_active());
    lv_label_set_text(s_v.toast, "");
    lv_obj_set_pos(s_v.toast, (CES_SCREEN_W - 520) / 2, 34);
    lv_obj_set_width(s_v.toast, 520);
    lv_obj_set_style_text_align(s_v.toast, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(s_v.toast, ces_fonts->sans_16, 0);
    lv_obj_set_style_text_color(s_v.toast, CES_C(CES_COLOR_ACCENT_DEEP), 0);
    lv_obj_add_flag(s_v.toast, LV_OBJ_FLAG_HIDDEN);
    s_v.toast_timer = lv_timer_create(toast_timer_cb, CES_TOAST_MS, NULL);
    lv_timer_pause(s_v.toast_timer);

    ces_pages_init(lv_screen_active());
    ces_settings_create(lv_screen_active());

    s_v.greeting = true;
    view_show_greeting();
    view_refresh();
    s_ui_built = true;
#ifndef LVGL_PC_SIMULATOR
    if (s_v.pairing) {
        qr_overlay_open_locked();
    }
#endif
}

/* Peaks decay only when no fresh audio frame arrived, so slow frame rates do not flicker. */
static void level_timer_cb(lv_timer_t *timer)
{
    float level = 0.0f;

    (void)timer;
    if (s_v.state == CES_ORB_SPEAK) {
        level = s_spk_level;
    } else if (s_v.state == CES_ORB_LISTEN) {
        level = s_mic_level;
    }
    if (lv_tick_elaps(s_mic_tick) > 150) {
        s_mic_level *= 0.80f;
    }
    if (lv_tick_elaps(s_spk_tick) > 150) {
        s_spk_level *= 0.80f;
    }
    ces_orb_set_level(level);
    ces_wave_set_level(level);
}

#ifndef LVGL_PC_SIMULATOR
/* Taps the decoded PCM on its way to the speaker. */
static OPERATE_RET tap_open(PLAYER_CONSUMER_HANDLE *handle)
{
    return g_consumer_speaker.open(handle);
}

static OPERATE_RET tap_close(PLAYER_CONSUMER_HANDLE handle)
{
    return g_consumer_speaker.close(handle);
}

static OPERATE_RET tap_start(PLAYER_CONSUMER_HANDLE handle)
{
    return g_consumer_speaker.start(handle);
}

static OPERATE_RET tap_stop(PLAYER_CONSUMER_HANDLE handle)
{
    return g_consumer_speaker.stop(handle);
}

static OPERATE_RET tap_set_volume(PLAYER_CONSUMER_HANDLE handle, uint32_t volume)
{
    return g_consumer_speaker.set_volume(handle, volume);
}

static OPERATE_RET tap_write(PLAYER_CONSUMER_HANDLE handle, const void *buf, uint32_t len)
{
    const int16_t *pcm = (const int16_t *)buf;
    uint32_t       n   = len / 2;
    int32_t        peak = 0;
    uint32_t       i;

    for (i = 0; i < n; i++) {
        int32_t v = pcm[i];

        if (v < 0) {
            v = -v;
        }
        if (v > peak) {
            peak = v;
        }
    }
    ces_ui_push_speaker_level((uint32_t)peak);
    return g_consumer_speaker.write(handle, buf, len);
}

static const AI_PLAYER_CONSUMER_T s_tap_consumer = {
    .open       = tap_open,
    .close      = tap_close,
    .start      = tap_start,
    .write      = tap_write,
    .stop       = tap_stop,
    .set_volume = tap_set_volume,
};

static void volume_timer_cb(TIMER_ID timer_id, void *arg)
{
    (void)timer_id;
    (void)arg;
    ai_chat_set_volume(s_volume_value);
    if (s_v.online) {
        ai_audio_volume_upload();
    }
}
#endif

/***********************************************************
*******************AI UI callbacks**************************
***********************************************************/
static OPERATE_RET ui_disp_init(void)
{
#ifndef LVGL_PC_SIMULATOR
    OPERATE_RET rt;

    lv_vendor_init(DISPLAY_NAME);
    lv_vendor_start(5, 1024 * 8);

    /* The Xwayland connection can outlast the SDL init wait; the display is
     * then missing and building widgets would dereference a NULL screen. */
    if (lv_screen_active() == NULL) {
        PR_ERR("lvgl display not ready, ui skipped");
        return OPRT_COM_ERROR;
    }
#endif

    ces_lock();
    ces_bright_init();
    view_build();
    lv_timer_create(level_timer_cb, CES_LEVEL_MS, NULL);
    ces_attract_init(s_v.orb);
    ces_unlock();

#ifndef LVGL_PC_SIMULATOR
    ces_input_init();

    rt = OPRT_OK;
    return rt;
#else
    return OPRT_OK;
#endif
}

static void ui_disp_emotion(char *emotion)
{
    (void)emotion;
}

static void ui_disp_ai_mode_state(char *string)
{
    (void)string;
}

static void ui_disp_notification(char *string)
{
    ces_lock();
    view_toast(string);
    ces_unlock();
}

static void ui_disp_wifi_state(AI_UI_WIFI_STATUS_E wifi_status)
{
    (void)wifi_status;
}

static void ui_disp_ai_chat_mode(char *string)
{
    (void)string;
}

static void ui_disp_other_msg(uint32_t type, uint8_t *data, int len)
{
    (void)data;
    (void)len;
    if ((type != AI_UI_DISP_NETCFG_BEGIN) && (type != AI_UI_DISP_NETCFG_COMPLETE) &&
        (type != AI_UI_DISP_NETCFG_RESET)) {
        return;
    }
    ces_lock();
    s_v.pairing = (type == AI_UI_DISP_NETCFG_BEGIN);
    view_refresh();
#ifndef LVGL_PC_SIMULATOR
    if (type == AI_UI_DISP_NETCFG_BEGIN) {
        qr_overlay_open_locked();
    } else if (type == AI_UI_DISP_NETCFG_COMPLETE) {
        qr_overlay_close_locked();
    }
#endif
    ces_unlock();
}

static void chat_disp_open(void)
{
}

static void chat_disp_close(void)
{
}

static void chat_disp_user_msg(char *string)
{
    ces_lock();
    ces_text_clean(s_v.user_text, sizeof(s_v.user_text), string);
    lv_label_set_text_fmt(s_v.user, "%s: %s", ces_str(CES_STR_YOU), s_v.user_text);
    s_v.greeting = false;
    ces_typewriter_reset(s_v.tw);
    ces_typewriter_set_caret(s_v.tw, true);
    ces_unlock();
}

static void chat_disp_ai_msg(char *string)
{
    ces_lock();
    ces_typewriter_reset(s_v.tw);
    tw_ai_prefix();
    ces_typewriter_push(s_v.tw, string);
    ces_typewriter_set_caret(s_v.tw, true);
    ces_unlock();
}

static void chat_stream_start(void)
{
    ces_lock();
    ces_typewriter_reset(s_v.tw);
    tw_ai_prefix();
    ces_typewriter_set_caret(s_v.tw, true);
    ces_unlock();
}

static void chat_stream_data(char *string)
{
    ces_lock();
    ces_typewriter_push(s_v.tw, string);
    ces_unlock();
}

static void chat_stream_end(void)
{
    ces_lock();
    ces_typewriter_flush(s_v.tw);
    ces_unlock();
}

static void chat_disp_system_msg(char *string)
{
    ces_lock();
    view_toast(string);
    ces_unlock();
}

static const AI_UI_CHAT_INTFS_T s_chat_intfs = {
    .disp_open              = chat_disp_open,
    .disp_close             = chat_disp_close,
    .disp_user_msg          = chat_disp_user_msg,
    .disp_ai_msg            = chat_disp_ai_msg,
    .disp_ai_msg_stream_start = chat_stream_start,
    .disp_ai_msg_stream_data  = chat_stream_data,
    .disp_ai_msg_stream_end   = chat_stream_end,
    .disp_system_msg        = chat_disp_system_msg,
};

static const AI_UI_INTFS_T s_ui_intfs = {
    .disp_init          = ui_disp_init,
    .disp_emotion       = ui_disp_emotion,
    .disp_ai_mode_state = ui_disp_ai_mode_state,
    .disp_notification  = ui_disp_notification,
    .disp_wifi_state    = ui_disp_wifi_state,
    .disp_ai_chat_mode  = ui_disp_ai_chat_mode,
    .disp_other_msg     = ui_disp_other_msg,
};

/***********************************************************
********************public function*************************
***********************************************************/
OPERATE_RET ces_ui_register(void)
{
    OPERATE_RET rt;

    ces_i18n_init();
    ces_wifi_init();

    rt = ai_ui_chat_register((AI_UI_CHAT_INTFS_T *)&s_chat_intfs);
    if (rt != OPRT_OK) {
        return rt;
    }
    return ai_ui_register((AI_UI_INTFS_T *)&s_ui_intfs);
}

void ces_ui_set_online(bool online)
{
    ces_lock();
    s_v.online = online;
    view_refresh();
    ces_unlock();
}

bool ces_ui_is_online(void)
{
    return s_v.online;
}

bool ces_ui_is_pairing(void)
{
    return s_v.pairing;
}

void ces_ui_toast(const char *text)
{
    ces_lock();
    view_toast(text);
    ces_unlock();
}

void ces_ui_restart_app(void)
{
    char  argv0[128] = "";
    FILE *fp = fopen("/proc/self/cmdline", "rb");

    if (fp != NULL) {
        size_t n = fread(argv0, 1, sizeof(argv0) - 1, fp);
        argv0[n] = '\0';
        fclose(fp);
    }
    if (argv0[0] == '\0') {
        strcpy(argv0, "app_QIO");
    }

    PR_INFO("app restart: exec %s", argv0);
    execl("/proc/self/exe", argv0, (char *)NULL);
    PR_ERR("exec self failed: %d", errno);
}

/***********************************************************
*********************pairing QR overlay*********************
***********************************************************/
#ifndef LVGL_PC_SIMULATOR
static lv_obj_t       *s_qr_overlay;
static uint8_t        *s_qr_buf;
static lv_image_dsc_t  s_qr_dsc;

static void qr_overlay_close_cb(lv_event_t *e)
{
    (void)e;
    if (s_qr_overlay != NULL) {
        lv_obj_delete(s_qr_overlay);
        s_qr_overlay = NULL;
    }
    if (s_qr_buf != NULL) {
        free(s_qr_buf);
        s_qr_buf = NULL;
    }
}

/* Renders the binding URL into an ARGB8888 image: QR modules on a quiet white
 * field. This LVGL's software blend only converts rgb565/rgb888/xrgb8888/
 * argb8888 sources; grey formats are silently skipped and draw nothing. */
static bool qr_render(void)
{
    char               url[192];
    uint8_t           *tmp;
    uint8_t           *cod;
    int                n, quiet, px, scale, size, x, y, sx, sy;
    uint32_t          *pix;
    bool               ok;
    tuya_iot_client_t *client = tuya_iot_client_get();
    const char        *pid    = (client && client->config.productkey && *client->config.productkey)
                                    ? client->config.productkey
                                    : TUYA_PRODUCT_ID;
    const char        *uuid   = (client && client->config.uuid && *client->config.uuid)
                                    ? client->config.uuid
                                    : TUYA_OPENSDK_UUID;

    if ((uuid == NULL) || (uuid[0] == '\0')) {
        PR_WARN("qr render skipped: empty device uuid");
        return false;
    }

    snprintf(url, sizeof(url), "https://smartapp.tuya.com/s/p?p=%s&uuid=%s&v=2.0", pid, uuid);

    tmp = malloc(qrcodegen_BUFFER_LEN_MAX);
    cod = malloc(qrcodegen_BUFFER_LEN_MAX);
    if ((tmp == NULL) || (cod == NULL)) {
        free(tmp);
        free(cod);
        return false;
    }
    ok = qrcodegen_encodeText(url, tmp, cod, qrcodegen_Ecc_LOW, qrcodegen_VERSION_MIN,
                              qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true);
    free(tmp);
    if (!ok) {
        free(cod);
        return false;
    }

    n     = qrcodegen_getSize(cod);
    quiet = 4;
    px    = n + 2 * quiet;
    scale = 300 / px;
    if (scale < 3) {
        scale = 3;
    }
    size = px * scale;

    s_qr_buf = malloc((size_t)size * (size_t)size * 4);
    if (s_qr_buf == NULL) {
        free(cod);
        return false;
    }
    memset(s_qr_buf, 0xFF, (size_t)size * (size_t)size * 4);
    pix = (uint32_t *)s_qr_buf;
    for (y = 0; y < n; y++) {
        for (x = 0; x < n; x++) {
            if (!qrcodegen_getModule(cod, x, y)) {
                continue;
            }
            for (sy = 0; sy < scale; sy++) {
                for (sx = 0; sx < scale; sx++) {
                    pix[(size_t)((y + quiet) * scale + sy) * (size_t)size +
                        (size_t)((x + quiet) * scale + sx)] = 0xFF000000u;
                }
            }
        }
    }
    free(cod);

    memset(&s_qr_dsc, 0, sizeof(s_qr_dsc));
    s_qr_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
    s_qr_dsc.header.cf     = LV_COLOR_FORMAT_ARGB8888;
    s_qr_dsc.header.w      = (uint32_t)size;
    s_qr_dsc.header.h      = (uint32_t)size;
    s_qr_dsc.header.stride = (uint32_t)size * 4;
    s_qr_dsc.data_size     = (uint32_t)size * (uint32_t)size * 4;
    s_qr_dsc.data          = s_qr_buf;
    return true;
}

static lv_obj_t *ovl_label_create(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);

    lv_label_set_text(lab, "");
    lv_obj_set_style_text_font(lab, font, 0);
    lv_obj_set_style_text_color(lab, CES_C(color), 0);
    return lab;
}

static void qr_overlay_build(void)
{
    lv_obj_t *card, *title, *img, *hint, *close_hint;
    int32_t   qr_side = (int32_t)s_qr_dsc.header.w;
    int32_t   card_h  = 20 + 28 + 12 + qr_side + 12 + 48 + 24 + 16;

    s_qr_overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(s_qr_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_qr_overlay, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_qr_overlay, 0, 0);
    lv_obj_set_style_bg_color(s_qr_overlay, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_bg_opa(s_qr_overlay, LV_OPA_60, 0);
    lv_obj_set_style_border_width(s_qr_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_qr_overlay, 0, 0);
    lv_obj_set_style_radius(s_qr_overlay, 0, 0);
    lv_obj_add_event_cb(s_qr_overlay, qr_overlay_close_cb, LV_EVENT_CLICKED, NULL);

    card = lv_obj_create(s_qr_overlay);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    /* Not clickable: taps on the card fall through to the overlay and close it. */
    lv_obj_remove_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(card, 420, card_h);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_color(card, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(card, 20, 0);
    lv_obj_set_style_pad_all(card, 0, 0);

    title = ovl_label_create(card, ces_fonts->sans_20, CES_COLOR_INK);
    lv_label_set_text(title, ces_str(CES_STR_QR_TITLE));
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);

    img = lv_image_create(card);
    lv_image_set_src(img, &s_qr_dsc);
    lv_obj_align(img, LV_ALIGN_TOP_MID, 0, 60);

    hint = ovl_label_create(card, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_label_set_text(hint, ces_str(CES_STR_QR_HINT));
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(hint, 420 - 48);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 60 + qr_side + 10);

    close_hint = ovl_label_create(card, ces_fonts->sans_16, CES_COLOR_INK_FAINT);
    lv_label_set_text(close_hint, ces_str(CES_STR_QR_CLOSE));
    lv_obj_align(close_hint, LV_ALIGN_TOP_MID, 0, 60 + qr_side + 10 + 48 + 8);
}

static void qr_overlay_open_locked(void)
{
    if (!s_ui_built || (s_qr_overlay != NULL)) {
        return;
    }
    if (!qr_render()) {
        PR_ERR("qr render failed");
        return;
    }
    qr_overlay_build();
}

static void qr_overlay_close_locked(void)
{
    if (s_qr_overlay != NULL) {
        qr_overlay_close_cb(NULL);
    }
}
#endif /* LVGL_PC_SIMULATOR */

void ces_ui_show_pairing_qr(void)
{
#ifndef LVGL_PC_SIMULATOR
    ces_lock();
    if (!s_ui_built) {
        ces_unlock();
        return;
    }
    if (s_qr_overlay != NULL) {
        qr_overlay_close_cb(NULL);
        ces_unlock();
        return;
    }
    if (!qr_render()) {
        PR_ERR("qr render failed");
        ces_unlock();
        return;
    }
    qr_overlay_build();
    ces_unlock();
#endif
}

/***********************************************************
***********************wifi overlay************************
***********************************************************/
#ifndef LVGL_PC_SIMULATOR
typedef struct {
    lv_obj_t      *overlay;
    lv_obj_t      *card;
    lv_obj_t      *status;
    lv_obj_t      *list;
    lv_obj_t      *pw_card;
    lv_obj_t      *pw_title;
    lv_obj_t      *pw_ta;
    lv_obj_t      *kb;
    lv_obj_t      *pw_connect;
    lv_obj_t      *pw_cancel;
    lv_timer_t    *poll;
    CES_WIFI_AP_T  rows[CES_WIFI_MAX_AP];
    int            row_count;
    int            seen_scan;
    int            seen_conn;
    bool           connecting;
    char           pw_ssid[CES_WIFI_SSID_MAX];
    char           fallback_ssid[CES_WIFI_SSID_MAX];
} WIFI_V_T;

static WIFI_V_T s_wf;
static bool    s_wf_open;

static void wifi_close(void);

static void wifi_close_cb(lv_event_t *e)
{
    (void)e;
    wifi_close();
}

static void wifi_label_set(lv_obj_t *label, const char *text)
{
    const char *cur = lv_label_get_text(label);

    if ((cur == NULL) || (strcmp(cur, text) != 0)) {
        lv_label_set_text(label, text);
    }
}

static void wifi_status_update(void)
{
    const char *text;

    if (s_wf.connecting) {
        text = ces_str(CES_STR_WIFI_CONNECTING);
    } else if (ces_wifi_scan_busy()) {
        text = ces_str(CES_STR_WIFI_SCANNING);
    } else if (s_wf.row_count == 0) {
        text = ces_str(CES_STR_WIFI_EMPTY);
    } else {
        text = "";
    }
    wifi_label_set(s_wf.status, text);
}

static void wifi_pw_set_busy(bool busy)
{
    if (s_wf.pw_connect == NULL) {
        return;
    }
    if (busy) {
        lv_obj_add_state(s_wf.pw_connect, LV_STATE_DISABLED);
        lv_obj_add_state(s_wf.pw_cancel, LV_STATE_DISABLED);
    } else {
        lv_obj_remove_state(s_wf.pw_connect, LV_STATE_DISABLED);
        lv_obj_remove_state(s_wf.pw_cancel, LV_STATE_DISABLED);
    }
}

static void wifi_start_connect(const char *ssid, const char *pw)
{
    s_wf.fallback_ssid[0] = '\0';
    if (!ces_wifi_connect(ssid, pw)) {
        view_toast(ces_str(CES_STR_WIFI_FAILED));
        return;
    }
    s_wf.connecting = true;
    s_wf.seen_conn  = ces_wifi_conn_gen();
    view_toast(ces_str(CES_STR_WIFI_CONNECTING));
    wifi_pw_set_busy(true);
}

/* Stored-profile connect: NM reuses the saved password; on failure we fall
 * back to the password keyboard instead of asking the user to retype. */
static void wifi_start_known_connect(const char *ssid)
{
    snprintf(s_wf.fallback_ssid, sizeof(s_wf.fallback_ssid), "%s", ssid);
    if (!ces_wifi_connect_known(ssid)) {
        s_wf.fallback_ssid[0] = '\0';
        view_toast(ces_str(CES_STR_WIFI_FAILED));
        return;
    }
    s_wf.connecting = true;
    s_wf.seen_conn  = ces_wifi_conn_gen();
    view_toast(ces_str(CES_STR_WIFI_CONNECTING));
    wifi_pw_set_busy(true);
}

static void wifi_show_pw_card(const char *ssid)
{
    snprintf(s_wf.pw_ssid, sizeof(s_wf.pw_ssid), "%s", ssid);
    lv_label_set_text(s_wf.pw_title, s_wf.pw_ssid);
    lv_textarea_set_text(s_wf.pw_ta, "");
    lv_keyboard_set_textarea(s_wf.kb, s_wf.pw_ta);
    lv_obj_add_flag(s_wf.card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_wf.pw_card, LV_OBJ_FLAG_HIDDEN);
}

static void wifi_row_cb(lv_event_t *e)
{
    int            idx = (int)(intptr_t)lv_event_get_user_data(e);
    CES_WIFI_AP_T *ap;

    if ((idx < 0) || (idx >= s_wf.row_count) || s_wf.connecting) {
        return;
    }
    ap = &s_wf.rows[idx];
    if (ap->known) {
        wifi_start_known_connect(ap->ssid);
    } else if (!ap->secure) {
        wifi_start_connect(ap->ssid, NULL);
    } else {
        wifi_show_pw_card(ap->ssid);
    }
}

static void wifi_pw_cancel_cb(lv_event_t *e)
{
    (void)e;
    lv_obj_add_flag(s_wf.pw_card, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(s_wf.card, LV_OBJ_FLAG_HIDDEN);
}

static void wifi_pw_connect_cb(lv_event_t *e)
{
    (void)e;
    wifi_start_connect(s_wf.pw_ssid, lv_textarea_get_text(s_wf.pw_ta));
}

static void wifi_row_create(lv_obj_t *parent, int y, const CES_WIFI_AP_T *ap, int idx)
{
    lv_obj_t *row, *name, *right;
    char      buf[48], nb[CES_WIFI_SSID_MAX + 4];

    row = lv_button_create(parent);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(row, 560, 48);
    lv_obj_set_pos(row, 0, y);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(row, CES_C(CES_COLOR_SURFACE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(row, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(row, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(row, 10, LV_PART_MAIN);
    lv_obj_add_event_cb(row, wifi_row_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);

    snprintf(nb, sizeof(nb), "%s%s", ap->active ? "\u2022 " : "", ap->ssid);
    name = ovl_label_create(row, ces_fonts->sans_20, CES_COLOR_INK);
    lv_label_set_text(name, nb);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_width(name, 340);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 8, 0);

    snprintf(buf, sizeof(buf), "%s  %d%%", ap->secure ? ap->sec : ces_str(CES_STR_WIFI_OPEN),
             (int)ap->signal);
    right = ovl_label_create(row, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_label_set_text(right, buf);
    lv_obj_set_width(right, 180);
    lv_obj_set_style_text_align(right, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -8, 0);
}

static void wifi_group_header(lv_obj_t *parent, int y, const char *text)
{
    lv_obj_t *lab = ovl_label_create(parent, ces_fonts->sans_16, CES_COLOR_INK_SOFT);

    lv_label_set_text(lab, text);
    lv_obj_set_pos(lab, 8, y + 2);
}

static void wifi_list_rebuild(void)
{
    CES_WIFI_AP_T ordered[CES_WIFI_MAX_AP];
    const char   *headers[3] = { ces_str(CES_STR_WIFI_HDR_CONNECTED), ces_str(CES_STR_WIFI_HDR_KNOWN),
                                 ces_str(CES_STR_WIFI_HDR_AVAILABLE) };
    int           bounds[3];
    int           n = 0, y = 0, i, g;

    if (s_wf.list == NULL) {
        return;
    }
    lv_obj_clean(s_wf.list);

    /* Reorder: connected, then saved, then the rest; rows[] index == callback idx. */
    for (g = 0; g < 3; g++) {
        bounds[g] = n;
        for (i = 0; i < s_wf.row_count; i++) {
            const CES_WIFI_AP_T *ap = &s_wf.rows[i];
            bool                 match;

            if (g == 0) {
                match = ap->active;
            } else if (g == 1) {
                match = !ap->active && ap->known;
            } else {
                match = !ap->active && !ap->known;
            }
            if (match) {
                ordered[n++] = *ap;
            }
        }
    }
    if (n > 0) {
        memcpy(s_wf.rows, ordered, (size_t)n * sizeof(s_wf.rows[0]));
    }

    for (g = 0; g < 3; g++) {
        int end = (g < 2) ? bounds[g + 1] : n;
        int k;

        if (bounds[g] >= end) {
            continue;
        }
        wifi_group_header(s_wf.list, y, headers[g]);
        y += 30;
        for (k = bounds[g]; k < end; k++) {
            wifi_row_create(s_wf.list, y, &s_wf.rows[k], k);
            y += 52;
        }
        y += 6;
    }
}

static void wifi_poll_cb(lv_timer_t *timer)
{
    (void)timer;
    if (!s_wf_open) {
        return;
    }

    {
        int sg = ces_wifi_scan_gen();

        if ((sg != s_wf.seen_scan) && !ces_wifi_scan_busy()) {
            s_wf.seen_scan = sg;
            s_wf.row_count = ces_wifi_get_aps(s_wf.rows, CES_WIFI_MAX_AP);
            wifi_list_rebuild();
        }
    }
    wifi_status_update();

    if (s_wf.connecting) {
        int cg = ces_wifi_conn_gen();

        if (cg != s_wf.seen_conn) {
            s_wf.seen_conn  = cg;
            s_wf.connecting = false;
            if (ces_wifi_conn_status() == 2) {
                char buf[128];

                snprintf(buf, sizeof(buf), ces_str(CES_STR_WIFI_OK_FMT), ces_wifi_conn_ssid());
                view_toast(buf);
                wifi_close();
                return;
            }
            view_toast(ces_str(CES_STR_WIFI_FAILED));
            wifi_pw_set_busy(false);
            if (s_wf.fallback_ssid[0] != '\0') {
                wifi_show_pw_card(s_wf.fallback_ssid);
                s_wf.fallback_ssid[0] = '\0';
            }
        }
    }
}

static lv_obj_t *wifi_close_button_create(lv_obj_t *parent)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *lab;

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, 44, 44);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 0, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, wifi_close_cb, LV_EVENT_CLICKED, NULL);

    lab = ovl_label_create(btn, ces_fonts->sans_24, CES_COLOR_INK);
    lv_label_set_text(lab, "\u00D7");
    lv_obj_center(lab);
    return btn;
}

static void wifi_scan_click_cb(lv_event_t *e)
{
    (void)e;
    ces_wifi_scan();
    wifi_status_update();
}

static lv_obj_t *wifi_action_create(lv_obj_t *parent, lv_event_cb_t cb, const char *text, int32_t w,
                                    int32_t x, int32_t y)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *lab;

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, w, 38);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);

    lab = ovl_label_create(btn, ces_fonts->sans_16, CES_COLOR_INK);
    lv_label_set_text(lab, text);
    lv_obj_center(lab);
    return btn;
}

static void wifi_build(void)
{
    lv_obj_t *title, *pw_cap;

    memset(&s_wf, 0, sizeof(s_wf));

    s_wf.overlay = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(s_wf.overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_wf.overlay, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_wf.overlay, 0, 0);
    lv_obj_set_style_bg_color(s_wf.overlay, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_bg_opa(s_wf.overlay, LV_OPA_60, 0);
    lv_obj_set_style_border_width(s_wf.overlay, 0, 0);
    lv_obj_set_style_pad_all(s_wf.overlay, 0, 0);
    lv_obj_set_style_radius(s_wf.overlay, 0, 0);
    lv_obj_add_event_cb(s_wf.overlay, wifi_close_cb, LV_EVENT_CLICKED, NULL);

    s_wf.card = lv_obj_create(s_wf.overlay);
    lv_obj_remove_flag(s_wf.card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_wf.card, 640, 440);
    lv_obj_center(s_wf.card);
    lv_obj_set_style_bg_color(s_wf.card, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_wf.card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_wf.card, 1, 0);
    lv_obj_set_style_border_color(s_wf.card, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(s_wf.card, 20, 0);
    lv_obj_set_style_pad_all(s_wf.card, 0, 0);

    title = ovl_label_create(s_wf.card, ces_fonts->sans_20, CES_COLOR_INK);
    lv_label_set_text(title, ces_str(CES_STR_SETTINGS_WIFI));
    lv_obj_set_pos(title, 32, 20);

    lv_obj_set_pos(wifi_close_button_create(s_wf.card), 640 - 32 - 44, 12);
    wifi_action_create(s_wf.card, wifi_scan_click_cb, ces_str(CES_STR_WIFI_SCAN_BTN), 100, 452, 14);

    s_wf.status = ovl_label_create(s_wf.card, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_wf.status, 32, 54);
    lv_obj_set_width(s_wf.status, 576);

    s_wf.list = lv_obj_create(s_wf.card);
    lv_obj_set_pos(s_wf.list, 32, 82);
    lv_obj_set_size(s_wf.list, 576, 336);
    lv_obj_set_style_bg_opa(s_wf.list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_wf.list, 0, 0);
    lv_obj_set_style_radius(s_wf.list, 0, 0);
    lv_obj_set_style_pad_all(s_wf.list, 0, 0);
    lv_obj_set_scroll_dir(s_wf.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_wf.list, LV_SCROLLBAR_MODE_AUTO);

    /* Password entry card, shown after picking a secured network. */
    s_wf.pw_card = lv_obj_create(s_wf.overlay);
    lv_obj_remove_flag(s_wf.pw_card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_wf.pw_card, 640, 520);
    lv_obj_center(s_wf.pw_card);
    lv_obj_set_style_bg_color(s_wf.pw_card, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_wf.pw_card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_wf.pw_card, 1, 0);
    lv_obj_set_style_border_color(s_wf.pw_card, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(s_wf.pw_card, 20, 0);
    lv_obj_set_style_pad_all(s_wf.pw_card, 0, 0);

    s_wf.pw_title = ovl_label_create(s_wf.pw_card, ces_fonts->sans_20, CES_COLOR_INK);
    lv_label_set_text(s_wf.pw_title, "");
    lv_obj_set_pos(s_wf.pw_title, 32, 20);
    lv_obj_set_width(s_wf.pw_title, 520);
    lv_label_set_long_mode(s_wf.pw_title, LV_LABEL_LONG_DOT);

    pw_cap = ovl_label_create(s_wf.pw_card, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_label_set_text(pw_cap, ces_str(CES_STR_WIFI_PASSWORD));
    lv_obj_set_pos(pw_cap, 32, 58);

    s_wf.pw_ta = lv_textarea_create(s_wf.pw_card);
    lv_obj_set_pos(s_wf.pw_ta, 32, 86);
    lv_obj_set_size(s_wf.pw_ta, 576, 52);
    lv_textarea_set_one_line(s_wf.pw_ta, true);
    lv_textarea_set_password_mode(s_wf.pw_ta, true);
    lv_textarea_set_max_length(s_wf.pw_ta, 63);
    lv_textarea_set_placeholder_text(s_wf.pw_ta, ces_str(CES_STR_WIFI_PASSWORD));
    lv_obj_set_style_bg_color(s_wf.pw_ta, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_wf.pw_ta, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_wf.pw_ta, 1, 0);
    lv_obj_set_style_border_color(s_wf.pw_ta, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(s_wf.pw_ta, 10, 0);
    lv_obj_set_style_text_font(s_wf.pw_ta, ces_fonts->sans_20, 0);
    lv_obj_set_style_text_color(s_wf.pw_ta, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_pad_left(s_wf.pw_ta, 12, 0);
    lv_obj_set_style_pad_right(s_wf.pw_ta, 12, 0);

    s_wf.kb = lv_keyboard_create(s_wf.pw_card);
    /* The v9 keyboard constructor pins itself with style_align BOTTOM_MID;
     * clear it so set_size/set_pos control the placement. */
    lv_obj_set_style_align(s_wf.kb, LV_ALIGN_DEFAULT, 0);
    lv_obj_set_size(s_wf.kb, 576, 300);
    lv_obj_set_pos(s_wf.kb, 32, 148);
    lv_obj_set_style_bg_opa(s_wf.kb, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_wf.kb, 0, LV_PART_MAIN);
    lv_keyboard_set_textarea(s_wf.kb, s_wf.pw_ta);

    s_wf.pw_cancel = wifi_action_create(s_wf.pw_card, wifi_pw_cancel_cb, ces_str(CES_STR_WIFI_CANCEL),
                                        172, 32, 468);
    s_wf.pw_connect = wifi_action_create(s_wf.pw_card, wifi_pw_connect_cb, ces_str(CES_STR_WIFI_CONNECT),
                                         172, 640 - 32 - 172, 468);

    lv_obj_add_flag(s_wf.pw_card, LV_OBJ_FLAG_HIDDEN);
}

static void wifi_close(void)
{
    if (!s_wf_open) {
        return;
    }
    s_wf_open = false;
    if (s_wf.poll != NULL) {
        lv_timer_delete(s_wf.poll);
        s_wf.poll = NULL;
    }
    if (s_wf.overlay != NULL) {
        lv_obj_delete(s_wf.overlay);
    }
    memset(&s_wf, 0, sizeof(s_wf));
}
#endif /* LVGL_PC_SIMULATOR */

void ces_ui_show_wifi(void)
{
#ifndef LVGL_PC_SIMULATOR
    ces_lock();
    if (!s_ui_built) {
        ces_unlock();
        return;
    }
    if (s_wf_open) {
        wifi_close();
        ces_unlock();
        return;
    }
    wifi_build();
    s_wf_open      = true;
    s_wf.seen_scan = ces_wifi_scan_gen();
    s_wf.seen_conn = ces_wifi_conn_gen();
    s_wf.connecting = (ces_wifi_conn_status() == 1);
    s_wf.poll      = lv_timer_create(wifi_poll_cb, 250, NULL);

    s_wf.row_count = ces_wifi_get_aps(s_wf.rows, CES_WIFI_MAX_AP);
    wifi_list_rebuild();
    wifi_status_update();
    if (s_wf.connecting) {
        wifi_pw_set_busy(true);
    }
    ces_wifi_scan();
    ces_unlock();
#endif
}

void ces_ui_on_mode_state(uint32_t state)
{
    ces_lock();
    switch (state) {
    case CES_STATE_LISTEN:
        s_v.state = CES_ORB_LISTEN;
        break;
    case CES_STATE_UPLOAD:
    case CES_STATE_THINK:
        s_v.state = CES_ORB_THINK;
        if (!s_v.greeting) {
            ces_typewriter_set_caret(s_v.tw, true);
        }
        break;
    case CES_STATE_SPEAK:
        s_v.state = CES_ORB_SPEAK;
        break;
    default:
        s_v.state = CES_ORB_IDLE;
        ces_typewriter_set_caret(s_v.tw, false);
        break;
    }
    view_refresh();
    ces_unlock();
}

void ces_ui_on_talk_mode_changed(void)
{
    ces_lock();
    view_refresh();
    ces_unlock();
}

void ces_ui_push_mic_level(uint32_t peak)
{
    s_mic_level = ces_peak_to_mic_level(peak);
    s_mic_tick  = lv_tick_get();
}

void ces_ui_push_speaker_level(uint32_t peak)
{
    s_spk_level = ces_peak_to_level(peak);
    s_spk_tick  = lv_tick_get();
}

void ces_ui_attach_player(void)
{
#ifndef LVGL_PC_SIMULATOR
    int volume = 0;

    /* Must run after ai_chat_init(): the player binds the default speaker while initialising. */
    tuya_ai_player_set_consumer((AI_PLAYER_CONSUMER_T *)&s_tap_consumer);

    volume = ai_chat_get_volume();
    ces_lock();
    ces_settings_set_volume(volume);
    ces_unlock();
#endif
}

void ces_ui_on_language_changed(void)
{
    ces_lock();
    if (!s_ui_built) {
        ces_unlock();
        return;
    }
    lv_label_set_text(s_v.title, ces_str(CES_STR_AGENT_NAME));
    ces_pages_refresh();
    if (s_v.greeting) {
        view_show_greeting();
    } else {
        lv_label_set_text_fmt(s_v.user, "%s: %s", ces_str(CES_STR_YOU), s_v.user_text);
    }
    view_refresh();
    ces_unlock();
}

void ces_ui_on_volume_changed(int volume)
{
#ifndef LVGL_PC_SIMULATOR
    static TIMER_ID s_vol_timer = NULL;

    s_volume_value = (uint8_t)volume;
    if (NULL == s_vol_timer) {
        tal_sw_timer_create(volume_timer_cb, &s_volume_value, &s_vol_timer);
    }
    if (s_vol_timer) {
        tal_sw_timer_start(s_vol_timer, 300, TAL_TIMER_ONCE);
    }
#else
    (void)volume;
#endif
}
