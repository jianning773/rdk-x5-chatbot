/**
 * @file ces_wave.h
 * @brief Audio-responsive sine ribbons drawn edge-to-edge on the main screen.
 */
#ifndef __CES_WAVE_H__
#define __CES_WAVE_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Must be created before the orb so the ribbons sit behind it. */
void ces_wave_init(lv_obj_t *parent);
void ces_wave_set_level(float level);

#ifdef __cplusplus
}
#endif

#endif /* __CES_WAVE_H__ */
