/**
 * @file ces_bright.c
 * @brief Screen brightness for the booth panel.
 *
 * The board exposes no /sys/class/backlight (HDMI panel), so the fallback is a
 * black overlay on the top layer whose opacity is the inverse of the level.
 * If a writable backlight ever shows up it is preferred: no overlay, real PWM.
 */
#include "ces_bright.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "lvgl.h"
#include "tal_api.h"
#include "tuya_log.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define BRIGHT_MIN 20
#define BRIGHT_MAX 100
#define BRIGHT_DEF 100

#define KV_BRIGHT "ces_bright"

/***********************************************************
***********************variable define**********************
***********************************************************/
static int       s_pct = BRIGHT_DEF;
static long      s_hw_max;
static char      s_hw_path[160];
static bool      s_hw;
static lv_obj_t *s_dim;

/***********************************************************
***********************function define**********************
***********************************************************/
static bool hw_scan(void)
{
    DIR           *dir = opendir("/sys/class/backlight");
    struct dirent *ent;

    if (dir == NULL) {
        return false;
    }
    while ((ent = readdir(dir)) != NULL) {
        char  bp[160];
        char  mp[160];
        char  buf[32];
        FILE *fp;
        long  max;

        if (ent->d_name[0] == '.') {
            continue;
        }
        snprintf(bp, sizeof(bp), "/sys/class/backlight/%s/brightness", ent->d_name);
        snprintf(mp, sizeof(mp), "/sys/class/backlight/%s/max_brightness", ent->d_name);
        if (access(bp, R_OK | W_OK) != 0) {
            continue;
        }
        fp = fopen(mp, "r");
        if (fp == NULL) {
            continue;
        }
        if (fgets(buf, sizeof(buf), fp) == NULL) {
            fclose(fp);
            continue;
        }
        fclose(fp);
        max = atol(buf);
        if (max <= 0) {
            continue;
        }
        snprintf(s_hw_path, sizeof(s_hw_path), "%s", bp);
        s_hw_max = max;
        closedir(dir);
        return true;
    }
    closedir(dir);
    return false;
}

static void hw_write(int pct)
{
    FILE *fp = fopen(s_hw_path, "w");
    long  val;

    if (fp == NULL) {
        return;
    }
    val = (long)pct * s_hw_max / 100;
    if (val < 1) {
        val = 1;
    }
    if (val > s_hw_max) {
        val = s_hw_max;
    }
    fprintf(fp, "%ld\n", val);
    fclose(fp);
}

static void dim_create(void)
{
    s_dim = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(s_dim, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(s_dim, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(s_dim, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_dim, 0, 0);
    lv_obj_set_style_bg_color(s_dim, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_dim, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_dim, 0, 0);
    lv_obj_set_style_radius(s_dim, 0, 0);
    lv_obj_set_style_pad_all(s_dim, 0, 0);
}

static void dim_apply(int pct)
{
    /* (100 - pct)% of black reads naturally: 100 -> clear, 20 -> heavy dim. */
    lv_opa_t opa = (lv_opa_t)((BRIGHT_MAX - pct) * 255 / BRIGHT_MAX);

    if (s_dim == NULL) {
        return;
    }
    lv_obj_set_style_bg_opa(s_dim, opa, 0);
    lv_obj_move_to_index(s_dim, -1);
}

/***********************************************************
***********************public function**********************
***********************************************************/
void ces_bright_init(void)
{
    uint8_t *val = NULL;
    size_t   len = 0;

    if ((OPRT_OK == tal_kv_get(KV_BRIGHT, &val, &len)) && (val != NULL) && (len == 1)) {
        s_pct = val[0];
    }
    if (val != NULL) {
        tal_kv_free(val);
    }

    s_hw = hw_scan();
    if (!s_hw) {
        dim_create();
    }
    PR_INFO("brightness: %s, level %d", s_hw ? s_hw_path : "overlay", s_pct);

    ces_bright_set(s_pct);
}

int ces_bright_get(void)
{
    return s_pct;
}

void ces_bright_set(int pct)
{
    if (pct < BRIGHT_MIN) {
        pct = BRIGHT_MIN;
    }
    if (pct > BRIGHT_MAX) {
        pct = BRIGHT_MAX;
    }

    if (pct != s_pct) {
        uint8_t v = (uint8_t)pct;

        tal_kv_set(KV_BRIGHT, &v, sizeof(v));
        s_pct = pct;
    }

    if (s_hw) {
        hw_write(pct);
    } else {
        dim_apply(pct);
    }
}

void ces_bright_raise_overlay(void)
{
    if (s_dim != NULL) {
        lv_obj_move_to_index(s_dim, -1);
    }
}
