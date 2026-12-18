/**
 * @file ces_attract.c
 * @brief Attract-mode marketing screen: a mostly static pitch page with slow,
 *        high-quality motion. A tap anywhere, or the AI leaving idle, dismisses it.
 *
 * The live orb is a singleton widget, so instead of creating a second one the
 * screen borrows it for the stage and hands it back on dismissal.
 */
#include "ces_attract.h"

#include <stdbool.h>

#include "ces_bright.h"
#include "ces_logos.h"
#include "ces_theme.h"
#include "tal_api.h"

#ifndef LVGL_PC_SIMULATOR
#include "ai_manage_mode.h"
#endif

/***********************************************************
************************macro define************************
***********************************************************/
#define ATTRACT_TICK_MS 200
#define ATTRACT_IDLE_DEF_SEC 30
#define ATTRACT_IDLE_MIN_SEC 15
#define ATTRACT_IDLE_MAX_SEC 60

#define KV_ATTRACT_SEC "ces_attract_s"

#define AX 792 /* stage centre on the right half */
#define AY 268
#define TX 88 /* text column left edge */

/***********************************************************
***********************variable define**********************
***********************************************************/
static lv_obj_t *s_overlay;
static lv_obj_t *s_orb;
static lv_obj_t *s_orbit_a;
static lv_obj_t *s_orbit_b;
static lv_obj_t *s_bar;
static lv_obj_t *s_cta;
static lv_obj_t *s_intro[9];
static uint16_t s_intro_n;

static int32_t  s_home_x;
static int32_t  s_home_y;
static int32_t  s_home_idx;
static bool     s_vis;
static bool     s_first;
static uint32_t s_last_active;
static int      s_idle_sec = ATTRACT_IDLE_DEF_SEC;
static bool     s_cfg_loaded;

static const char *const s_agents[3] = {
    "Personal Agent",
    "Todo Agent",
    "Smart Oven Agent",
};

/***********************************************************
***********************function define**********************
***********************************************************/
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void anim_dy_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_y((lv_obj_t *)var, v, 0);
}

static void anim_w_cb(void *var, int32_t v)
{
    lv_obj_set_width((lv_obj_t *)var, v);
}

static void anim_border_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_border_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void anim_rot_cb(void *var, int32_t v)
{
    lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0);
}

static lv_obj_t *deco(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    return o;
}

static lv_obj_t *dot(lv_obj_t *parent, int32_t d, uint32_t color, lv_opa_t opa, int32_t x, int32_t y)
{
    lv_obj_t *o = deco(parent);
    lv_obj_set_size(o, d, d);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, opa, 0);
    return o;
}

static lv_obj_t *ring(lv_obj_t *parent, int32_t d, uint32_t color, lv_opa_t opa)
{
    lv_obj_t *o = deco(parent);
    lv_obj_set_size(o, d, d);
    lv_obj_set_pos(o, AX - d / 2, AY - d / 2);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_border_opa(o, opa, 0);
    return o;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static void intro_add(lv_obj_t *o)
{
    if (s_intro_n < (sizeof(s_intro) / sizeof(s_intro[0]))) {
        s_intro[s_intro_n++] = o;
    }
}

static void slide_in(lv_obj_t *o, uint32_t delay)
{
    lv_anim_t a;

    lv_anim_delete(o, anim_opa_cb);
    lv_anim_delete(o, anim_dy_cb);

    lv_obj_set_style_opa(o, LV_OPA_TRANSP, 0);
    lv_obj_set_style_translate_y(o, 16, 0);

    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_duration(&a, 480);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, anim_opa_cb);
    lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_start(&a);

    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_delay(&a, delay);
    lv_anim_set_duration(&a, 480);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_exec_cb(&a, anim_dy_cb);
    lv_anim_set_values(&a, 16, 0);
    lv_anim_start(&a);
}

