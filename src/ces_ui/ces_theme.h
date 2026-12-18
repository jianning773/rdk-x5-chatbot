/**
 * @file ces_theme.h
 * @brief Design tokens for the CES demo UI: colour, type, layout.
 *
 * Palette follows a warm light theme: ivory paper, dark ink, one terracotta accent.
 */
#ifndef __CES_THEME_H__
#define __CES_THEME_H__

#include "lvgl.h"
#include "ces_fonts.h"

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************
************************colour tokens**********************
***********************************************************/
#define CES_C(hex) lv_color_hex(hex)

#define CES_COLOR_BG        0xF4F3EE /* paper */
#define CES_COLOR_SURFACE   0xEAE8DF /* settings sheet, key cap */
#define CES_COLOR_LINE      0xC9C5B5 /* hairlines */
#define CES_COLOR_INK       0x262625 /* primary text */
#define CES_COLOR_INK_SOFT  0x5A5950 /* secondary text */
#define CES_COLOR_INK_FAINT 0x716F64 /* hints */
#define CES_COLOR_ACCENT    0xD97757 /* terracotta */
#define CES_COLOR_ACCENT_DEEP 0xB4552F
#define CES_COLOR_RED       0xD23B2B /* BIG RED button dome */
#define CES_COLOR_RED_DEEP  0x8E231A /* bezel + pressed dome */
#define CES_COLOR_ORB_IDLE  0xA79F8A
#define CES_COLOR_ON_ACCENT 0xFFFFFF

/***********************************************************
*************************type scale************************
***********************************************************/
typedef struct {
    const lv_font_t *sans_16;
    const lv_font_t *sans_20;
    const lv_font_t *sans_24;
    const lv_font_t *serif_30;
    const lv_font_t *serif_42;
} CES_FONTS_T;

/* CJK fallbacks are chained inside the generated font files. */
extern const CES_FONTS_T *const ces_fonts;

/***********************************************************
*************************layout****************************
***********************************************************/
#define CES_SCREEN_W 1024
#define CES_SCREEN_H 600

#define CES_PAD_X 64

#define CES_ORB_CX   512
#define CES_ORB_CY   236
#define CES_ORB_R    136

/* PTT / wake dot, tucked into the bottom-right corner of the screen. */
#define CES_PTT_CX   958
#define CES_PTT_CY   538
#define CES_PTT_D    48

#define CES_STATUS_Y 396
#define CES_USER_Y   432
#define CES_REPLY_Y  484
#define CES_REPLY_H  76
#define CES_HINT_Y   566

/***********************************************************
**********************style helpers************************
***********************************************************/
void ces_theme_init(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_THEME_H__ */
