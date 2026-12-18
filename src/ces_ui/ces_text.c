/**
 * @file ces_text.c
 * @brief Text cleaning and the typewriter used for AI captions.
 */

#include "ces_text.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "ces_theme.h"

/***********************************************************
************************macro define************************
***********************************************************/
#define TW_TICK_MS       28
#define TW_CAREL_HOLD_MS 600

/***********************************************************
***********************typedef define***********************
***********************************************************/
typedef struct {
    lv_obj_t   *box;
    lv_obj_t   *label;
    lv_obj_t   *caret;
    char       *raw;
    uint32_t    raw_len;
    uint32_t    raw_cap;
    char       *text;
    uint32_t    text_len;
    uint32_t    text_cap;
    uint32_t    shown;     /* bytes revealed */
    uint32_t    shown_cp;  /* code points revealed */
    bool        fast;
    bool        caret_on;
    uint32_t    typed_at;
    lv_timer_t *timer;
} TW_T;

/***********************************************************
***********************variable define**********************
***********************************************************/
static TW_T s_tw;

/***********************************************************
***********************function define**********************
***********************************************************/
static uint32_t utf8_next(const char *s, uint32_t *len)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t       c = p[0];

    if (c < 0x80) {
        *len = 1;
        return c;
    } else if ((c & 0xE0) == 0xC0) {
        *len = 2;
        return ((c & 0x1F) << 6) | (p[1] & 0x3F);
    } else if ((c & 0xF0) == 0xE0) {
        *len = 3;
        return ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    } else if ((c & 0xF8) == 0xF0) {
        *len = 4;
        return ((c & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
    }
    *len = 1;
    return 0xFFFD;
}

static bool codepoint_ok(uint32_t cp)
{
    if (cp == '\n') {
        return true;
    }
    if (cp == '\t') {
        return true;
    }
    if ((cp >= 0x20) && (cp <= 0x7E)) {
        return true;
    }
    if ((cp >= 0xA0) && (cp <= 0xFF)) {
        return true;
    }
    if ((cp >= 0x2010) && (cp <= 0x2027)) {
        return true;
    }
    if ((cp >= 0x2030) && (cp <= 0x2033)) {
        return true;
    }
    if ((cp == 0x2044) || (cp == 0x20AC) || (cp == 0x2122)) {
        return true;
    }
    if ((cp >= 0x3000) && (cp <= 0x30FF)) {
        return true;
    }
    if ((cp >= 0x4E00) && (cp <= 0x9FFF)) {
        return true;
    }
    if ((cp >= 0xFF00) && (cp <= 0xFFEF)) {
        return true;
    }
    return false;
}

void ces_text_clean(char *dst, uint32_t dst_size, const char *src)
{
    uint32_t out     = 0;
    bool     bol     = true; /* start of line */
    bool     spacing = false;

    if ((dst == NULL) || (dst_size == 0)) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    while ((*src != '\0') && ((out + 8) < dst_size)) {
        const char *line_end = strchr(src, '\n');
        uint32_t    len      = 0;
        uint32_t    cp       = utf8_next(src, &len);

        if (cp == '\r') {
            src++;
            continue;
        }
        if (bol && ((cp == ' ') || (cp == '\t'))) {
            src += len;
            continue;
        }
        /* Fenced code blocks and HTML comments: drop the whole line. */
        if (bol && ((strncmp(src, "```", 3) == 0) || (strncmp(src, "<!--", 4) == 0))) {
            src = (line_end != NULL) ? line_end : (src + strlen(src));
            continue;
        }
        /* Heading markers. */
        if (bol && (cp == '#')) {
            const char *h = src;
            while (*h == '#') {
                h++;
            }
            if ((h - src <= 6) && ((*h == ' ') || (*h == '\t'))) {
                src = h + 1;
                continue;
            }
        }
        /* List bullets become a typographic bullet. */
        if (bol && ((cp == '-') || (cp == '*') || (cp == '+')) && (src[1] == ' ')) {
            dst[out++] = '\xE2';
            dst[out++] = '\x80';
            dst[out++] = '\xA2';
            src += 2;
            bol = false;
            continue;
        }
        /* Emphasis and inline code markup. */
        if ((strncmp(src, "**", 2) == 0) || (strncmp(src, "__", 2) == 0)) {
            src += 2;
            continue;
        }
        if (cp == '`') {
            src += len;
            continue;
        }
        /* Markdown link: keep the label, drop the target. */
        if (cp == '[') {
            const char *close = strchr(src, ']');
            if ((close != NULL) && (close[1] == '(')) {
                const char *end = strchr(close + 2, ')');
                if ((end != NULL) && ((uint32_t)(close - src) < 256)) {
                    uint32_t n = (uint32_t)(close - src - 1);
                    if (out + n + 1 < dst_size) {
                        memcpy(&dst[out], src + 1, n);
                        out += n;
                    }
                    src = end + 1;
                    bol = false;
                    continue;
                }
            }
        }
        /* HTML tags such as <br> or <b>. */
        if (cp == '<') {
            const char *end = strchr(src, '>');
            if ((end != NULL) && ((uint32_t)(end - src) <= 12) &&
                (isalnum((unsigned char)src[1]) || (src[1] == '/'))) {
                src = end + 1;
                continue;
            }
        }

        if ((cp == ' ') || (cp == '\t')) {
            if (spacing) {
                src += len;
                continue;
            }
            spacing = true;
            cp      = ' ';
            len     = 1;
        } else {
            spacing = false;
        }
        if (cp == '\n') {
            if (bol) {
                src += len;
                continue;
            }
            bol     = true;
            spacing = false;
        } else {
            bol = false;
        }

        if (codepoint_ok(cp)) {
            if (cp == '\n') {
                dst[out++] = '\n';
            } else {
                memcpy(&dst[out], src, len);
                out += len;
            }
        }
        src += len;
    }
    dst[out] = '\0';
}

static bool buf_reserve(char **buf, uint32_t *cap, uint32_t need)
{
    char     *nb;
    uint32_t  ncap = (*cap == 0) ? 512 : *cap;

    while (ncap < need) {
        ncap *= 2;
    }
    if (ncap == *cap) {
        return true;
    }
    nb = (char *)realloc(*buf, ncap);
    if (nb == NULL) {
        return false;
    }
    *buf = nb;
    *cap = ncap;
    return true;
}

static void tw_refresh(TW_T *w)
{
    lv_point_t pos;
    char       saved = '\0';
    int32_t    lh, bh, ly;
    uint32_t   now = lv_tick_get();
    bool       busy;

    if (w->label == NULL) {
        return;
    }

    busy = (w->text != NULL) && (w->shown < w->text_len);
    if (w->text != NULL) {
        saved             = w->text[w->shown];
        w->text[w->shown] = '\0';
    }
    lv_label_set_text(w->label, (w->text != NULL) ? w->text : "");
    if (w->text != NULL) {
        w->text[w->shown] = saved;
    }

    lv_obj_update_layout(w->label);
    lh = lv_obj_get_height(w->label);
    bh = lv_obj_get_height(w->box);
    ly = (lh > bh) ? (bh - lh) : 0;
    lv_obj_set_y(w->label, ly);

    lv_label_get_letter_pos(w->label, w->shown_cp, &pos);
    lv_obj_set_pos(w->caret, lv_obj_get_x(w->label) + pos.x - 1, ly + pos.y + 4);
    lv_obj_set_size(w->caret, 3, lv_font_get_line_height(ces_fonts->serif_30) - 10);

    if (busy) {
        w->typed_at = now;
    }
    if (w->caret_on && ((now / 480) % 2 == 0) && (busy || (w->text_len == 0) || (now - w->typed_at < TW_CAREL_HOLD_MS))) {
        lv_obj_remove_flag(w->caret, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(w->caret, LV_OBJ_FLAG_HIDDEN);
    }
}

static void tw_timer_cb(lv_timer_t *timer)
{
    TW_T    *w = &s_tw;
    uint32_t i, step;

    (void)timer;
    if (w->shown >= w->text_len) {
        tw_refresh(w);
        return;
    }
    step = 1 + (w->text_len - w->shown) / (w->fast ? 8 : 48);
    for (i = 0; (i < step) && (w->shown < w->text_len); i++) {
        uint32_t len = 0;
        utf8_next(&w->text[w->shown], &len);
        w->shown += (len == 0) ? 1 : len;
        w->shown_cp++;
    }
    tw_refresh(w);
}

/***********************************************************
********************public function*************************
***********************************************************/
lv_obj_t *ces_typewriter_create(lv_obj_t *parent)
{
    TW_T *w = &s_tw;

    memset(w, 0, sizeof(*w));

    w->box = lv_obj_create(parent);
    lv_obj_remove_flag(w->box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(w->box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(w->box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(w->box, 0, 0);
    lv_obj_set_style_pad_all(w->box, 0, 0);
    lv_obj_set_style_radius(w->box, 0, 0);

    w->label = lv_label_create(w->box);
    lv_label_set_long_mode(w->label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(w->label, "");
    lv_obj_set_width(w->label, lv_pct(100));
    lv_obj_set_style_text_font(w->label, ces_fonts->serif_30, 0);
    lv_obj_set_style_text_color(w->label, CES_C(CES_COLOR_INK), 0);
    lv_obj_set_style_text_align(w->label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(w->label, 4, 0);
    lv_obj_set_pos(w->label, 0, 0);

    w->caret = lv_obj_create(w->box);
    lv_obj_remove_flag(w->caret, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(w->caret, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(w->caret, CES_C(CES_COLOR_ACCENT), 0);
    lv_obj_set_style_bg_opa(w->caret, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(w->caret, 0, 0);
    lv_obj_set_style_radius(w->caret, 1, 0);
    lv_obj_set_style_pad_all(w->caret, 0, 0);
    lv_obj_add_flag(w->caret, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(w->caret, 3, 22);

    w->timer = lv_timer_create(tw_timer_cb, TW_TICK_MS, NULL);
    return w->box;
}

void ces_typewriter_reset(lv_obj_t *tw)
{
    TW_T *w = &s_tw;

    (void)tw;
    w->raw_len = w->text_len = w->shown = w->shown_cp = 0;
    if (w->text != NULL) {
        w->text[0] = '\0';
    }
    w->fast = false;
    tw_refresh(w);
}

void ces_typewriter_push(lv_obj_t *tw, const char *utf8)
{
    TW_T    *w = &s_tw;
    uint32_t n;

    (void)tw;
    if ((utf8 == NULL) || (utf8[0] == '\0')) {
        return;
    }
    n = strlen(utf8);
    if (!buf_reserve(&w->raw, &w->raw_cap, w->raw_len + n + 1)) {
        return;
    }
    memcpy(&w->raw[w->raw_len], utf8, n);
    w->raw_len += n;
    w->raw[w->raw_len] = '\0';

    if (!buf_reserve(&w->text, &w->text_cap, w->raw_len + 8)) {
        return;
    }
    ces_text_clean(w->text, w->text_cap, w->raw);
    w->text_len = strlen(w->text);
}

void ces_typewriter_flush(lv_obj_t *tw)
{
    (void)tw;
    s_tw.fast = true;
}

void ces_typewriter_set_caret(lv_obj_t *tw, bool on)
{
    (void)tw;
    s_tw.caret_on = on;
}