static void spin(lv_obj_t *o, int32_t from, int32_t to, uint32_t ms)
{
    lv_anim_t a;

    lv_anim_delete(o, anim_rot_cb);

    lv_anim_init(&a);
    lv_anim_set_var(&a, o);
    lv_anim_set_exec_cb(&a, anim_rot_cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
}

static void attract_show(void);
static void attract_dismiss(void);

/* Any tap on the page should dismiss it, but clickable children (labels,
 * images, the orb) would swallow the press. Let every descendant's events
 * bubble up so the overlay's PRESSED handler always fires. */
static void bubble_events(lv_obj_t *o)
{
    uint32_t cnt = lv_obj_get_child_count(o);

    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
    for (uint32_t i = 0; i < cnt; i++) {
        bubble_events(lv_obj_get_child(o, i));
    }
}

/* Tap anywhere: dismiss on press, so light drags count too. Bubbled child
 * events (labels, images, orb) land in the same handler. */
static void overlay_pressed_cb(lv_event_t *e)
{
    (void)e;
    attract_dismiss();
}

static void pulse_start(void)
{
    lv_anim_t a;

    lv_anim_delete(s_cta, anim_border_opa_cb);

    lv_anim_init(&a);
    lv_anim_set_var(&a, s_cta);
    lv_anim_set_exec_cb(&a, anim_border_opa_cb);
    lv_anim_set_values(&a, LV_OPA_COVER, 150);
    lv_anim_set_duration(&a, 1500);
    lv_anim_set_delay(&a, 900);
    lv_anim_set_playback_duration(&a, 1500);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void build(lv_obj_t *orb)
{
    lv_obj_t *frame;
    lv_obj_t *tick;

    s_orb = orb;
    if (orb != NULL) {
        s_home_x   = lv_obj_get_x(orb);
        s_home_y   = lv_obj_get_y(orb);
        s_home_idx = lv_obj_get_index(orb);
    }

    s_overlay = lv_obj_create(lv_layer_top());
    lv_obj_set_size(s_overlay, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_overlay, 0, 0);
    lv_obj_remove_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(s_overlay, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_overlay, 0, 0);
    lv_obj_set_style_radius(s_overlay, 0, 0);
    lv_obj_set_style_pad_all(s_overlay, 0, 0);
    lv_obj_add_event_cb(s_overlay, overlay_pressed_cb, LV_EVENT_PRESSED, NULL);

    /* hairline mat */
    frame = deco(s_overlay);
    lv_obj_set_pos(frame, 20, 20);
    lv_obj_set_size(frame, CES_SCREEN_W - 40, CES_SCREEN_H - 40);
    lv_obj_set_style_radius(frame, 24, 0);
    lv_obj_set_style_border_width(frame, 1, 0);
    lv_obj_set_style_border_color(frame, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_border_opa(frame, LV_OPA_90, 0);

    /* stage: soft glow, concentric rings, slow orbit dots */
    dot(s_overlay, 300, CES_COLOR_ACCENT, 24, AX - 150, AY - 150);
    dot(s_overlay, 380, CES_COLOR_ACCENT, 14, AX - 190, AY - 190);
    dot(s_overlay, 470, CES_COLOR_ACCENT, 8, AX - 235, AY - 235);
    ring(s_overlay, 396, CES_COLOR_LINE, LV_OPA_80);
    ring(s_overlay, 462, CES_COLOR_ACCENT, 72);

    s_orbit_a = deco(s_overlay);
    lv_obj_set_size(s_orbit_a, 480, 480);
    lv_obj_set_pos(s_orbit_a, AX - 240, AY - 240);
    lv_obj_set_style_transform_pivot_x(s_orbit_a, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(s_orbit_a, lv_pct(50), 0);
    dot(s_orbit_a, 8, CES_COLOR_ACCENT, LV_OPA_COVER, 236, 4);
    dot(s_orbit_a, 5, CES_COLOR_INK_FAINT, 100, 237, 471);

    s_orbit_b = deco(s_overlay);
    lv_obj_set_size(s_orbit_b, 400, 400);
    lv_obj_set_pos(s_orbit_b, AX - 200, AY - 200);
    lv_obj_set_style_transform_pivot_x(s_orbit_b, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(s_orbit_b, lv_pct(50), 0);
    dot(s_orbit_b, 5, CES_COLOR_ACCENT_DEEP, 90, 394, 197);

    /* eyebrow */
    tick = deco(s_overlay);
    lv_obj_set_pos(tick, TX, 112);
    lv_obj_set_size(tick, 4, 20);
    lv_obj_set_style_radius(tick, 2, 0);
    lv_obj_set_style_bg_color(tick, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(tick, LV_OPA_COVER, 0);

    {
        lv_obj_t *eyebrow = mk_label(s_overlay, ces_fonts->sans_16, CES_COLOR_INK_SOFT, "TUYA / TUYAOPEN");
        lv_obj_set_pos(eyebrow, TX + 18, 108);
        lv_obj_set_style_text_letter_space(eyebrow, 3, 0);
        intro_add(eyebrow);
    }

    {
        lv_obj_t *h1 = mk_label(s_overlay, ces_fonts->serif_42, CES_COLOR_INK, "Build your Own");
        lv_obj_set_pos(h1, TX, 146);
        intro_add(h1);

        lv_obj_t *h2 = mk_label(s_overlay, ces_fonts->serif_42, CES_COLOR_ACCENT, "Agentic AI Hardware");
        lv_obj_set_pos(h2, TX, 204);
        intro_add(h2);
    }

    s_bar = deco(s_overlay);
    lv_obj_set_pos(s_bar, TX, 276);
    lv_obj_set_size(s_bar, 56, 3);
    lv_obj_set_style_radius(s_bar, 2, 0);
    lv_obj_set_style_bg_color(s_bar, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, 0);
    intro_add(s_bar);

    {
        lv_obj_t *sec = mk_label(s_overlay, ces_fonts->sans_16, CES_COLOR_INK_FAINT,
                                 "EXPLORE AGENTIC HARDWARES");
        lv_obj_set_pos(sec, TX, 304);
        lv_obj_set_style_text_letter_space(sec, 3, 0);
        intro_add(sec);
    }

    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = deco(s_overlay);
        lv_obj_set_pos(row, TX, 334 + i * 48);
        lv_obj_set_size(row, 520, 36);
        dot(row, 6, CES_COLOR_ACCENT, LV_OPA_COVER, 2, 15);
        lv_obj_t *lab = mk_label(row, ces_fonts->sans_20, CES_COLOR_INK, s_agents[i]);
        lv_obj_set_pos(lab, 20, 0);
        intro_add(row);
    }

    s_cta = deco(s_overlay);
    lv_obj_set_pos(s_cta, TX, 482);
    lv_obj_set_size(s_cta, 240, 56);
    lv_obj_set_style_radius(s_cta, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(s_cta, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(s_cta, 32, 0);
    lv_obj_set_style_border_width(s_cta, 2, 0);
    lv_obj_set_style_border_color(s_cta, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_border_opa(s_cta, LV_OPA_COVER, 0);
    {
        lv_obj_t *lab = mk_label(s_cta, ces_fonts->sans_20, CES_COLOR_ACCENT, "Tap to Start");
        lv_obj_center(lab);
    }
    intro_add(s_cta);

    {
        lv_obj_t *hint = mk_label(s_overlay, ces_fonts->sans_16, CES_COLOR_INK_FAINT, "Hold the red button to talk");
        lv_obj_set_pos(hint, TX, 552);
        intro_add(hint);
    }

    /* partner lockup, bottom-right of the mat; static so branding stays steady */
    {
        lv_obj_t *img = lv_image_create(s_overlay);
        lv_image_set_src(img, &ces_logo_tuyaopen);
        lv_obj_set_pos(img, 820, 520);

        img = lv_image_create(s_overlay);
        lv_image_set_src(img, &ces_logo_tuya);
        lv_obj_set_pos(img, 944, 526);
    }

    bubble_events(s_overlay);
    if (orb != NULL) {
        lv_obj_add_flag(orb, LV_OBJ_FLAG_EVENT_BUBBLE);
    }

    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
}

static void attract_show(void)
{
    lv_anim_t a;

    if ((s_overlay == NULL) || s_vis) {
        return;
    }
    s_vis = true;

    lv_obj_move_to_index(s_overlay, -1);
    ces_bright_raise_overlay();

    if (s_orb != NULL) {
        lv_obj_set_parent(s_orb, s_overlay);
        lv_obj_set_pos(s_orb, AX - lv_obj_get_width(s_orb) / 2, AY - lv_obj_get_height(s_orb) / 2);
    }

    lv_obj_remove_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);
    lv_anim_delete(s_overlay, anim_opa_cb);
    lv_obj_set_style_opa(s_overlay, LV_OPA_TRANSP, 0);
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_overlay);
    lv_anim_set_exec_cb(&a, anim_opa_cb);
    lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&a, 260);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    for (uint16_t i = 0; i < s_intro_n; i++) {
        slide_in(s_intro[i], 120 + (uint32_t)i * 70);
    }

    lv_anim_delete(s_bar, anim_w_cb);
    lv_obj_set_width(s_bar, 0);
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_bar);
    lv_anim_set_exec_cb(&a, anim_w_cb);
    lv_anim_set_values(&a, 0, 56);
    lv_anim_set_duration(&a, 520);
    lv_anim_set_delay(&a, 380);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);

    pulse_start();
    spin(s_orbit_a, 0, 3600, 80000);
    spin(s_orbit_b, 3600, 0, 56000);
}

static void fade_out_done(lv_anim_t *a)
{
    (void)a;

    lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_HIDDEN);

    if (s_orb != NULL) {
        uint32_t cnt;

        lv_obj_set_parent(s_orb, lv_screen_active());
        lv_obj_set_pos(s_orb, s_home_x, s_home_y);
        cnt = lv_obj_get_child_count(lv_screen_active());
        if ((s_home_idx >= 0) && ((uint32_t)s_home_idx < cnt)) {
            lv_obj_move_to_index(s_orb, s_home_idx);
        }
    }
}

static void attract_dismiss(void)
{
    lv_anim_t a;

    if (!s_vis) {
        return;
    }
    s_vis = false;

    lv_anim_delete(s_cta, anim_border_opa_cb);
    lv_anim_delete(s_orbit_a, anim_rot_cb);
    lv_anim_delete(s_orbit_b, anim_rot_cb);

    lv_anim_delete(s_overlay, anim_opa_cb);
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_overlay);
    lv_anim_set_exec_cb(&a, anim_opa_cb);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_duration(&a, 180);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, fade_out_done);
    lv_anim_start(&a);
}

