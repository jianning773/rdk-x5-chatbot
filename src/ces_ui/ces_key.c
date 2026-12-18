/**
 * @file ces_key.c
 * @brief Configurable keyboard wake key: persisted keycode plus record capture.
 */

#include "ces_key.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tal_api.h"

#ifndef LVGL_PC_SIMULATOR
#include "SDL.h"
#endif

/***********************************************************
************************macro define************************
***********************************************************/
#define KV_WAKE_KEY "ces_wake_key"

#define WAKE_KEY_DEFAULT 13 /* SDLK_RETURN */

#ifndef LVGL_PC_SIMULATOR
#define KEY_ENTER     '\r'          /* SDLK_RETURN */
#define KEY_ENTER_KP  0x40000058    /* SDLK_KP_ENTER */
#endif

/***********************************************************
***********************variable define**********************
***********************************************************/
static int   s_code = WAKE_KEY_DEFAULT;
static bool  s_loaded;
static void (*s_done)(int code);

/***********************************************************
***********************function define**********************
***********************************************************/
static void key_load(void)
{
    uint8_t *val = NULL;
    size_t   len = 0;

    if (s_loaded) {
        return;
    }
    s_loaded = true;

    if ((OPRT_OK == tal_kv_get(KV_WAKE_KEY, &val, &len)) && (val != NULL) && (len == sizeof(int32_t))) {
        int32_t code;

        memcpy(&code, val, sizeof(code));
        if (code > 0) {
            s_code = code;
        }
    }
    if (val != NULL) {
        tal_kv_free(val);
    }
}

#ifndef LVGL_PC_SIMULATOR
static bool is_modifier(int code)
{
    switch (code) {
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_CAPSLOCK:
            return true;
        default:
            return false;
    }
}
#endif

/***********************************************************
**********************public function***********************
***********************************************************/
int ces_wake_key_get(void)
{
    key_load();
    return s_code;
}

void ces_wake_key_set(int code)
{
    int32_t v;

    if (code <= 0) {
        return;
    }
    key_load();
    s_code = code;
    v      = code;
    tal_kv_set(KV_WAKE_KEY, (uint8_t *)&v, sizeof(v));
}

bool ces_wake_key_matches(int code)
{
    key_load();
    if (s_code == code) {
        return true;
    }
#ifndef LVGL_PC_SIMULATOR
    if (((s_code == KEY_ENTER) || (s_code == KEY_ENTER_KP)) &&
        ((code == KEY_ENTER) || (code == KEY_ENTER_KP))) {
        return true;
    }
#endif
    return false;
}

const char *ces_wake_key_name(void)
{
    static char name[24];

    key_load();
#ifndef LVGL_PC_SIMULATOR
    if ((s_code == KEY_ENTER) || (s_code == KEY_ENTER_KP)) {
        return "Enter";
    }
    snprintf(name, sizeof(name), "%s", SDL_GetKeyName((SDL_Keycode)s_code));
#else
    if (s_code == WAKE_KEY_DEFAULT) {
        return "Enter";
    }
    snprintf(name, sizeof(name), "Key %d", s_code);
#endif
    return name;
}

void ces_key_record_begin(void (*done)(int code))
{
    s_done = done;
}

void ces_key_record_cancel(void)
{
    s_done = NULL;
}

bool ces_key_record_active(void)
{
    return s_done != NULL;
}

bool ces_key_record_feed(int code)
{
    void (*done)(int code);

    if (s_done == NULL) {
        return false;
    }
#ifndef LVGL_PC_SIMULATOR
    if (is_modifier(code)) {
        return true; /* Swallow and keep waiting for a real key. */
    }
    if (code == SDLK_ESCAPE) {
        done   = s_done;
        s_done = NULL;
        done(0);
        return true;
    }
#endif
    done   = s_done;
    s_done = NULL;
    ces_wake_key_set(code);
    done(code);
    return true;
}
