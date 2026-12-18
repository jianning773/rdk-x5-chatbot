/**
 * @file ces_oven.h
 * @brief AI Oven page: local demo state and UI (temperature, time, power).
 *
 * ces_oven_apply() is the hook an agent MCP tool would call to drive the
 * appliance; the page reflects the same state as the on-screen controls.
 */
#ifndef __CES_OVEN_H__
#define __CES_OVEN_H__

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void ces_oven_apply(bool on, int temp_c, int minutes);

void ces_oven_query(bool *on, int *temp_c, int *minutes, int *remaining_s);

void ces_oven_ui_create(lv_obj_t *parent);

void ces_oven_ui_refresh(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_OVEN_H__ */
