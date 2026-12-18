/**
 * @file ces_theme.c
 * @brief Design tokens for the CES demo UI: colour, type, layout.
 */

#include "ces_theme.h"

/***********************************************************
***********************variable define*********************
***********************************************************/
static const CES_FONTS_T s_fonts = {
    .sans_16   = &lv_font_manrope_16,
    .sans_20   = &lv_font_manrope_20,
    .sans_24   = &lv_font_manrope_24,
    .serif_30  = &lv_font_lora_30,
    .serif_42  = &lv_font_lora_42,
};

const CES_FONTS_T *const ces_fonts = &s_fonts;

static lv_style_t s_style_screen;

/***********************************************************
***********************function define*********************
***********************************************************/
void ces_theme_init(void)
{
    lv_style_init(&s_style_screen);
    lv_style_set_bg_color(&s_style_screen, CES_C(CES_COLOR_BG));
    lv_style_set_bg_opa(&s_style_screen, LV_OPA_COVER);
    lv_style_set_text_color(&s_style_screen, CES_C(CES_COLOR_INK));
    lv_style_set_text_font(&s_style_screen, ces_fonts->sans_20);
    lv_obj_add_style(lv_screen_active(), &s_style_screen, 0);
}
