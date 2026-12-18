/**
 * @file ces_wifi_icon.h
 * @brief Three-arc Wi-Fi badge for the title bar.
 */
#ifndef __CES_WIFI_ICON_H__
#define __CES_WIFI_ICON_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CES_WIFI_ICON_OFF = 0,
    CES_WIFI_ICON_CONNECT,
    CES_WIFI_ICON_PENDING,
} CES_WIFI_ICON_STATE_E;

lv_obj_t *ces_wifi_icon_create(lv_obj_t *parent);

void ces_wifi_icon_set_state(lv_obj_t *icon, CES_WIFI_ICON_STATE_E state);

#ifdef __cplusplus
}
#endif

#endif /* __CES_WIFI_ICON_H__ */
