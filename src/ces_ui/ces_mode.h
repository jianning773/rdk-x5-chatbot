/**
 * @file ces_mode.h
 * @brief Talk-mode preference: push-and-hold, wake word, or free talk.
 */
#ifndef __CES_MODE_H__
#define __CES_MODE_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CES_TALK_HOLD = 0, /* push and hold to talk (default) */
    CES_TALK_WAKE = 1, /* wake word / wake key, one round, then idle */
    CES_TALK_FREE = 2, /* wake word / wake key, continuous conversation */
} CES_TALK_MODE_E;

/* Persisted preference; defaults to CES_TALK_HOLD. */
CES_TALK_MODE_E ces_talk_mode_get(void);

/* Persists the choice and switches the live chat mode. */
void ces_talk_mode_set(CES_TALK_MODE_E mode);

/* Re-applies the persisted preference after ai_chat_init(). */
void ces_talk_mode_apply(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_MODE_H__ */
