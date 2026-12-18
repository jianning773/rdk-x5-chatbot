/**
 * @file ces_orb.c
 * @brief Particle orb widget: a ring of soft dots that reacts to voice activity.
 *
 * Everything is drawn with A8 sprites so the software renderer takes its
 * alpha-mask blend path: no per-frame colour conversion on the target.
 */

#include "ces_orb.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ces_theme.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define ORB_W           380
#define ORB_R_CORE      96
#define ORB_R_HALO      150
#define ORB_PARTICLES   84
#define ORB_DOT_KINDS   5
#define ORB_FRAME_MS    33

typedef enum {
    SPR_DOT = 0,
    SPR_CORE,
    SPR_HALO,
} SPR_PROFILE_E;

typedef struct {
    int32_t       r;
    uint8_t      *px;
    lv_image_dsc_t dsc;
} SPRITE_T;

typedef struct {
    float   ang0;
    float   base_r;
    float   spd;
    float   dir;
    float   k;
    float   phase;
    float   tw;
    uint8_t size;
    uint8_t base_opa;
} PART_T;

typedef struct {
    CES_ORB_STATE_E state;
    float           target;
    float           level;
    float           motion;
    float           t;
    float           hue;
    uint32_t        last_ms;
    bool            ready;
    SPRITE_T        dot[ORB_DOT_KINDS];
    SPRITE_T        core;
    SPRITE_T        halo;
    PART_T          part[ORB_PARTICLES];
} ORB_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static ORB_T s_orb;

static const int8_t s_dot_r[ORB_DOT_KINDS] = {3, 4, 6, 9, 13};

