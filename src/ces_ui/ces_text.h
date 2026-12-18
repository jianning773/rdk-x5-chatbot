/**
 * @file ces_text.h
 * @brief Text cleaning and the typewriter used for AI captions.
 */
#ifndef __CES_TEXT_H__
#define __CES_TEXT_H__

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Copies src to dst, dropping markdown markup and glyphs the fonts cannot draw. */
void ces_text_clean(char *dst, uint32_t dst_size, const char *src);

/* Creates a typewriter box: children are clipped, newest text stays visible. */
lv_obj_t *ces_typewriter_create(lv_obj_t *parent);

void ces_typewriter_reset(lv_obj_t *tw);

void ces_typewriter_push(lv_obj_t *tw, const char *utf8);

/* Reveals everything that is still queued at a fast rate. */
void ces_typewriter_flush(lv_obj_t *tw);

void ces_typewriter_set_caret(lv_obj_t *tw, bool on);

#ifdef __cplusplus
}
#endif

#endif /* __CES_TEXT_H__ */
