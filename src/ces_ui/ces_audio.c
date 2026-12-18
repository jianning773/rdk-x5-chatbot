/**
 * @file ces_audio.c
 * @brief ALSA capture/playback device discovery and the persisted pick.
 */

#include "ces_audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "tal_api.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define CES_KV_ALSA_CAP  "ces_alsa_cap"
#define CES_KV_ALSA_PLAY "ces_alsa_play"

/***********************************************************
***********************function define**********************
***********************************************************/
static int card_has_dir(int card, bool capture)
{
    char path[64];

    snprintf(path, sizeof(path), "/proc/asound/card%d/pcm0%c", card, capture ? 'c' : 'p');
    return (access(path, F_OK) == 0);
}

void ces_audio_scan(CES_AUDIO_LIST_T *list)
{
    FILE *fp;
    char  line[256];

    if (list == NULL) {
        return;
    }
    list->count = 0;

    fp = fopen("/proc/asound/cards", "r");
    if (fp == NULL) {
        return;
    }
    while ((fgets(line, sizeof(line), fp) != NULL) && (list->count < CES_AUDIO_MAX_DEV)) {
        CES_AUDIO_DEV_T *d = &list->dev[list->count];
        char            *p = line;
        char            *dash;
        char            *bracket;
        int              card;

        /* Entries start with "<card> [<id>]: <driver> - <longname>". */
        while (*p == ' ') {
            p++;
        }
        if ((*p < '0') || (*p > '9')) {
            continue; /* continuation line */
        }
        card = atoi(p);

        memset(d, 0, sizeof(*d));
        d->capture  = card_has_dir(card, true);
        d->playback = card_has_dir(card, false);
        if (!d->capture && !d->playback) {
            continue;
        }
        snprintf(d->dev, sizeof(d->dev), "plughw:%d,0", card);

        p = strchr(line, '\n');
        if (p != NULL) {
            *p = '\0';
        }
        dash = strstr(line, " - ");
        if (dash != NULL && dash[3] != '\0') {
            snprintf(d->name, sizeof(d->name), "%s", dash + 3);
        } else {
            bracket = strchr(line, '[');
            if (bracket != NULL) {
                char *id_end = strchr(bracket, ']');
                if (id_end != NULL) {
                    snprintf(d->name, sizeof(d->name), "%.*s", (int)(id_end - bracket - 1), bracket + 1);
                }
            }
            if (bracket == NULL || d->name[0] == '\0') {
                snprintf(d->name, sizeof(d->name), "card %d", card);
            }
        }
        list->count++;
    }
    fclose(fp);
}

void ces_audio_auto_dev(const CES_AUDIO_LIST_T *list, bool capture, char *buf, size_t sz)
{
    int i;

    if (list != NULL) {
        for (i = 0; i < list->count; i++) {
            if (!(capture ? list->dev[i].capture : list->dev[i].playback)) {
                continue;
            }
            if (strstr(list->dev[i].name, "USB") != NULL) {
                snprintf(buf, sz, "%s", list->dev[i].dev);
                return;
            }
        }
    }
    snprintf(buf, sz, "default");
}

void ces_audio_sel_get(bool capture, char *buf, size_t sz)
{
    uint8_t *val = NULL;
    size_t   len = 0;

    if ((buf == NULL) || (sz == 0)) {
        return;
    }
    buf[0] = '\0';
    if ((OPRT_OK == tal_kv_get(capture ? CES_KV_ALSA_CAP : CES_KV_ALSA_PLAY, &val, &len)) &&
        (val != NULL) && (len > 0)) {
        if (len >= sz) {
            len = sz - 1;
        }
        memcpy(buf, val, len);
        buf[len] = '\0';
    }
    if (val != NULL) {
        tal_kv_free(val);
    }
}

void ces_audio_sel_set(bool capture, const char *dev)
{
    const char *key = capture ? CES_KV_ALSA_CAP : CES_KV_ALSA_PLAY;

    if ((dev == NULL) || (dev[0] == '\0')) {
        tal_kv_del(key);
    } else {
        tal_kv_set(key, (const uint8_t *)dev, strlen(dev));
    }
}

void ces_audio_env_apply(void)
{
    char dev[24];

    ces_audio_sel_get(true, dev, sizeof(dev));
    if (dev[0] != '\0') {
        setenv("CES_ALSA_CAPTURE", dev, 1);
    }
    ces_audio_sel_get(false, dev, sizeof(dev));
    if (dev[0] != '\0') {
        setenv("CES_ALSA_PLAYBACK", dev, 1);
    }
}
