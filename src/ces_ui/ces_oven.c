/**
 * @file ces_oven.c
 * @brief AI Oven page: a temperature dial, a cook-time stepper and the
 *        power switch, plus a one-second countdown while heating.
 */

#include "ces_oven.h"

#include <stdint.h>
#include <stdio.h>

#include "ces_i18n.h"
#include "ces_theme.h"
#include "ces_ui.h"
#include "tal_api.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define KV_OVEN         "ces_oven_v1"
#define OVEN_TEMP_MIN   50
#define OVEN_TEMP_MAX   250
#define OVEN_TEMP_STEP  10
#define OVEN_TEMP_DEF   180
#define OVEN_MIN_MIN    1
#define OVEN_MIN_MAX    90
#define OVEN_MIN_DEF    15
#define OVEN_TICK_MS    1000

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    bool on;
    bool done;
    int  temp;
    int  minutes;
    int  remaining_s;
} OVEN_STATE_T;

typedef struct {
    lv_obj_t *panel;
    lv_obj_t *title;
    lv_obj_t *power_lab;
    lv_obj_t *sw;
    lv_obj_t *time_lab;
    lv_obj_t *time_val;
    lv_obj_t *time_minus;
    lv_obj_t *time_plus;
    lv_obj_t *dial;
    lv_obj_t *temp_val;
    lv_obj_t *temp_cap;
    lv_obj_t *temp_minus;
    lv_obj_t *temp_plus;
    lv_obj_t *status;
    lv_timer_t *tick;
} OVEN_UI_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static OVEN_STATE_T s_ov;
static OVEN_UI_T    s_ou;
static bool         s_loaded;

/***********************************************************
***********************function define**********************
***********************************************************/
static void oven_load(void)
{
    uint8_t *val = NULL;
    size_t   len = 0;

    if (s_loaded) {
        return;
    }
    s_loaded = true;
    s_ov.temp    = OVEN_TEMP_DEF;
    s_ov.minutes = OVEN_MIN_DEF;

    if ((OPRT_OK == tal_kv_get(KV_OVEN, &val, &len)) && (val != NULL) && (len == 2)) {
        int temp = val[0];
        int mins = val[1];

        if ((temp >= OVEN_TEMP_MIN) && (temp <= OVEN_TEMP_MAX)) {
            s_ov.temp = temp;
        }
        if ((mins >= OVEN_MIN_MIN) && (mins <= OVEN_MIN_MAX)) {
            s_ov.minutes = mins;
        }
    }
    if (val != NULL) {
        tal_kv_free(val);
    }
}

static void oven_save(void)
{
    uint8_t buf[2];

    buf[0] = (uint8_t)s_ov.temp;
    buf[1] = (uint8_t)s_ov.minutes;
    tal_kv_set(KV_OVEN, buf, sizeof(buf));
}

static void oven_ui_apply(void);

static void oven_tick_cb(lv_timer_t *timer)
{
    (void)timer;
    if (!s_ov.on) {
        return;
    }
    if (s_ov.remaining_s > 0) {
        s_ov.remaining_s--;
    }
    if (s_ov.remaining_s <= 0) {
        s_ov.on        = false;
        s_ov.done      = true;
        s_ov.remaining_s = 0;
        ces_ui_toast(ces_str(CES_STR_OVEN_DONE));
    }
    oven_ui_apply();
}

/***********************************************************
*************************state api**************************
***********************************************************/
void ces_oven_apply(bool on, int temp_c, int minutes)
{
    oven_load();
    if ((temp_c >= OVEN_TEMP_MIN) && (temp_c <= OVEN_TEMP_MAX)) {
        s_ov.temp = temp_c;
    }
    if ((minutes >= OVEN_MIN_MIN) && (minutes <= OVEN_MIN_MAX)) {
        s_ov.minutes = minutes;
    }
    s_ov.done = false;
    if (on && !s_ov.on) {
        s_ov.remaining_s = s_ov.minutes * 60;
    }
    if (!on) {
        s_ov.remaining_s = 0;
    }
    s_ov.on = on;
    oven_save();
    oven_ui_apply();
}

void ces_oven_query(bool *on, int *temp_c, int *minutes, int *remaining_s)
{
    oven_load();
    if (on != NULL) {
        *on = s_ov.on;
    }
    if (temp_c != NULL) {
        *temp_c = s_ov.temp;
    }
    if (minutes != NULL) {
        *minutes = s_ov.minutes;
    }
    if (remaining_s != NULL) {
        *remaining_s = s_ov.remaining_s;
    }
}