static void cfg_load(void)
{
    uint8_t *val = NULL;
    size_t   len = 0;

    if (s_cfg_loaded) {
        return;
    }
    s_cfg_loaded = true;

    if ((OPRT_OK == tal_kv_get(KV_ATTRACT_SEC, &val, &len)) && (val != NULL) && (len == 1)) {
        int sec = val[0];

        /* 0 = kiosk screensaver disabled. */
        if ((sec == 0) || ((sec >= ATTRACT_IDLE_MIN_SEC) && (sec <= ATTRACT_IDLE_MAX_SEC))) {
            s_idle_sec = sec;
        }
    }
    if (val != NULL) {
        tal_kv_free(val);
    }
}

static void attract_tick(lv_timer_t *t)
{
    bool     busy = false;
    uint32_t now;

    (void)t;

#ifndef LVGL_PC_SIMULATOR
    busy = (ai_mode_get_state() != AI_MODE_STATE_IDLE);
#endif

    now = lv_tick_get();

    if (busy) {
        s_last_active = now;
    }

    if (s_vis) {
        if (busy) {
            attract_dismiss();
        }
        return;
    }

    if (busy) {
        return;
    }

    if (s_first) {
        s_first = false;
        if (s_idle_sec > 0) {
            attract_show();
        }
        return;
    }

    if ((s_idle_sec > 0) &&
        (lv_display_get_inactive_time(NULL) >= (uint32_t)s_idle_sec * 1000U) &&
        ((now - s_last_active) >= (uint32_t)s_idle_sec * 1000U)) {
        attract_show();
    }
}

