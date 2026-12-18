/**
 * @file ces_orb.h
 * @brief Particle orb widget: a ring of soft dots that reacts to voice activity.
 */
#ifndef __CES_ORB_H__
#define __CES_ORB_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CES_ORB_IDLE = 0,
    CES_ORB_LISTEN,
    CES_ORB_THINK,
    CES_ORB_SPEAK,
} CES_ORB_STATE_E;

lv_obj_t *ces_orb_create(lv_obj_t *parent);

void ces_orb_set_state(lv_obj_t *orb, CES_ORB_STATE_E state);

/* Latest mic or speaker energy, 0..1. Safe to call from any thread. */
void ces_orb_set_level(float level);

/* 1 = full motion, lower values calm the animation. */
void ces_orb_set_motion(lv_obj_t *orb, float motion);

/* Current hue (0..360) so companion effects can follow the orb colour. */
float ces_orb_hue(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_ORB_H__ */
