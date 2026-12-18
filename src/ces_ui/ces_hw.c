/**
 * @file ces_hw.c
 * @brief Hot-plug detection through sysfs/procfs, so no privileges or ALSA handles are needed.
 */

#include "ces_hw.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool ends_with(const char *s, const char *suffix)
{
    size_t ls = strlen(s);
    size_t lf = strlen(suffix);

    return (ls >= lf) && (strcmp(s + ls - lf, suffix) == 0);
}

/* udev labels keyboard-capable event nodes with an "-event-kbd" suffix. */
static bool scan_kbd_dir(const char *path)
{
    DIR           *dir = opendir(path);
    struct dirent *ent;
    bool           found = false;

    if (dir == NULL) {
        return false;
    }
    while ((ent = readdir(dir)) != NULL) {
        if (ends_with(ent->d_name, "-event-kbd")) {
            found = true;
            break;
        }
    }
    closedir(dir);
    return found;
}

static bool has_usb_audio(void)
{
    FILE *fp = fopen("/proc/asound/cards", "r");
    char  line[256];
    bool  found = false;

    if (fp == NULL) {
        return false;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strstr(line, "USB-Audio") != NULL) {
            found = true;
            break;
        }
    }
    fclose(fp);
    return found;
}

bool ces_hw_mic_present(void)
{
    FILE *fp = fopen("/proc/asound/pcm", "r");
    char  line[256];
    bool  found = false;

    if (fp == NULL) {
        return has_usb_audio();
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        const char *cap = strstr(line, ": capture ");

        if ((cap != NULL) && (cap[10] >= '1') && (cap[10] <= '9')) {
            found = true;
            break;
        }
    }
    fclose(fp);
    return found;
}

void ces_hw_poll(CES_HW_STATUS_T *status)
{
    if (status == NULL) {
        return;
    }
    status->audio    = has_usb_audio();
    status->keyboard = scan_kbd_dir("/dev/input/by-path") || scan_kbd_dir("/dev/input/by-id");
}
