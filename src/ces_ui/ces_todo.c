/**
 * @file ces_todo.c
 * @brief AI TODOs page: local task list with add/edit/toggle/remove and a
 *        keyboard editor overlay.
 */

#include "ces_todo.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ces_i18n.h"
#include "ces_theme.h"
#include "tal_api.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define KV_TODOS       "ces_todos_v1"
#define TODO_MAX       24
#define TODO_TEXT_MAX  96
#define TODO_ROW_H     56
#define TODO_LIST_W    848
#define TODO_LIST_H    368
#define TODO_LIST_X    88
#define TODO_LIST_Y    112

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    char text[TODO_TEXT_MAX];
    bool done;
} TODO_ITEM_T;

typedef struct {
    lv_obj_t *panel;
    lv_obj_t *title;
    lv_obj_t *count;
    lv_obj_t *add_btn;
    lv_obj_t *add_lab;
    lv_obj_t *list;
    lv_obj_t *empty;
    lv_obj_t *ovl;
    lv_obj_t *card;
    lv_obj_t *card_title;
    lv_obj_t *ta;
    lv_obj_t *kb;
    lv_obj_t *save_lab;
    lv_obj_t *cancel_lab;
    int       edit_idx;
} TODO_UI_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static TODO_ITEM_T s_items[TODO_MAX];
static int         s_count;
static bool        s_loaded;
static TODO_UI_T   s_tu;

static void ui_rebuild(void);
static void editor_open(int idx);

/***********************************************************
***********************function define**********************
***********************************************************/
static void text_clean(char *dst, size_t dstsz, const char *src)
{
    size_t o = 0;

    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    while ((*src != '\0') && (o + 1 < dstsz)) {
        char c = *src++;

        if ((c == '\r') || (c == '\n') || (c == '|')) {
            c = ' ';
        }
        if ((c == ' ') && (o == 0)) {
            continue;
        }
        dst[o++] = c;
    }
    while ((o > 0) && (dst[o - 1] == ' ')) {
        o--;
    }
    dst[o] = '\0';
}

static void seed(void)
{
    static const char *const demo[] = {
        "Pick up the demo badge at the Tuya booth",
        "Show the Smart Oven agent at the 3 PM tour",
        "Charge the handheld mic for tomorrow",
    };

    s_count = (int)(sizeof(demo) / sizeof(demo[0]));
    for (int i = 0; i < s_count; i++) {
        text_clean(s_items[i].text, sizeof(s_items[i].text), demo[i]);
        s_items[i].done = (i == 0);
    }
}

static void todo_load(void)
{
    uint8_t *val = NULL;
    size_t   len = 0;
    bool     found;

    if (s_loaded) {
        return;
    }
    s_loaded = true;

    found = (OPRT_OK == tal_kv_get(KV_TODOS, &val, &len)) && (val != NULL) && (len > 0);
    if (found) {
        char *p   = (char *)val;
        char *end = p + len;

        while ((p < end) && (s_count < TODO_MAX)) {
            char  *nl       = memchr(p, '\n', (size_t)(end - p));
            size_t line_len = (nl != NULL) ? (size_t)(nl - p) : (size_t)(end - p);

            if ((line_len >= 3) && (p[1] == '|')) {
                TODO_ITEM_T *it = &s_items[s_count];
                size_t       tl = line_len - 2;

                if (tl >= TODO_TEXT_MAX) {
                    tl = TODO_TEXT_MAX - 1;
                }
                it->done = (p[0] == '1');
                memcpy(it->text, p + 2, tl);
                it->text[tl] = '\0';
                s_count++;
            }
            p += line_len + ((nl != NULL) ? 1 : 0);
        }
    }
    if (val != NULL) {
        tal_kv_free(val);
    }

    if (!found) {
        seed();
    }
}

static void todo_save(void)
{
    size_t cap = (size_t)s_count * (TODO_TEXT_MAX + 4) + 1;
    char  *buf = malloc(cap);
    size_t off = 0;

    if (buf == NULL) {
        return;
    }
    for (int i = 0; i < s_count; i++) {
        off += (size_t)snprintf(buf + off, cap - off, "%c|%s\n", s_items[i].done ? '1' : '0',
                                s_items[i].text);
    }
    tal_kv_set(KV_TODOS, buf, off);
    free(buf);
}

/***********************************************************
*************************model api**************************
***********************************************************/
int ces_todo_add(const char *text)
{
    char clean[TODO_TEXT_MAX];
    int  idx;

    todo_load();
    if (s_count >= TODO_MAX) {
        return -1;
    }
    text_clean(clean, sizeof(clean), text);
    if (clean[0] == '\0') {
        return -1;
    }
    idx = s_count++;
    snprintf(s_items[idx].text, sizeof(s_items[idx].text), "%s", clean);
    s_items[idx].done = false;
    todo_save();
    ui_rebuild();
    return idx;
}