/***********************************************************
***********************function define**********************
***********************************************************/
static float ces_clampf(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint8_t sprite_alpha(SPR_PROFILE_E profile, float d)
{
    float a = 0.0f;

    if (d >= 1.0f) {
        return 0;
    }
    switch (profile) {
    case SPR_DOT:
        a = powf(1.0f - d, 1.6f);
        break;
    case SPR_CORE: {
        float rim  = d / 0.78f;
        float edge = 1.0f - ((d <= 0.78f) ? 0.0f : ((d - 0.78f) / 0.22f));
        a = edge * edge * (0.50f + 0.30f * (1.0f - rim * rim));
        break;
    }
    case SPR_HALO:
        a = 0.20f * powf(1.0f - d, 2.2f);
        break;
    default:
        break;
    }
    return (uint8_t)(255.0f * ces_clampf(a, 0.0f, 1.0f));
}

static void sprite_build(SPRITE_T *s, int32_t r, SPR_PROFILE_E profile)
{
    int32_t size = 2 * r + 1;
    int32_t x, y;

    s->r  = r;
    s->px = (uint8_t *)malloc((size_t)size * size);
    if (s->px == NULL) {
        return;
    }
    for (y = 0; y < size; y++) {
        for (x = 0; x < size; x++) {
            float dx = (float)(x - r) / (float)r;
            float dy = (float)(y - r) / (float)r;
            s->px[y * size + x] = sprite_alpha(profile, sqrtf(dx * dx + dy * dy));
        }
    }

    s->dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
    s->dsc.header.cf     = LV_COLOR_FORMAT_A8;
    s->dsc.header.flags  = 0;
    s->dsc.header.w      = size;
    s->dsc.header.h      = size;
    s->dsc.header.stride = size;
    s->dsc.data_size     = size * size;
    s->dsc.data          = s->px;
}

static void sprites_build(void)
{
    ORB_T *o = &s_orb;
    uint32_t seed = 0x9E3779B9u;
    int32_t i;

    for (i = 0; i < ORB_DOT_KINDS; i++) {
        sprite_build(&o->dot[i], s_dot_r[i], SPR_DOT);
    }
    sprite_build(&o->core, ORB_R_CORE, SPR_CORE);
    sprite_build(&o->halo, ORB_R_HALO, SPR_HALO);

    for (i = 0; i < ORB_PARTICLES; i++) {
        PART_T *p = &o->part[i];
        float u0, u1, u2, u3;

        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        u0 = (float)(seed & 0xFFFF) / 65535.0f;
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        u1 = (float)(seed & 0xFFFF) / 65535.0f;
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        u2 = (float)(seed & 0xFFFF) / 65535.0f;
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        u3 = (float)(seed & 0xFFFF) / 65535.0f;

        p->ang0     = u0 * 6.2831853f;
        p->base_r   = 0.40f + 0.60f * powf(u1, 0.6f);
        p->spd      = 0.08f + 0.38f * u2;
        p->dir      = (u3 < 0.5f) ? 1.0f : -1.0f;
        p->k        = 0.15f + 0.42f * u0;
        p->phase    = u1 * 6.2831853f;
        p->tw       = 0.6f + 1.3f * u2;
        p->size     = (uint8_t)(u3 * ORB_DOT_KINDS);
        p->base_opa = (uint8_t)(90.0f + 115.0f * u0);
        if (p->size >= ORB_DOT_KINDS) {
            p->size = ORB_DOT_KINDS - 1;
        }
    }
    o->ready = true;
}

static void draw_sprite(lv_layer_t *layer, const SPRITE_T *s, int32_t cx, int32_t cy, lv_color_t color,
                        lv_opa_t opa)
{
    lv_draw_image_dsc_t dsc;
    lv_area_t           area;

    if ((s->px == NULL) || (opa < LV_OPA_MIN)) {
        return;
    }
    lv_draw_image_dsc_init(&dsc);
    dsc.src         = &s->dsc;
    dsc.recolor     = color;
    dsc.recolor_opa = LV_OPA_COVER;
    dsc.opa         = opa;

    area.x1 = cx - s->r;
    area.y1 = cy - s->r;
    area.x2 = cx + s->r;
    area.y2 = cy + s->r;
    lv_draw_image(layer, &dsc, &area);
}

static void draw_ring(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t radius, int32_t width, lv_color_t color,
                      lv_opa_t opa)
{
    lv_draw_arc_dsc_t dsc;

    lv_draw_arc_dsc_init(&dsc);
    dsc.color       = color;
    dsc.width       = width;
    dsc.opa         = opa;
    dsc.center.x    = cx;
    dsc.center.y    = cy;
    dsc.radius      = radius;
    dsc.start_angle = 0;
    dsc.end_angle   = 360;
    lv_draw_arc(layer, &dsc);
}

static void orb_draw_cb(lv_event_t *e)
{
    lv_obj_t   *obj   = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    ORB_T      *o     = &s_orb;
    lv_area_t   coords;
    int32_t     cx, cy, i;
    float       level = o->level;
    bool        engaged;
    float       motion, speed, mix, sweep;
    lv_color_t  accent;
    lv_color_t  accent2;
    lv_color_t  idle   = CES_C(CES_COLOR_ORB_IDLE);
    uint16_t    hue    = (uint16_t)o->hue;

    /* Hue drifts continuously; per-element offsets give an iridescent blend. */
    /* lv_color_hsv_to_rgb() takes s/v as percent (0..100), not 0..255. */
    accent  = lv_color_hsv_to_rgb(hue, 55, 84);
    accent2 = lv_color_hsv_to_rgb((uint16_t)((hue + 26) % 360), 55, 84);

    if (!o->ready) {
        sprites_build();
    }
    lv_obj_get_coords(obj, &coords);
    cx = (coords.x1 + coords.x2) / 2;
    cy = (coords.y1 + coords.y2) / 2;

    engaged = (o->state != CES_ORB_IDLE);
    motion  = o->motion;
    switch (o->state) {
    case CES_ORB_LISTEN: speed = 1.7f; break;
    case CES_ORB_THINK:  speed = 2.6f; break;
    case CES_ORB_SPEAK:  speed = 1.9f; break;
    default:             speed = 1.0f; break;
    }
    mix   = engaged ? (0.50f + 0.50f * level) : 0.20f;
    sweep = o->t * 2.2f;

    /* Soft glow and the paper-coloured core. */
    draw_sprite(layer, &o->halo, cx, cy, accent, (uint8_t)(40.0f + 150.0f * level * (engaged ? 1.0f : 0.45f)));
    draw_sprite(layer, &o->core, cx, cy,
                lv_color_mix(accent, lv_color_white(),
                             (uint8_t)(255.0f * (engaged ? (0.08f + 0.30f * level) : 0.0f))),
                LV_OPA_COVER);

    /* Ring just outside the core. */
    draw_ring(layer, cx, cy, (int32_t)(ORB_R_CORE + 8 + 10.0f * level), engaged ? 2 : 1,
              engaged ? accent2 : CES_C(CES_COLOR_INK_FAINT), (uint8_t)(engaged ? (90.0f + 120.0f * level) : 110.0f));

    if (o->state == CES_ORB_SPEAK) {
        float ripple = fmodf(o->t * 0.75f, 1.0f);
        draw_ring(layer, cx, cy, (int32_t)(ORB_R_CORE + 8 + 48.0f * ripple), 2, accent2,
                  (uint8_t)(140.0f * (1.0f - ripple) * (0.3f + 0.7f * level)));
    }

    for (i = 0; i < ORB_PARTICLES; i++) {
        PART_T *p     = &o->part[i];
        float   ang   = p->ang0 + o->t * p->spd * p->dir * ((0.35f + 0.65f * motion) * speed);
        float   wob   = sinf(o->t * (1.6f + p->tw) + p->phase);
        float   boost = (o->state == CES_ORB_THINK)
                            ? powf(0.5f + 0.5f * cosf(ang - sweep), 10.0f) * motion
                            : 0.0f;
        float   r     = ORB_R_CORE * (p->base_r + level * p->k * (0.7f + 0.6f * wob) * motion) + 16.0f * boost;
        float   tw    = 0.55f + 0.45f * sinf(o->t * p->tw * 2.0f + p->phase);
        float   opa   = p->base_opa * tw * (0.55f + 0.45f * level) + 170.0f * boost;

        draw_sprite(layer, &o->dot[p->size], (int32_t)(cx + r * cosf(ang)), (int32_t)(cy + r * sinf(ang)),
                    lv_color_mix(accent, idle, (uint8_t)(255.0f * ces_clampf(mix + 0.6f * boost, 0.0f, 1.0f))),
                    (uint8_t)ces_clampf(opa, 0.0f, 255.0f));
    }
}

static void orb_timer_cb(lv_timer_t *timer)
{
    lv_obj_t *obj = (lv_obj_t *)timer->user_data;
    ORB_T    *o   = &s_orb;
    uint32_t  now = lv_tick_get();
    float     dt  = (float)(now - o->last_ms) / 1000.0f;
    float     target = o->target;

    if (dt > 0.1f) {
        dt = 0.1f;
    }
    o->last_ms = now;
    o->t += dt;
    o->hue += dt * (10.0f + 30.0f * o->level);
    if (o->hue >= 360.0f) {
        o->hue -= 360.0f;
    }

    if (o->state == CES_ORB_IDLE) {
        target = 0.10f + 0.05f * sinf(o->t * 1.4f);
    }
    if (target > o->level) {
        o->level += (target - o->level) * ces_clampf(dt * 22.0f, 0.0f, 1.0f);
    } else {
        o->level += (target - o->level) * ces_clampf(dt * 6.0f, 0.0f, 1.0f);
    }

    lv_obj_invalidate(obj);
}

/***********************************************************
********************public function*************************
***********************************************************/
lv_obj_t *ces_orb_create(lv_obj_t *parent)
{
    lv_obj_t *obj;

    memset(&s_orb, 0, sizeof(s_orb));
    s_orb.motion  = 1.0f;
    s_orb.level   = 0.10f;
    s_orb.hue     = 15.0f; /* terracotta start, then drift */
    s_orb.last_ms = lv_tick_get();

    obj = lv_obj_create(parent);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(obj, ORB_W, ORB_W);
    lv_obj_set_pos(obj, CES_ORB_CX - ORB_W / 2, CES_ORB_CY - ORB_W / 2);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);

    lv_obj_add_event_cb(obj, orb_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_timer_create(orb_timer_cb, ORB_FRAME_MS, obj);

    return obj;
}

void ces_orb_set_state(lv_obj_t *orb, CES_ORB_STATE_E state)
{
    (void)orb;
    s_orb.state = state;
}

void ces_orb_set_level(float level)
{
    s_orb.target = ces_clampf(level, 0.0f, 1.0f);
}

void ces_orb_set_motion(lv_obj_t *orb, float motion)
{
    (void)orb;
    s_orb.motion = ces_clampf(motion, 0.15f, 1.0f);
}

float ces_orb_hue(void)
{
    return s_orb.hue;
}
