/**
 * @file ces_attract.h
 * @brief Attract-mode marketing screen shown when the demo sits idle.
 */
#ifndef __CES_ATTRACT_H__
#define __CES_ATTRACT_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Builds the hidden marketing overlay and starts the idle watcher.
 * Call once after the main view exists. The live orb widget is borrowed
 * while the screen is up and returned to its slot when it goes away.
 */
void ces_attract_init(lv_obj_t *orb);

/* Idle seconds before the screen appears after activity (15..60, 0 = off). Persisted. */
void ces_attract_set_idle_sec(int sec);

int ces_attract_get_idle_sec(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_ATTRACT_H__ */