/***********************************************************
***********************public function**********************
***********************************************************/
void ces_attract_init(lv_obj_t *orb)
{
    if (s_overlay != NULL) {
        return;
    }

    cfg_load();
    build(orb);

    s_last_active = lv_tick_get() - (uint32_t)s_idle_sec * 1000U;
    s_first       = true;

    lv_timer_create(attract_tick, ATTRACT_TICK_MS, NULL);
}

void ces_attract_set_idle_sec(int sec)
{
    uint8_t v;

    /* 0 disables the screensaver; otherwise clamp to the supported range. */
    if (sec != 0) {
        if (sec < ATTRACT_IDLE_MIN_SEC) {
            sec = ATTRACT_IDLE_MIN_SEC;
        }
        if (sec > ATTRACT_IDLE_MAX_SEC) {
            sec = ATTRACT_IDLE_MAX_SEC;
        }
    }

    cfg_load();
    if (sec != s_idle_sec) {
        s_idle_sec = sec;
        if ((sec == 0) && s_vis) {
            attract_dismiss();
        }
        v = (uint8_t)sec;
        tal_kv_set(KV_ATTRACT_SEC, &v, sizeof(v));
    }
}

int ces_attract_get_idle_sec(void)
{
    cfg_load();
    return s_idle_sec;
}
