/**
 * @file ces_audio.h
 * @brief ALSA capture/playback device discovery and the persisted pick.
 */
#ifndef __CES_AUDIO_H__
#define __CES_AUDIO_H__

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CES_AUDIO_MAX_DEV 8

typedef struct {
    char dev[24];  /* ALSA PCM name, e.g. "plughw:2,0" */
    char name[48]; /* human readable card name */
    bool capture;
    bool playback;
} CES_AUDIO_DEV_T;

typedef struct {
    int             count;
    CES_AUDIO_DEV_T dev[CES_AUDIO_MAX_DEV];
} CES_AUDIO_LIST_T;

/* Enumerates ALSA cards that expose a pcm0 capture/playback device. */
void ces_audio_scan(CES_AUDIO_LIST_T *list);

/* Resolves the automatic choice: first USB card with that direction, else "default". */
void ces_audio_auto_dev(const CES_AUDIO_LIST_T *list, bool capture, char *buf, size_t sz);

/* Persisted per-direction pick; empty string means auto. */
void ces_audio_sel_get(bool capture, char *buf, size_t sz);
void ces_audio_sel_set(bool capture, const char *dev);

/* Exports the persisted picks as CES_ALSA_CAPTURE/CES_ALSA_PLAYBACK for board init. */
void ces_audio_env_apply(void);

#ifdef __cplusplus
}
#endif

#endif /* __CES_AUDIO_H__ */
