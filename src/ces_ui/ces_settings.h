/**
 * @file ces_settings.h
 * @brief Settings sheet: UI language, volume, reduced motion, version.
 */
#ifndef __CES_SETTINGS_H__
#define __CES_SETTINGS_H__

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Creates the sheet (hidden) and its scrim. Call the hooks below from ces_ui.c. */
void ces_settings_create(lv_obj_t *parent);

void ces_settings_open(void);

void ces_settings_close(void);

bool ces_settings_is_open(void);

/* Re-renders every label after a language change. */
void ces_settings_refresh(void);

void ces_settings_set_volume(int volume);

bool ces_settings_reduce_motion(void);

/* Supplied by ces_ui.c. */
void ces_ui_on_language_changed(void);

void ces_ui_on_volume_changed(int volume);

#ifdef __cplusplus
}
#endif

#endif /* __CES_SETTINGS_H__ */
