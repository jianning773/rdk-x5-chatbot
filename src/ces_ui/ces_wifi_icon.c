/**
 * @file ces_wifi_icon.c
 * @brief Three arcs and a dot, drawn directly: the UI fonts carry no Wi-Fi glyph.
 *
 * Draw-arc angles in this LVGL fork follow the arc widget: 0 deg at 3 o'clock,
 * clockwise, so the classic top fan spans 225..315.
 */
#include "ces_wifi_icon.h"

#include <stdint.h>

#include "ces_theme.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define ICON_W 30
#define ICON_H 26

/***********************************************************
***********************function define**********************
***********************************************************/
static void pulse_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void wifi_draw_cb(lv_event_t *e)
{
    static const uint16_t radii[3] = {7, 12, 17};
    lv_obj_t                    *obj   = lv_event_get_target(e);
    lv_layer_t                  *layer = lv_event_get_layer(e);
    lv_area_t                    a;
    int32_t                      cx, cy;
    lv_color_t                   col;
    CES_WIFI_ICON_STATE_E        st = (CES_WIFI_ICON_STATE_E)(intptr_t)lv_obj_get_user_data(obj);
    lv_draw_rect_dsc_t           rd;
    lv_draw_arc_dsc_t            ad;
    lv_area_t                    da;
    int                          i;

    lv_obj_get_coords(obj, &a);
    cx = (a.x1 + a.x2) / 2;
    cy = a.y2 - 5;

    col = (st == CES_WIFI_ICON_CONNECT) ? CES_C(CES_COLOR_INK_SOFT)
        : (st == CES_WIFI_ICON_PENDING) ? CES_C(CES_COLOR_ACCENT)
        : CES_C(CES_COLOR_INK_FAINT);

    lv_draw_rect_dsc_init(&rd);
    rd.radius = LV_RADIUS_CIRCLE;
    rd.bg_color = col;
    rd.bg_opa = LV_OPA_COVER;
    da.x1 = cx - 2;
    da.y1 = cy - 2;
    da.x2 = cx + 2;
    da.y2 = cy + 2;
    lv_draw_rect(layer, &rd, &da);

    lv_draw_arc_dsc_init(&ad);
    ad.color = col;
    ad.opa = LV_OPA_COVER;
    ad.width = 2;
    ad.center.x = cx;
    ad.center.y = cy;
    ad.start_angle = 225;
    ad.end_angle = 315;
    ad.rounded = 1;
    for (i = 0; i < 3; i++) {
        ad.radius = radii[i];
        lv_draw_arc(layer, &ad);
    }
}

/***********************************************************
***********************public function**********************
***********************************************************/
lv_obj_t *ces_wifi_icon_create(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);

    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(obj, ICON_W, ICON_H);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_add_event_cb(obj, wifi_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    return obj;
}

void ces_wifi_icon_set_state(lv_obj_t *icon, CES_WIFI_ICON_STATE_E state)
{
    if (icon == NULL) {
        return;
    }
    if ((CES_WIFI_ICON_STATE_E)(intptr_t)lv_obj_get_user_data(icon) == state) {
        return;
    }
    lv_obj_set_user_data(icon, (void *)(intptr_t)state);

    lv_anim_delete(icon, pulse_cb);
    lv_obj_set_style_opa(icon, LV_OPA_COVER, 0);
    if (state == CES_WIFI_ICON_PENDING) {
        lv_anim_t a;

        lv_anim_init(&a);
        lv_anim_set_var(&a, icon);
        lv_anim_set_exec_cb(&a, pulse_cb);
        lv_anim_set_values(&a, LV_OPA_COVER, 90);
        lv_anim_set_duration(&a, 700);
        lv_anim_set_playback_duration(&a, 700);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
        lv_anim_start(&a);
    }
    lv_obj_invalidate(icon);
}
