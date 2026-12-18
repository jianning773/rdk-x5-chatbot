/**
 * @file ces_pages.c
 * @brief Top menu (AI TODOs / AI Oven chips) and the full-width page panels
 *        that slide over the personal-agent conversation.
 */

#include "ces_pages.h"

#include <stdint.h>

#include "ces_i18n.h"
#include "ces_oven.h"
#include "ces_settings.h"
#include "ces_theme.h"
#include "ces_todo.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define PAGE_Y   84
#define PAGE_H   (CES_SCREEN_H - PAGE_Y)
#define CHIP_W   116
#define CHIP_H   36
#define CHIP_GAP 12

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    lv_obj_t *chip[CES_PAGE_MAX];
    lv_obj_t *chip_lab[CES_PAGE_MAX];
    lv_obj_t *panel[CES_PAGE_MAX];
    CES_PAGE_E active;
} PAGES_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static PAGES_T s_pg;

/***********************************************************
***********************function define**********************
***********************************************************/
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void anim_y_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_y((lv_obj_t *)var, v, 0);
}

static void chip_cb(lv_event_t *e);

static lv_obj_t *chip_create(lv_obj_t *parent, void *user, int32_t x)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_t *lab;

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, CHIP_W, CHIP_H);
    lv_obj_set_pos(btn, x, 28);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_ACCENT), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_add_event_cb(btn, chip_cb, LV_EVENT_CLICKED, user);

    lab = lv_label_create(btn);
    lv_label_set_text(lab, "");
    lv_obj_set_style_text_font(lab, ces_fonts->sans_16, 0);
    lv_obj_set_style_text_color(lab, CES_C(CES_COLOR_INK_SOFT), 0);
    lv_obj_center(lab);
    return btn;
}

static void chip_cb(lv_event_t *e)
{
    CES_PAGE_E page = (CES_PAGE_E)(intptr_t)lv_event_get_user_data(e);

    ces_pages_show((page == s_pg.active) ? CES_PAGE_CHAT : page);
}

static void chips_apply(void)
{
    for (int p = CES_PAGE_TODO; p < CES_PAGE_MAX; p++) {
        bool on = (s_pg.active == (CES_PAGE_E)p);

        if (s_pg.chip[p] == NULL) {
            continue;
        }
        lv_obj_set_style_border_color(s_pg.chip[p], CES_C(on ? CES_COLOR_ACCENT : CES_COLOR_LINE), 0);
        lv_obj_set_style_bg_color(s_pg.chip[p], CES_C(CES_COLOR_ACCENT), 0);
        lv_obj_set_style_bg_opa(s_pg.chip[p], on ? LV_OPA_20 : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(s_pg.chip_lab[p],
                                    CES_C(on ? CES_COLOR_ACCENT_DEEP : CES_COLOR_INK_SOFT), 0);
    }
}

/***********************************************************
********************public functions************************
***********************************************************/
void ces_pages_init(lv_obj_t *parent)
{
    const int32_t x0 = (CES_SCREEN_W - (CHIP_W * 2 + CHIP_GAP)) / 2;

    s_pg.active = CES_PAGE_CHAT;

    s_pg.chip[CES_PAGE_TODO] =
        chip_create(parent, (void *)(intptr_t)CES_PAGE_TODO, x0);
    s_pg.chip_lab[CES_PAGE_TODO] = lv_obj_get_child(s_pg.chip[CES_PAGE_TODO], 0);
    s_pg.chip[CES_PAGE_OVEN] =
        chip_create(parent, (void *)(intptr_t)CES_PAGE_OVEN, x0 + CHIP_W + CHIP_GAP);
    s_pg.chip_lab[CES_PAGE_OVEN] = lv_obj_get_child(s_pg.chip[CES_PAGE_OVEN], 0);

    for (int p = CES_PAGE_TODO; p < CES_PAGE_MAX; p++) {
        lv_obj_t *panel = lv_obj_create(parent);

        lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_pos(panel, 0, PAGE_Y);
        lv_obj_set_size(panel, CES_SCREEN_W, PAGE_H);
        lv_obj_set_style_bg_color(panel, CES_C(CES_COLOR_BG), 0);
        lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(panel, 1, 0);
        lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(panel, CES_C(CES_COLOR_LINE), 0);
        lv_obj_set_style_radius(panel, 0, 0);
        lv_obj_set_style_pad_all(panel, 0, 0);
        lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
        s_pg.panel[p] = panel;
    }

    ces_todo_ui_create(s_pg.panel[CES_PAGE_TODO]);
    ces_oven_ui_create(s_pg.panel[CES_PAGE_OVEN]);

    ces_pages_refresh();
}

void ces_pages_show(CES_PAGE_E page)
{
    lv_obj_t *panel;
    uint32_t  dur = ces_settings_reduce_motion() ? 0 : 200;

    if (page >= CES_PAGE_MAX) {
        return;
    }

    if ((s_pg.active != CES_PAGE_CHAT) && (s_pg.panel[s_pg.active] != NULL)) {
        lv_obj_add_flag(s_pg.panel[s_pg.active], LV_OBJ_FLAG_HIDDEN);
    }
    s_pg.active = page;

    panel = s_pg.panel[page];
    if ((page != CES_PAGE_CHAT) && (panel != NULL)) {
        lv_anim_t a;

        lv_obj_move_to_index(panel, -1);
        lv_obj_remove_flag(panel, LV_OBJ_FLAG_HIDDEN);

        lv_anim_delete(panel, anim_opa_cb);
        lv_anim_delete(panel, anim_y_cb);
        lv_obj_set_style_opa(panel, LV_OPA_TRANSP, 0);
        lv_obj_set_style_translate_y(panel, 12, 0);

        lv_anim_init(&a);
        lv_anim_set_var(&a, panel);
        lv_anim_set_exec_cb(&a, anim_opa_cb);
        lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
        lv_anim_set_duration(&a, dur);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);

        lv_anim_init(&a);
        lv_anim_set_var(&a, panel);
        lv_anim_set_exec_cb(&a, anim_y_cb);
        lv_anim_set_values(&a, 12, 0);
        lv_anim_set_duration(&a, dur);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }

    chips_apply();
}

CES_PAGE_E ces_pages_active(void)
{
    return s_pg.active;
}

void ces_pages_refresh(void)
{
    if (s_pg.chip_lab[CES_PAGE_TODO] == NULL) {
        return;
    }
    lv_label_set_text(s_pg.chip_lab[CES_PAGE_TODO], ces_str(CES_STR_MENU_TODO));
    lv_label_set_text(s_pg.chip_lab[CES_PAGE_OVEN], ces_str(CES_STR_MENU_OVEN));
    chips_apply();
    ces_todo_ui_refresh();
    ces_oven_ui_refresh();
}
