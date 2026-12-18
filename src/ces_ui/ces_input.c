/**
 * @file ces_input.c
 * @brief Enter = push to talk, and a fullscreen window, on top of the board's SDL display driver.
 */

#include "ces_input.h"

#ifndef LVGL_PC_SIMULATOR

#include <stdbool.h>

#include "SDL.h"
#include "ai_manage_mode.h"
#include "ces_hw.h"
#include "ces_i18n.h"
#include "ces_key.h"
#include "ces_pages.h"
#include "ces_settings.h"
#include "ces_ui.h"
#include "tal_api.h"
#include "tuya_log.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define CES_CLICK_MAX_MS 250

/***********************************************************
***********************variable define**********************
***********************************************************/
static volatile uint32_t s_down_ms;
static volatile bool     s_held;
static bool              s_fullscreen;

/***********************************************************
***********************function define**********************
***********************************************************/
/* Runs on the thread that owns the SDL window (the event watch is invoked while polling). */
static void window_fullscreen(void)
{
    SDL_Window *window = SDL_GetWindowFromID(1);

    if (window == NULL) {
        PR_WARN("ces_ui: no SDL window, skipping fullscreen");
        return;
    }
    SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_SetWindowGrab(window, SDL_TRUE);
    SDL_RaiseWindow(window);
    PR_NOTICE("ces_ui: window set fullscreen");
}

static bool is_enter(const SDL_KeyboardEvent *key)
{
    return (key->keysym.sym == SDLK_RETURN) || (key->keysym.sym == SDLK_KP_ENTER);
}

/* The configured wake key (default Enter) is the wake button when the
 * device runs in wake-mode or free-mode. Returns true when the key belongs
 * to the wake role, so the caller does not also feed it to push-to-talk. */
static bool wake_key_tap(void)
{
    AI_CHAT_MODE_E mode = AI_CHAT_MODE_HOLD;

    if ((OPRT_OK != ai_mode_get_curr_mode(&mode)) ||
        ((mode != AI_CHAT_MODE_WAKEUP) && (mode != AI_CHAT_MODE_FREE))) {
        return false;
    }
    if (ces_settings_is_open() || (ces_pages_active() != CES_PAGE_CHAT)) {
        return true;
    }
    if (!ces_hw_mic_present()) {
        ces_ui_toast(ces_str(CES_STR_TOAST_NO_MIC));
        return true;
    }
    ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
    return true;
}

/* SDL delivers keyboard events to any window, so Enter is mapped onto the SDK's button events. */
static int sdl_watch_cb(void *userdata, SDL_Event *event)
{
    (void)userdata;

    if (!s_fullscreen) {
        s_fullscreen = true;
        window_fullscreen();
    }

    switch (event->type) {
    case SDL_KEYDOWN: {
        /* Settings key recording owns every keydown while active. */
        if (ces_key_record_feed((int)event->key.keysym.sym)) {
            break;
        }
        if ((event->key.repeat == 0) && ces_wake_key_matches((int)event->key.keysym.sym) && wake_key_tap()) {
            break;
        }
        /* Text entry (task editor, Wi-Fi password) also produces SDL key
         * events, so push-to-talk stays off while an overlay is up or the
         * TODO/Oven page owns the screen. */
        if (ces_settings_is_open() || (ces_pages_active() != CES_PAGE_CHAT)) {
            break;
        }
        if (is_enter(&event->key) && (event->key.repeat == 0) && (s_held == false)) {
            if (!ces_hw_mic_present()) {
                ces_ui_toast(ces_str(CES_STR_TOAST_NO_MIC));
                break;
            }
            s_held    = true;
            s_down_ms = (uint32_t)tal_system_get_millisecond();
            /* Same as the red button: break on press so TTS stops immediately. */
            if (ai_mode_get_state() != AI_MODE_STATE_IDLE) {
                ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
            }
            ai_mode_handle_key(TDL_BUTTON_LONG_PRESS_START, NULL);
        }
    } break;

    case SDL_KEYUP: {
        if (is_enter(&event->key) && (s_held == true)) {
            uint32_t held_ms = (uint32_t)tal_system_get_millisecond() - s_down_ms;

            s_held = false;
            if (held_ms < CES_CLICK_MAX_MS) {
                /* Break happened on press; cancel the listen state. */
                ai_mode_handle_key(TDL_BUTTON_PRESS_SINGLE_CLICK, NULL);
            } else {
                ai_mode_handle_key(TDL_BUTTON_PRESS_UP, NULL);
            }
        }
    } break;

    default:
        break;
    }

    return 0;
}

void ces_input_init(void)
{
    SDL_AddEventWatch(sdl_watch_cb, NULL);
}

#endif /* !LVGL_PC_SIMULATOR */