bool ces_todo_set_text(int idx, const char *text)
{
    char clean[TODO_TEXT_MAX];

    todo_load();
    if ((idx < 0) || (idx >= s_count)) {
        return false;
    }
    text_clean(clean, sizeof(clean), text);
    if (clean[0] == '\0') {
        return false;
    }
    snprintf(s_items[idx].text, sizeof(s_items[idx].text), "%s", clean);
    todo_save();
    ui_rebuild();
    return true;
}

bool ces_todo_toggle(int idx)
{
    todo_load();
    if ((idx < 0) || (idx >= s_count)) {
        return false;
    }
    s_items[idx].done = !s_items[idx].done;
    todo_save();
    ui_rebuild();
    return true;
}

bool ces_todo_remove(int idx)
{
    todo_load();
    if ((idx < 0) || (idx >= s_count)) {
        return false;
    }
    memmove(&s_items[idx], &s_items[idx + 1], (size_t)(s_count - idx - 1) * sizeof(s_items[0]));
    s_count--;
    todo_save();
    ui_rebuild();
    return true;
}

int ces_todo_count(void)
{
    todo_load();
    return s_count;
}

const char *ces_todo_text(int idx, bool *done)
{
    todo_load();
    if ((idx < 0) || (idx >= s_count)) {
        return NULL;
    }
    if (done != NULL) {
        *done = s_items[idx].done;
    }
    return s_items[idx].text;
}

/***********************************************************
**************************ui build**************************
***********************************************************/
static lv_obj_t *todo_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *lab = lv_label_create(parent);

    lv_label_set_text(lab, "");
    lv_obj_set_style_text_font(lab, font, 0);
    lv_obj_set_style_text_color(lab, CES_C(color), 0);
    return lab;
}

static lv_obj_t *todo_btn(lv_obj_t *parent, lv_event_cb_t cb, void *user, int32_t w, int32_t h)
{
    lv_obj_t *btn = lv_button_create(parent);

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_SURFACE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 10, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
    return btn;
}

static void row_toggle_cb(lv_event_t *e)
{
    ces_todo_toggle((int)(intptr_t)lv_event_get_user_data(e));
}

static void row_edit_cb(lv_event_t *e)
{
    editor_open((int)(intptr_t)lv_event_get_user_data(e));
}

static void row_del_cb(lv_event_t *e)
{
    ces_todo_remove((int)(intptr_t)lv_event_get_user_data(e));
}