/***********************************************************
**************************ui build**************************
***********************************************************/
static lv_obj_t *oven_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);

    lv_label_set_text(lab, "");
    lv_obj_set_style_text_font(lab, font, 0);
    lv_obj_set_style_text_color(lab, CES_C(color), 0);
    return lab;
}

static lv_obj_t *oven_round_btn(lv_obj_t *parent, lv_event_cb_t cb, const char *text, int32_t size,
                                int32_t x, int32_t y, const lv_font_t *font)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *lab;

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, size, size);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_SURFACE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);

    lab = oven_label(btn, font, CES_COLOR_INK);
    lv_label_set_text(lab, text);
    lv_obj_center(lab);
    return btn;
}

static void temp_minus_cb(lv_event_t *e)
{
    (void)e;
    if (s_ov.temp > OVEN_TEMP_MIN) {
        s_ov.temp -= OVEN_TEMP_STEP;
        if (s_ov.temp < OVEN_TEMP_MIN) {
            s_ov.temp = OVEN_TEMP_MIN;
        }
        oven_save();
        oven_ui_apply();
    }
}

static void temp_plus_cb(lv_event_t *e)
{
    (void)e;
    if (s_ov.temp < OVEN_TEMP_MAX) {
        s_ov.temp += OVEN_TEMP_STEP;
        if (s_ov.temp > OVEN_TEMP_MAX) {
            s_ov.temp = OVEN_TEMP_MAX;
        }
        oven_save();
        oven_ui_apply();
    }
}

static void time_minus_cb(lv_event_t *e)
{
    (void)e;
    if (s_ov.minutes > OVEN_MIN_MIN) {
        s_ov.minutes--;
        oven_save();
        oven_ui_apply();
    }
}

static void time_plus_cb(lv_event_t *e)
{
    (void)e;
    if (s_ov.minutes < OVEN_MIN_MAX) {
        s_ov.minutes++;
        oven_save();
        oven_ui_apply();
    }
}

static void power_cb(lv_event_t *e)
{
    bool on = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);

    if (on && !s_ov.on) {
        s_ov.remaining_s = s_ov.minutes * 60;
    }
    if (!on) {
        s_ov.remaining_s = 0;
    }
    s_ov.on   = on;
    s_ov.done = false;
    oven_ui_apply();
}

static void oven_ui_apply(void)
{
    char buf[64];

    if (s_ou.panel == NULL) {
        return;
    }

    lv_arc_set_value(s_ou.dial, s_ov.temp);
    snprintf(buf, sizeof(buf), "%d\u00B0C", s_ov.temp);
    lv_label_set_text(s_ou.temp_val, buf);

    snprintf(buf, sizeof(buf), "%d %s", s_ov.minutes, ces_str(CES_STR_OVEN_MIN));
    lv_label_set_text(s_ou.time_val, buf);

    lv_obj_set_style_arc_color(s_ou.dial,
                               CES_C(s_ov.on ? CES_COLOR_ACCENT : CES_COLOR_INK_FAINT),
                               LV_PART_INDICATOR);

    if (s_ov.on) {
        lv_obj_add_state(s_ou.sw, LV_STATE_CHECKED);
        snprintf(buf, sizeof(buf), "%s %d:%02d", ces_str(CES_STR_OVEN_HEATING),
                 s_ov.remaining_s / 60, s_ov.remaining_s % 60);
        lv_label_set_text(s_ou.status, buf);
        lv_obj_set_style_text_color(s_ou.status, CES_C(CES_COLOR_ACCENT_DEEP), 0);
    } else {
        lv_obj_remove_state(s_ou.sw, LV_STATE_CHECKED);
        lv_label_set_text(s_ou.status, ces_str(s_ov.done ? CES_STR_OVEN_DONE : CES_STR_OVEN_OFF));
        lv_obj_set_style_text_color(s_ou.status,
                                    CES_C(s_ov.done ? CES_COLOR_ACCENT_DEEP : CES_COLOR_INK_FAINT), 0);
    }
}

