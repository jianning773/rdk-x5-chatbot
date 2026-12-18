/**
 * @file ces_pages.h
 * @brief Top menu pages: Personal Agent chat, AI TODOs, AI Oven.
 *
 * ces_pages_show() is the switch an agent MCP tool would drive when it wants
 * the kiosk to surface one of the demo agents.
 */
#ifndef __CES_PAGES_H__
#define __CES_PAGES_H__

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CES_PAGE_CHAT = 0, /* the existing personal-agent conversation */
    CES_PAGE_TODO,
    CES_PAGE_OVEN,
    CES_PAGE_MAX
} CES_PAGE_E;

void ces_pages_init(lv_obj_t *parent);

void ces_pages_show(CES_PAGE_E page);

CES_PAGE_E ces_pages_active(void);

void ces_pages_refresh(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_PAGES_H__ */