static void row_build(lv_obj_t *list, int idx)
{
    TODO_ITEM_T *it  = &s_items[idx];
    lv_obj_t    *row = todo_btn(list, row_toggle_cb, (void *)(intptr_t)idx, TODO_LIST_W - 8,
                                TODO_ROW_H - 4);
    lv_obj_t    *box, *dot, *lab, *ebtn, *elab, *dbtn, *dlab;

    lv_obj_set_pos(row, 0, idx * TODO_ROW_H);

    box = lv_obj_create(row);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(box, 26, 26);
    lv_obj_align(box, LV_ALIGN_LEFT_MID, 4, 0);
    lv_obj_set_style_radius(box, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(box, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(box, it->done ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_border_color(box, CES_C(it->done ? CES_COLOR_ACCENT : CES_COLOR_INK_FAINT), 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    if (it->done) {
        dot = lv_obj_create(box);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(dot, 10, 10);
        lv_obj_center(dot);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, CES_C(CES_COLOR_ON_ACCENT), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_set_style_pad_all(dot, 0, 0);
    }

    lab = todo_label(row, ces_fonts->sans_20, it->done ? CES_COLOR_INK_FAINT : CES_COLOR_INK);
    lv_label_set_text(lab, it->text);
    lv_label_set_long_mode(lab, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lab, 630);
    lv_obj_align(lab, LV_ALIGN_LEFT_MID, 44, 0);

    ebtn = todo_btn(row, row_edit_cb, (void *)(intptr_t)idx, 64, 36);
    lv_obj_align(ebtn, LV_ALIGN_RIGHT_MID, -84, 0);
    elab = todo_label(ebtn, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_label_set_text(elab, ces_str(CES_STR_TODO_EDIT_BTN));
    lv_obj_center(elab);

    dbtn = todo_btn(row, row_del_cb, (void *)(intptr_t)idx, 44, 44);
    lv_obj_align(dbtn, LV_ALIGN_RIGHT_MID, -2, 0);
    dlab = todo_label(dbtn, ces_fonts->sans_24, CES_COLOR_INK_SOFT);
    lv_label_set_text(dlab, "\u00D7");
    lv_obj_center(dlab);
}

static void add_cb(lv_event_t *e)
{
    (void)e;
    editor_open(-1);
}

static void ui_rebuild(void)
{
    char buf[80];

    todo_load();
    if (s_tu.panel == NULL) {
        return;
    }
    lv_obj_clean(s_tu.list);
    for (int i = 0; i < s_count; i++) {
        row_build(s_tu.list, i);
    }

    {
        int done = 0;

        for (int i = 0; i < s_count; i++) {
            if (s_items[i].done) {
                done++;
            }
        }
        snprintf(buf, sizeof(buf), ces_str(CES_STR_TODO_COUNT_FMT), s_count, done);
    }
    lv_label_set_text(s_tu.count, buf);

    if (s_count == 0) {
        lv_obj_remove_flag(s_tu.empty, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_tu.empty, LV_OBJ_FLAG_HIDDEN);
    }
}

/***********************************************************
************************editor overlay**********************
***********************************************************/
static void editor_close(void)
{
    if (s_tu.ovl != NULL) {
        lv_obj_delete(s_tu.ovl);
    }
    s_tu.ovl       = NULL;
    s_tu.card      = NULL;
    s_tu.card_title = NULL;
    s_tu.ta        = NULL;
    s_tu.kb        = NULL;
    s_tu.save_lab  = NULL;
    s_tu.cancel_lab = NULL;
    s_tu.edit_idx  = -1;
}

static void editor_cancel_cb(lv_event_t *e)
{
    (void)e;
    editor_close();
}

static void editor_save_cb(lv_event_t *e)
{
    const char *txt = lv_textarea_get_text(s_tu.ta);

    (void)e;
    if (s_tu.edit_idx >= 0) {
        ces_todo_set_text(s_tu.edit_idx, txt);
    } else {
        ces_todo_add(txt);
    }
    editor_close();
}

static lv_obj_t *editor_action(lv_obj_t *parent, lv_event_cb_t cb, int32_t x, int32_t y)
{
    lv_obj_t *btn = lv_button_create(parent);

    lv_obj_remove_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(btn, 172, 38);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_LINE), LV_PART_MAIN);
    lv_obj_set_style_radius(btn, 12, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    return btn;
}

static void editor_open(int idx)
{
    lv_obj_t *btn;

    if (s_tu.ovl != NULL) {
        return;
    }
    s_tu.edit_idx = idx;

    s_tu.ovl = lv_obj_create(lv_layer_top());
    lv_obj_remove_flag(s_tu.ovl, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_tu.ovl, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_tu.ovl, 0, 0);
    lv_obj_set_style_bg_color(s_tu.ovl, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_bg_opa(s_tu.ovl, LV_OPA_60, 0);
    lv_obj_set_style_border_width(s_tu.ovl, 0, 0);
    lv_obj_set_style_pad_all(s_tu.ovl, 0, 0);
    lv_obj_set_style_radius(s_tu.ovl, 0, 0);
    lv_obj_add_event_cb(s_tu.ovl, editor_cancel_cb, LV_EVENT_CLICKED, NULL);

    s_tu.card = lv_obj_create(s_tu.ovl);
    lv_obj_remove_flag(s_tu.card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(s_tu.card, 640, 492);
    lv_obj_center(s_tu.card);
    lv_obj_set_style_bg_color(s_tu.card, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_tu.card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_tu.card, 1, 0);
    lv_obj_set_style_border_color(s_tu.card, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(s_tu.card, 20, 0);
    lv_obj_set_style_pad_all(s_tu.card, 0, 0);

    s_tu.card_title = todo_label(s_tu.card, ces_fonts->sans_20, CES_COLOR_INK);
    lv_label_set_text(s_tu.card_title, ces_str(idx >= 0 ? CES_STR_TODO_EDIT : CES_STR_TODO_NEW));
    lv_obj_set_pos(s_tu.card_title, 32, 20);

    s_tu.ta = lv_textarea_create(s_tu.card);
    lv_obj_set_pos(s_tu.ta, 32, 60);
    lv_obj_set_size(s_tu.ta, 576, 52);
    lv_textarea_set_one_line(s_tu.ta, true);
    lv_textarea_set_max_length(s_tu.ta, TODO_TEXT_MAX - 6);
    lv_obj_set_style_bg_color(s_tu.ta, CES_C(CES_COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_tu.ta, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_tu.ta, 1, 0);
    lv_obj_set_style_border_color(s_tu.ta, CES_C(CES_COLOR_LINE), 0);
    lv_obj_set_style_radius(s_tu.ta, 10, 0);
    lv_obj_set_style_text_font(s_tu.ta, ces_fonts->sans_20, 0);
    lv_obj_set_style_text_color(s_tu.ta, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_pad_left(s_tu.ta, 12, 0);
    lv_obj_set_style_pad_right(s_tu.ta, 12, 0);
    if (idx >= 0) {
        lv_textarea_set_text(s_tu.ta, s_items[idx].text);
    }

    s_tu.kb = lv_keyboard_create(s_tu.card);
    /* The v9 keyboard constructor pins itself with style_align BOTTOM_MID;
     * clear it so set_size/set_pos control the placement. */
    lv_obj_set_style_align(s_tu.kb, LV_ALIGN_DEFAULT, 0);
    lv_obj_set_size(s_tu.kb, 576, 280);
    lv_obj_set_pos(s_tu.kb, 32, 124);
    lv_obj_set_style_bg_opa(s_tu.kb, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_tu.kb, 0, LV_PART_MAIN);
    lv_keyboard_set_textarea(s_tu.kb, s_tu.ta);

    btn = editor_action(s_tu.card, editor_cancel_cb, 32, 438);
    s_tu.cancel_lab = todo_label(btn, ces_fonts->sans_16, CES_COLOR_INK);
    lv_label_set_text(s_tu.cancel_lab, ces_str(CES_STR_WIFI_CANCEL));
    lv_obj_center(s_tu.cancel_lab);

    btn = editor_action(s_tu.card, editor_save_cb, 640 - 32 - 172, 438);
    s_tu.save_lab = todo_label(btn, ces_fonts->sans_16, CES_COLOR_INK);
    lv_label_set_text(s_tu.save_lab, ces_str(CES_STR_TODO_SAVE));
    lv_obj_center(s_tu.save_lab);
}

/***********************************************************
********************public ui functions*********************
***********************************************************/
void ces_todo_ui_create(lv_obj_t *parent)
{
    lv_obj_t *btn;

    s_tu.panel = parent;
    s_tu.edit_idx = -1;

    s_tu.title = todo_label(parent, ces_fonts->serif_30, CES_COLOR_INK);
    lv_obj_set_pos(s_tu.title, TODO_LIST_X, 26);

    s_tu.count = todo_label(parent, ces_fonts->sans_16, CES_COLOR_INK_SOFT);
    lv_obj_set_pos(s_tu.count, TODO_LIST_X, 72);

    btn = editor_action(parent, add_cb, CES_SCREEN_W - TODO_LIST_X - 120, 30);
    lv_obj_set_size(btn, 120, 40);
    lv_obj_set_style_bg_color(btn, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, CES_C(CES_COLOR_ACCENT), LV_PART_MAIN);
    s_tu.add_btn = btn;
    s_tu.add_lab = todo_label(btn, ces_fonts->sans_16, CES_COLOR_ON_ACCENT);
    lv_obj_center(s_tu.add_lab);

    s_tu.list = lv_obj_create(parent);
    lv_obj_set_pos(s_tu.list, TODO_LIST_X, TODO_LIST_Y);
    lv_obj_set_size(s_tu.list, TODO_LIST_W, TODO_LIST_H);
    lv_obj_set_style_bg_opa(s_tu.list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_tu.list, 0, 0);
    lv_obj_set_style_radius(s_tu.list, 0, 0);
    lv_obj_set_style_pad_all(s_tu.list, 0, 0);
    lv_obj_set_scroll_dir(s_tu.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_tu.list, LV_SCROLLBAR_MODE_AUTO);

    s_tu.empty = todo_label(parent, ces_fonts->sans_20, CES_COLOR_INK_FAINT);
    lv_obj_set_pos(s_tu.empty, TODO_LIST_X, TODO_LIST_Y + 140);
    lv_obj_set_width(s_tu.empty, TODO_LIST_W);
    lv_obj_set_style_text_align(s_tu.empty, LV_TEXT_ALIGN_CENTER, 0);

    ui_rebuild();
}

void ces_todo_ui_refresh(void)
{
    if (s_tu.panel == NULL) {
        return;
    }
    lv_label_set_text(s_tu.title, ces_str(CES_STR_MENU_TODO));
    lv_label_set_text(s_tu.add_lab, ces_str(CES_STR_TODO_ADD));
    lv_label_set_text(s_tu.empty, ces_str(CES_STR_TODO_EMPTY));
    if (s_tu.ovl != NULL) {
        lv_label_set_text(s_tu.card_title,
                          ces_str(s_tu.edit_idx >= 0 ? CES_STR_TODO_EDIT : CES_STR_TODO_NEW));
        lv_label_set_text(s_tu.save_lab, ces_str(CES_STR_TODO_SAVE));
        lv_label_set_text(s_tu.cancel_lab, ces_str(CES_STR_WIFI_CANCEL));
    }
    ui_rebuild();
}
