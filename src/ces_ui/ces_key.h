/**
 * @file ces_key.h
 * @brief Configurable keyboard wake key: persisted keycode plus record capture.
 *
 * Keycodes are SDL_Keycode values on device; plain int so the UI builds
 * without SDL headers in the PC simulator.
 */
#ifndef __CES_KEY_H__
#define __CES_KEY_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Persisted wake key; defaults to Enter. */
int ces_wake_key_get(void);

void ces_wake_key_set(int code);

/* True when a pressed keycode should trigger the wake action
 * (the two Enter keys are treated as one). */
bool ces_wake_key_matches(int code);

/* Display name for the settings row ("Enter", "Space", "A", ...). */
const char *ces_wake_key_name(void);

/* Record mode: the next non-modifier keydown is captured and persisted.
 * done() is called on the LVGL thread with the bound code, or 0 on cancel. */
void ces_key_record_begin(void (*done)(int code));

void ces_key_record_cancel(void);

bool ces_key_record_active(void);

/* Called from the SDL event watch; true when the key was consumed. */
bool ces_key_record_feed(int code);

#ifdef __cplusplus
}
#endif

#endif /* __CES_KEY_H__ */