/***********************************************************
********************public ui functions*********************
***********************************************************/
void ces_oven_ui_create(lv_obj_t *parent)
{
    oven_load();

    s_ou.panel = parent;

    s_ou.title = oven_label(parent, ces_fonts->serif_30, CES_COLOR_INK);
    lv_obj_set_pos(s_ou.title, 88, 26);

    /* Dial: 270-degree sweep open at the bottom, value mapped over 50..250 C. */
    s_ou.dial = lv_arc_create(parent);
    lv_obj_set_size(s_ou.dial, 340, 340);
    lv_obj_set_pos(s_ou.dial, 160, 120);
    lv_arc_set_bg_angles(s_ou.dial, 135, 45);
    lv_arc_set_rotation(s_ou.dial, 0);
    lv_arc_set_range(s_ou.dial, OVEN_TEMP_MIN, OVEN_TEMP_MAX);
    lv_arc_set_value(s_ou.dial, s_ov.temp);
    lv_obj_remove_flag(s_ou.dial, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_ou.dial, 16, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_ou.dial, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(s_ou.dial, true, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_ou.dial, 16, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_ou.dial, CES_C(CES_COLOR_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_ou.dial, true, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_ou.dial, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s_ou.dial, 0, LV_PART_KNOB);

    s_ou.temp_val = oven_label(parent, ces_fonts->serif_42, CES_COLOR_INK);
    lv_obj_set_pos(s_ou.temp_val, 210, 236);
    lv_obj_set_width(s_ou.temp_val, 240);
    lv_obj_set_style_text_align(s_ou.temp_val, LV_TEXT_ALIGN_CENTER, 0);

    s_ou.temp_cap = oven_label(parent, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_ou.temp_cap, 210, 316);
    lv_obj_set_width(s_ou.temp_cap, 240);
    lv_obj_set_style_text_align(s_ou.temp_cap, LV_TEXT_ALIGN_CENTER, 0);

    s_ou.temp_minus = oven_round_btn(parent, temp_minus_cb, "-", 56, 84, 262,
                                     ces_fonts->sans_24);
    s_ou.temp_plus = oven_round_btn(parent, temp_plus_cb, "+", 56, 520, 262, ces_fonts->sans_24);

    /* Right column: power switch, cook time, live status. */
    s_ou.power_lab = oven_label(parent, ces_fonts->sans_20, CES_COLOR_INK);
    lv_obj_set_pos(s_ou.power_lab, 648, 144);

    s_ou.sw = lv_switch_create(parent);
    lv_obj_set_size(s_ou.sw, 64, 36);
    lv_obj_set_pos(s_ou.sw, 872, 138);
    lv_obj_set_style_bg_color(s_ou.sw, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_ou.sw, CES_C(CES_COLOR_ACCENT), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(s_ou.sw, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_ou.sw, CES_C(CES_COLOR_ON_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_ou.sw, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_add_event_cb(s_ou.sw, power_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_ou.time_lab = oven_label(parent, ces_fonts->sans_20, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_ou.time_lab, 648, 216);

    s_ou.time_minus = oven_round_btn(parent, time_minus_cb, "-", 44, 648, 254,
                                     ces_fonts->sans_20);
    s_ou.time_val = oven_label(parent, ces_fonts->serif_30, CES_COLOR_INK);
    lv_obj_set_pos(s_ou.time_val, 700, 252);
    lv_obj_set_width(s_ou.time_val, 140);
    lv_obj_set_style_text_align(s_ou.time_val, LV_TEXT_ALIGN_CENTER, 0);
    s_ou.time_plus = oven_round_btn(parent, time_plus_cb, "+", 44, 892, 254,
                                    ces_fonts->sans_20);

    s_ou.status = oven_label(parent, ces_fonts->sans_20, CES_COLOR_INK_FAINT);
    lv_obj_set_pos(s_ou.status, 648, 344);
    lv_obj_set_width(s_ou.status, 288);

    s_ou.tick = lv_timer_create(oven_tick_cb, OVEN_TICK_MS, NULL);

    ces_oven_ui_refresh();
}

void ces_oven_ui_refresh(void)
{
    if (s_ou.panel == NULL) {
        return;
    }
    lv_label_set_text(s_ou.title, ces_str(CES_STR_MENU_OVEN));
    lv_label_set_text(s_ou.power_lab, ces_str(CES_STR_OVEN_POWER));
    lv_label_set_text(s_ou.time_lab, ces_str(CES_STR_OVEN_TIME));
    lv_label_set_text(s_ou.temp_cap, ces_str(CES_STR_OVEN_TEMP));
    oven_ui_apply();
}
