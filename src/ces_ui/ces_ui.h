/**
 * @file ces_ui.h
 * @brief CES demo UI: hooks between the chat stack and the on-screen interface.
 */
#ifndef __CES_UI_H__
#define __CES_UI_H__

#include <stdbool.h>
#include <stdint.h>

#include "tuya_cloud_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Registers the UI with the AI chat stack. Call before ai_chat_init(). */
OPERATE_RET ces_ui_register(void);

void ces_ui_set_online(bool online);

bool ces_ui_is_online(void);

bool ces_ui_is_pairing(void);

/* Shows a short status line over the conversation; safe from the LVGL thread. */
void ces_ui_toast(const char *text);

/* Re-executes the process; only returns if exec fails. */
void ces_ui_restart_app(void);

/* Full-screen overlay with the Smart Life binding QR code; tap anywhere to close. */
void ces_ui_show_pairing_qr(void);

/* Full-screen Wi-Fi panel: scan, pick a network, enter the password with an on-screen keyboard. */
void ces_ui_show_wifi(void);

/* AI_MODE_STATE_E values, forwarded so the UI does not parse localized strings. */
void ces_ui_on_mode_state(uint32_t state);

/* Re-renders the idle hint after the talk-mode preference changed. */
void ces_ui_on_talk_mode_changed(void);

/* Binds the speaker-level tap and the volume control. Call after ai_chat_init(). */
void ces_ui_attach_player(void);

/* Absolute PCM peak (0..32767). Safe to call from any thread. */
void ces_ui_push_mic_level(uint32_t peak);

void ces_ui_push_speaker_level(uint32_t peak);

#ifdef __cplusplus
}
#endif

#endif /* __CES_UI_H__ */
