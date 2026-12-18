/**
 * @file ces_input.h
 * @brief Keyboard (Enter = push to talk) and window handling for the CES demo UI.
 */

#ifndef CES_INPUT_H
#define CES_INPUT_H

#include "tuya_error_code.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Hooks the SDL event queue: makes the window fullscreen and maps Enter to push-to-talk.
 */
void ces_input_init(void);

#ifdef __cplusplus
}
#endif

#endif /* CES_INPUT_H */
