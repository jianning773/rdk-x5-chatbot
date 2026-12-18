/**
 * @file ces_todo.h
 * @brief AI TODOs page: local task list with add/edit/toggle/remove.
 *
 * The list is the demo-side state an agent MCP tool would drive; the model
 * functions are safe to call from outside the UI thread's event handlers.
 */
#ifndef __CES_TODO_H__
#define __CES_TODO_H__

#include <stdbool.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

int ces_todo_add(const char *text); /* new index, -1 when full or empty */

bool ces_todo_set_text(int idx, const char *text);

bool ces_todo_toggle(int idx);

bool ces_todo_remove(int idx);

int ces_todo_count(void);

const char *ces_todo_text(int idx, bool *done);

void ces_todo_ui_create(lv_obj_t *parent);

void ces_todo_ui_refresh(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_TODO_H__ */
