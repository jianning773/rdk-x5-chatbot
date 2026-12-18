/**
 * @file ces_hw.h
 * @brief Detects hot-pluggable peripherals (USB audio, keyboard) for the settings sheet.
 */

#ifndef CES_HW_H
#define CES_HW_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool audio;    /* a USB sound card is present in /proc/asound/cards */
    bool keyboard; /* a keyboard-capable input device is present */
} CES_HW_STATUS_T;

/* Cheap; safe to call every couple of seconds from any thread. */
void ces_hw_poll(CES_HW_STATUS_T *status);

/* True when any ALSA card exposes a capture stream (i.e. a microphone). */
bool ces_hw_mic_present(void);

#ifdef __cplusplus
}
#endif

#endif /* CES_HW_H */
