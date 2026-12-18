/**
 * @file ces_bright.h
 * @brief Screen brightness: hardware backlight when writable, else a dim overlay.
 */
#ifndef __CES_BRIGHT_H__
#define __CES_BRIGHT_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the persisted level and applies it. Call once the UI exists. */
void ces_bright_init(void);

/* 20..100. */
int ces_bright_get(void);

void ces_bright_set(int pct);

/* Re-raises the dim overlay above a page that just moved to the top layer. */
void ces_bright_raise_overlay(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_BRIGHT_H__ */
