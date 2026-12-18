/**
 * @file ces_mode.c
 * @brief Talk-mode preference: push-and-hold, wake word, or free talk.
 */

#include "ces_mode.h"

#include "ai_manage_mode.h"
#include "tal_api.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define CES_KV_TALK_MODE "ces_talk_mode"

/***********************************************************
***********************function define**********************
***********************************************************/
static AI_CHAT_MODE_E talk_mode_sdk(CES_TALK_MODE_E mode)
{
    switch (mode) {
    case CES_TALK_WAKE:
        return AI_CHAT_MODE_WAKEUP;
    case CES_TALK_FREE:
        return AI_CHAT_MODE_FREE;
    default:
        return AI_CHAT_MODE_HOLD;
    }
}

static CES_TALK_MODE_E talk_mode_ces(uint8_t raw)
{
    switch (raw) {
    case (uint8_t)CES_TALK_WAKE:
        return CES_TALK_WAKE;
    case (uint8_t)CES_TALK_FREE:
        return CES_TALK_FREE;
    default:
        return CES_TALK_HOLD;
    }
}

CES_TALK_MODE_E ces_talk_mode_get(void)
{
    uint8_t        *val  = NULL;
    size_t          len  = 0;
    CES_TALK_MODE_E mode = CES_TALK_HOLD;

    if ((OPRT_OK == tal_kv_get(CES_KV_TALK_MODE, &val, &len)) && (val != NULL) && (len == 1)) {
        mode = talk_mode_ces(val[0]);
    }
    if (val != NULL) {
        tal_kv_free(val);
    }
    return mode;
}

void ces_talk_mode_set(CES_TALK_MODE_E mode)
{
    uint8_t val = (uint8_t)talk_mode_ces((uint8_t)mode);

    tal_kv_set(CES_KV_TALK_MODE, &val, sizeof(val));
    if (OPRT_OK != ai_mode_switch(talk_mode_sdk((CES_TALK_MODE_E)val))) {
        PR_WARN("talk mode: switch failed");
    }
}

void ces_talk_mode_apply(void)
{
    AI_CHAT_MODE_E want = talk_mode_sdk(ces_talk_mode_get());
    AI_CHAT_MODE_E cur  = AI_CHAT_MODE_HOLD;

    if ((OPRT_OK == ai_mode_get_curr_mode(&cur)) && (cur == want)) {
        return;
    }
    if (OPRT_OK != ai_mode_switch(want)) {
        PR_WARN("talk mode: boot switch failed");
    }
}
