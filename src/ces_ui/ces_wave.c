/**
 * @file ces_wave.c
 * @brief Layered ribbon ripples radiating outward from the orb.
 *        Four nested sines in the warm paper palette travel outward from
 *        the centre; the live audio level swells the fan (fast attack,
 *        slow release) and quickens the travel. The centre quarter stays
 *        a single calm line, ripples live on the sides.
 */

#include "ces_wave.h"

#include <math.h>
#include <stdint.h>

#include "ces_theme.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define WAVE_Y        176
#define WAVE_H        120
#define WAVE_CY       (WAVE_H / 2)
#define WAVE_STEP     12
#define WAVE_FRAME_MS 40

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    float    cycles;    /* sine cycles from centre to edge */
    float    speed;     /* travel speed, cycles per second */
    float    phase;     /* accumulated travel phase */
    float    lag;       /* echo lag behind the master wave, radians */
    float    base_amp;  /* idle amplitude, px */
    float    gain;      /* level -> extra amplitude, px */
    float    amp;       /* smoothed extra amplitude */
    float    attack;    /* level-up response rate, 1/s */
    float    release;   /* level-down response rate, 1/s */
    int32_t  width;
    lv_opa_t opa;
    uint32_t color;
} WAVE_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static lv_obj_t *s_wave;
static float     s_target;
static uint32_t  s_last_ms;

/* Back to front. All layers share one cycle count and one travel speed and
 * differ only by a constant phase lag, so the ribbons stay parallel: they
 * echo without drifting into each other (crossing layers read as dizzy). */
static WAVE_T s_waves[] = {
    {3.14f, 0.46f, 0.9f, 0.34f, 3.0f, 50.0f, 0.0f,  7.0f, 2.6f, 3,  95, 0xE7B4A2},
    {3.14f, 0.46f, 2.1f, 0.22f, 2.4f, 42.0f, 0.0f,  8.0f, 3.0f, 3, 135, 0xDF9A7E},
    {3.14f, 0.46f, 4.0f, 0.11f, 1.8f, 34.0f, 0.0f,  9.0f, 3.4f, 4, 185, CES_COLOR_ACCENT_DEEP},
    {3.14f, 0.46f, 5.2f, 0.00f, 1.2f, 28.0f, 0.0f, 10.0f, 3.8f, 5, 240, CES_COLOR_ACCENT},
};

/***********************************************************
***********************function define**********************
***********************************************************/
/* Flat inside the centre quarter, smoothstep out to full swing. */
static float side_env(int32_t dx, int32_t w_px)
{
    int32_t flat    = w_px / 8;
    int32_t feather = w_px / 11;
    int32_t d       = dx - flat;
    float   t;

    if (d <= 0) {
        return 0.0f;
    }
    if (d >= feather) {
        return 1.0f;
    }
    t = (float)d / (float)feather;
    return t * t * (3.0f - 2.0f * t);
}

static void wave_draw_cb(lv_event_t *e)
{
    lv_obj_t   *obj   = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t   a;
    int32_t     w_px;
    int32_t     cx;

    lv_obj_get_coords(obj, &a);
    w_px = lv_area_get_width(&a);
    cx   = w_px / 2;

    for (int i = 0; i < (int)(sizeof(s_waves) / sizeof(s_waves[0])); i++) {
        WAVE_T           *w = &s_waves[i];
        lv_draw_line_dsc_t d;
        float             k     = 6.2831853f * w->cycles / (float)cx;
        float             ph    = w->phase * 6.2831853f + w->lag;
        /* One shared swell phase for every layer keeps the nesting rigid. */
        float             swell = (w->base_amp + w->amp) *
                                  (1.0f + 0.05f * sinf(s_waves[0].phase * 3.1f));
        float             cap   = (float)(WAVE_CY - (w->width + 1) / 2 - 2);
        int32_t           prev_x, prev_y;

        /* Keep the full swing inside the 120px band: stroke half-width and
         * a 2px margin must fit, or the peaks would clip flat. */
        if (swell > cap) {
            swell = cap;
        }

        lv_draw_line_dsc_init(&d);
        d.color       = lv_color_hex(w->color);
        d.width       = w->width;
        d.opa         = w->opa;
        d.round_start = 1;
        d.round_end   = 1;

        prev_x = 0;
        prev_y = a.y1 + WAVE_CY + (int32_t)(swell * side_env(cx, w_px) * sinf(k * (float)cx - ph));
        for (int32_t x = WAVE_STEP;; x += WAVE_STEP) {
            int32_t xc = (x > w_px) ? w_px : x;
            int32_t dx = (xc > cx) ? (xc - cx) : (cx - xc);
            int32_t yc = a.y1 + WAVE_CY + (int32_t)(swell * side_env(dx, w_px) * sinf(k * (float)dx - ph));

            d.p1.x = a.x1 + prev_x;
            d.p1.y = prev_y;
            d.p2.x = a.x1 + xc;
            d.p2.y = yc;
            lv_draw_line(layer, &d);
            if (xc >= w_px) {
                break;
            }
            prev_x = xc;
            prev_y = yc;
        }
    }
}

static void wave_timer_cb(lv_timer_t *timer)
{
    uint32_t now = lv_tick_get();
    float    dt  = (float)(now - s_last_ms) / 1000.0f;

    (void)timer;
    if (dt > 0.1f) {
        dt = 0.1f;
    }
    s_last_ms = now;

    for (int i = 0; i < (int)(sizeof(s_waves) / sizeof(s_waves[0])); i++) {
        WAVE_T *w    = &s_waves[i];
        float   want = s_target * w->gain;
        float   rate = (want > w->amp) ? w->attack : w->release;
        float   k    = dt * rate;

        if (k > 1.0f) {
            k = 1.0f;
        }
        /* Speech also makes the ripples travel faster. */
        w->phase += dt * w->speed * (1.0f + 1.1f * s_target);
        w->amp += (want - w->amp) * k;
    }
    lv_obj_invalidate(s_wave);
}

/***********************************************************
**********************public function***********************
***********************************************************/
void ces_wave_init(lv_obj_t *parent)
{
    s_wave = lv_obj_create(parent);
    lv_obj_remove_flag(s_wave, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(s_wave, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(s_wave, 0, WAVE_Y);
    lv_obj_set_size(s_wave, CES_SCREEN_W, WAVE_H);
    lv_obj_set_style_bg_opa(s_wave, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_wave, 0, 0);
    lv_obj_set_style_pad_all(s_wave, 0, 0);
    lv_obj_set_style_radius(s_wave, 0, 0);
    lv_obj_add_event_cb(s_wave, wave_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_last_ms = lv_tick_get();
    lv_timer_create(wave_timer_cb, WAVE_FRAME_MS, NULL);
}

void ces_wave_set_level(float level)
{
    if (level < 0.0f) {
        level = 0.0f;
    } else if (level > 1.0f) {
        level = 1.0f;
    }
    s_target = level;
}
