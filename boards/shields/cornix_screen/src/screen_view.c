/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#include "screen_view.h"

#include <stdio.h>
#include <string.h>

#include "screen_fonts.h"
#include "screen_text.h"

#define COLOR_BG lv_color_hex(0x0B0B0B)
#define COLOR_FG lv_color_hex(0xEFEFEF)
#define COLOR_DIM lv_color_hex(0xB3B3B3)
#define COLOR_ALERT lv_color_hex(0xFF6B5A)
#define COLOR_GRAY lv_color_hex(0x5F5E5A)
#define COLOR_PRIVATE_BG lv_color_hex(0x185FA5)
#define COLOR_PRIVATE_FG lv_color_hex(0xFFFFFF)
#define COLOR_WORK_BG lv_color_hex(0xFAC775)
#define COLOR_WORK_FG lv_color_hex(0x412402)

#define MAX_ROWS (1 + CORNIX_LINK_EP_BLE_MAX)

/* Sizes as percentages of the short side (S) or the height (H) of the display. */
/* The margin also keeps text out of the right 2 mm, which an unfolded iPhone Duo in a 2 mm case can cover when the screen
 * sits in the keyboard case: 6% of 240 px = 14 px = 2.1 mm on the 2.4 inch panel. Do not go below 2 mm. */
#define PAD_PCT_S 6
#define BAND_PCT_H 28
#define TOP_PCT_S 11
#define LAYER_PCT_S 14
#define BATTERY_PCT_S 12
#define OS_PCT_S 10
#define FOOTER_PCT_S 11

struct row {
    lv_obj_t *box;
    lv_obj_t *name;
    lv_obj_t *mark;
};

struct screen_view {
    const struct screen_table *table;
    int32_t w, h, pad;
    struct screen_state last;
    bool has_last;

    lv_obj_t *page_main, *page_pick, *page_wait;

    /* main page */
    lv_obj_t *transport, *layout, *band, *host_name, *os, *layer, *bat_left, *bat_right;
    const lv_font_t *os_font;
    int32_t band_h, name_max_h;
    char layer_buf[40];
    char host_buf[24];

    /* list page */
    struct row rows[MAX_ROWS];
    int row_count;
    int32_t row_w, row_h;

    /* waiting page */
    lv_obj_t *wait_label;
};

static int32_t pct(int32_t base, int32_t p) { return base * p / 100; }

static lv_obj_t *plain(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, lv_color_t color, const lv_font_t *font) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_color(l, color, 0);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    return l;
}

static void flex(lv_obj_t *o, lv_flex_flow_t flow, lv_flex_align_t main, lv_flex_align_t cross) {
    lv_obj_set_flex_flow(o, flow);
    lv_obj_set_flex_align(o, main, cross, cross);
}

static void show(lv_obj_t *o, bool on) {
    if (on) {
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

/* The widest of the given strings is what the font has to fit. */
static const lv_font_t *font_for_set(const char *const *texts, int n, int32_t max_w, int32_t max_h) {
    const lv_font_t *font = screen_font_for_height(max_h);
    for (int i = 0; i < n; i++) {
        const lv_font_t *f = screen_font_fit(texts[i], max_w, max_h);
        if (lv_font_get_line_height(f) < lv_font_get_line_height(font)) {
            font = f;
        }
    }
    return font;
}

static const struct screen_host *host_for(const struct screen_view *v, uint8_t ep, char *buf, size_t n,
                                          struct screen_host *tmp) {
    const struct screen_table *t = v->table;
    tmp->kind = SCREEN_KIND_PRIVATE;
    tmp->name = NULL;
    if (ep == CORNIX_LINK_EP_USB) {
        if (t->usb.name) {
            return &t->usb;
        }
        tmp->name = SCREEN_TXT_USB;
    } else if (ep >= CORNIX_LINK_EP_BLE(0) && ep < CORNIX_LINK_EP_USB) {
        int profile = ep - CORNIX_LINK_EP_BLE(0);
        if (profile < t->ble_count && t->ble[profile].name) {
            return &t->ble[profile];
        }
        snprintf(buf, n, "BLE %d", profile);
        tmp->name = buf;
    } else {
        tmp->name = SCREEN_TXT_NONE;
    }
    return tmp;
}

static lv_color_t kind_bg(uint8_t kind) {
    return kind == SCREEN_KIND_WORK ? COLOR_WORK_BG : COLOR_PRIVATE_BG;
}

static lv_color_t kind_fg(uint8_t kind) {
    return kind == SCREEN_KIND_WORK ? COLOR_WORK_FG : COLOR_PRIVATE_FG;
}

/* ---- creation ---- */

static void create_main(struct screen_view *v, lv_obj_t *root) {
    int32_t S = v->w < v->h ? v->w : v->h;
    int32_t inner_w = v->w - 2 * v->pad;

    v->page_main = plain(root);
    lv_obj_set_size(v->page_main, v->w, v->h);
    lv_obj_set_style_pad_ver(v->page_main, v->pad, 0);
    flex(v->page_main, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);

    /* top row: transport on the left, US/JIS on the right */
    const char *top_texts[] = {SCREEN_TXT_BLUETOOTH, SCREEN_TXT_USB, SCREEN_TXT_NONE};
    const char *lay_texts[] = {SCREEN_TXT_US, SCREEN_TXT_JIS};
    const lv_font_t *top_font = font_for_set(top_texts, 3, inner_w * 6 / 10, pct(S, TOP_PCT_S));
    lv_obj_t *top = plain(v->page_main);
    lv_obj_set_size(top, v->w, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(top, v->pad, 0);
    flex(top, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER);
    v->transport = label(top, COLOR_DIM, top_font);
    lv_label_set_long_mode(v->transport, LV_LABEL_LONG_MODE_CLIP);
    v->layout = label(top, COLOR_DIM,
                      font_for_set(lay_texts, 2, inner_w * 3 / 10, pct(S, TOP_PCT_S)));
    lv_label_set_long_mode(v->layout, LV_LABEL_LONG_MODE_CLIP);

    /* band: edge to edge */
    const char *os_texts[] = {SCREEN_TXT_OS_LINUX, SCREEN_TXT_OS_WINDOWS, SCREEN_TXT_OS_MAC,
                              SCREEN_TXT_NOT_CONNECTED};
    v->os_font = font_for_set(os_texts, 4, inner_w, pct(S, OS_PCT_S));
    v->band_h = pct(v->h, BAND_PCT_H);
    int32_t band_pad = v->pad / 2;
    v->name_max_h = v->band_h - lv_font_get_line_height(v->os_font) - 2 * band_pad;
    v->band = plain(v->page_main);
    lv_obj_set_size(v->band, v->w, v->band_h);
    lv_obj_set_style_bg_opa(v->band, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(v->band, band_pad, 0);
    lv_obj_set_style_pad_hor(v->band, v->pad, 0);
    flex(v->band, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    v->host_name = label(v->band, COLOR_FG, v->os_font);
    lv_obj_set_width(v->host_name, inner_w);
    lv_obj_set_style_text_align(v->host_name, LV_TEXT_ALIGN_CENTER, 0);
    v->os = label(v->band, COLOR_FG, v->os_font);
    lv_obj_set_width(v->os, inner_w);
    lv_obj_set_style_text_align(v->os, LV_TEXT_ALIGN_CENTER, 0);

    /* layer name */
    v->layer = label(v->page_main, COLOR_FG, v->os_font);
    lv_obj_set_width(v->layer, v->w);
    lv_obj_set_style_pad_hor(v->layer, v->pad, 0);
    lv_obj_set_style_text_align(v->layer, LV_TEXT_ALIGN_CENTER, 0);

    /* batteries */
    const char *bat_texts[] = {SCREEN_TXT_LEFT " 100%", SCREEN_TXT_RIGHT " 100%"};
    const lv_font_t *bat_font = font_for_set(bat_texts, 2, inner_w * 45 / 100, pct(S, BATTERY_PCT_S));
    lv_obj_t *bat = plain(v->page_main);
    lv_obj_set_size(bat, v->w, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(bat, v->pad, 0);
    flex(bat, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER);
    v->bat_left = label(bat, COLOR_FG, bat_font);
    lv_label_set_long_mode(v->bat_left, LV_LABEL_LONG_MODE_CLIP);
    v->bat_right = label(bat, COLOR_FG, bat_font);
    lv_label_set_long_mode(v->bat_right, LV_LABEL_LONG_MODE_CLIP);
}

static void create_pick(struct screen_view *v, lv_obj_t *root) {
    int32_t S = v->w < v->h ? v->w : v->h;
    int32_t inner_w = v->w - 2 * v->pad;
    int rows = 1 + (v->table->ble_count < CORNIX_LINK_EP_BLE_MAX ? v->table->ble_count
                                                                : CORNIX_LINK_EP_BLE_MAX);
    v->row_count = rows;

    v->page_pick = plain(root);
    lv_obj_set_size(v->page_pick, v->w, v->h);
    lv_obj_set_style_pad_ver(v->page_pick, v->pad, 0);
    flex(v->page_pick, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);

    const lv_font_t *footer_font = screen_font_fit(SCREEN_TXT_RELEASE, inner_w, pct(S, FOOTER_PCT_S));
    int32_t footer_h = lv_font_get_line_height(footer_font);
    v->row_h = (v->h - 2 * v->pad - footer_h - v->pad / 2) / rows;
    v->row_w = v->w;

    lv_obj_t *list = plain(v->page_pick);
    lv_obj_set_size(list, v->w, v->row_h * rows);
    flex(list, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    const char *mark_text[] = {SCREEN_TXT_CURRENT};
    int32_t row_pad = v->pad / 2;
    int32_t line_max = v->row_h - 2 * (v->row_h / 12);
    /* The mark is a hint, smaller than the names so they get the room. */
    const lv_font_t *mark_font = font_for_set(mark_text, 1, v->w / 4, line_max * 3 / 4);
    int32_t mark_w = lv_text_get_width(SCREEN_TXT_CURRENT, (uint32_t)strlen(SCREEN_TXT_CURRENT), mark_font, 0);
    for (int i = 0; i < rows; i++) {
        struct row *r = &v->rows[i];
        r->box = plain(list);
        lv_obj_set_size(r->box, v->w, v->row_h);
        lv_obj_set_style_pad_hor(r->box, v->pad, 0);
        lv_obj_set_style_pad_gap(r->box, row_pad, 0);
        lv_obj_set_style_bg_opa(r->box, LV_OPA_COVER, 0);
        flex(r->box, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER);
        r->name = label(r->box, COLOR_FG, screen_font_for_height(line_max));
        lv_obj_set_width(r->name, inner_w - mark_w - row_pad);
        r->mark = label(r->box, COLOR_DIM, mark_font);
        lv_label_set_long_mode(r->mark, LV_LABEL_LONG_MODE_CLIP);
        lv_label_set_text(r->mark, SCREEN_TXT_CURRENT);
    }

    lv_obj_t *footer = label(v->page_pick, COLOR_DIM, footer_font);
    lv_obj_set_width(footer, v->w);
    lv_obj_set_style_pad_hor(footer, v->pad, 0);
    lv_obj_set_style_text_align(footer, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(footer, SCREEN_TXT_RELEASE);
}

static void create_wait(struct screen_view *v, lv_obj_t *root) {
    int32_t inner_w = v->w - 2 * v->pad;
    v->page_wait = plain(root);
    lv_obj_set_size(v->page_wait, v->w, v->h);

    /* The biggest size at which the message needs at most two lines and stays inside the page. */
    const lv_font_t *font = screen_font_for_height(v->h / 12);
    for (int32_t max_h = v->h / 6; max_h >= 1; max_h--) {
        const lv_font_t *f = screen_font_for_height(max_h);
        lv_point_t size;
        lv_text_get_size(&size, SCREEN_TXT_WAITING, f, 0, 0, inner_w, LV_TEXT_FLAG_NONE);
        if (size.y <= 2 * lv_font_get_line_height(f) && size.y <= v->h / 2) {
            font = f;
            break;
        }
    }
    v->wait_label = label(v->page_wait, COLOR_DIM, font);
    lv_label_set_long_mode(v->wait_label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(v->wait_label, inner_w);
    lv_obj_set_style_text_align(v->wait_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(v->wait_label, SCREEN_TXT_WAITING);
    lv_obj_align(v->wait_label, LV_ALIGN_CENTER, 0, 0);
}

struct screen_view *screen_view_create(lv_obj_t *parent, const struct screen_table *table) {
    struct screen_view *v = lv_zalloc(sizeof(*v));
    if (!v) {
        return NULL;
    }
    lv_display_t *disp = lv_obj_get_display(parent);
    v->table = table;
    v->w = lv_display_get_horizontal_resolution(disp);
    v->h = lv_display_get_vertical_resolution(disp);
    int32_t S = v->w < v->h ? v->w : v->h;
    v->pad = pct(S, PAD_PCT_S);

    lv_obj_t *root = plain(parent);
    lv_obj_set_size(root, v->w, v->h);
    lv_obj_set_style_bg_color(root, COLOR_BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    create_main(v, root);
    create_pick(v, root);
    create_wait(v, root);
    show(v->page_main, false);
    show(v->page_pick, false);
    show(v->page_wait, true);
    return v;
}

/* ---- update ---- */

static bool same(const struct screen_state *a, const struct screen_state *b) {
    return a->waiting == b->waiting && a->endpoint == b->endpoint && a->candidate == b->candidate &&
           a->connected == b->connected && a->os == b->os && a->has_layout == b->has_layout &&
           a->jis == b->jis && a->layer == b->layer && a->battery_left == b->battery_left &&
           a->battery_right == b->battery_right;
}

static void set_battery(lv_obj_t *l, const char *side, int percent) {
    char buf[16];
    if (percent < 0) {
        snprintf(buf, sizeof(buf), "%s %s", side, SCREEN_TXT_NONE);
    } else {
        snprintf(buf, sizeof(buf), "%s %d%%", side, percent > 100 ? 100 : percent);
    }
    lv_label_set_text(l, buf);
    lv_obj_set_style_text_color(
        l, percent >= 0 && percent <= SCREEN_BATTERY_LOW_PERCENT ? COLOR_ALERT : COLOR_FG, 0);
}

static void update_main(struct screen_view *v, const struct screen_state *s) {
    struct screen_host tmp;
    const struct screen_host *host = host_for(v, s->endpoint, v->host_buf, sizeof(v->host_buf), &tmp);
    int32_t inner_w = v->w - 2 * v->pad;

    lv_label_set_text(v->transport, s->endpoint == CORNIX_LINK_EP_USB    ? SCREEN_TXT_USB
                                    : s->endpoint == CORNIX_LINK_EP_NONE ? SCREEN_TXT_NONE
                                                                         : SCREEN_TXT_BLUETOOTH);
    show(v->layout, s->has_layout);
    lv_label_set_text(v->layout, s->jis ? SCREEN_TXT_JIS : SCREEN_TXT_US);

    bool up = s->connected && s->endpoint != CORNIX_LINK_EP_NONE;
    lv_obj_set_style_bg_color(v->band, up ? kind_bg(host->kind) : COLOR_GRAY, 0);
    lv_color_t fg = up ? kind_fg(host->kind) : COLOR_FG;
    lv_obj_set_style_text_font(v->host_name, screen_font_fit(host->name, inner_w, v->name_max_h), 0);
    lv_obj_set_style_text_color(v->host_name, fg, 0);
    lv_label_set_text(v->host_name, host->name);

    const char *os = NULL;
    if (!up) {
        os = SCREEN_TXT_NOT_CONNECTED;
    } else if (s->os == CORNIX_LINK_OS_LIN) {
        os = SCREEN_TXT_OS_LINUX;
    } else if (s->os == CORNIX_LINK_OS_WIN) {
        os = SCREEN_TXT_OS_WINDOWS;
    } else if (s->os == CORNIX_LINK_OS_MAC) {
        os = SCREEN_TXT_OS_MAC;
    }
    show(v->os, os != NULL);
    if (os) {
        lv_label_set_text(v->os, os);
        lv_obj_set_style_text_color(v->os, fg, 0);
    }

    const char *layer = NULL;
    if (s->layer >= 0 && s->layer < v->table->layer_count && v->table->layers[s->layer]) {
        layer = v->table->layers[s->layer];
    } else {
        snprintf(v->layer_buf, sizeof(v->layer_buf), "Layer %d", s->layer);
        layer = v->layer_buf;
    }
    int32_t layer_h = pct(v->h < v->w ? v->h : v->w, LAYER_PCT_S);
    const lv_font_t *layer_font = screen_font_fit(layer, inner_w, layer_h);
    lv_obj_set_style_text_font(v->layer, layer_font, 0);
    /* Too long even in the smallest size: take a second line rather than cut it. */
    lv_label_set_long_mode(v->layer, lv_text_get_width(layer, (uint32_t)strlen(layer), layer_font, 0) > inner_w
                                         ? LV_LABEL_LONG_MODE_WRAP
                                         : LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(v->layer, layer);

    set_battery(v->bat_left, SCREEN_TXT_LEFT, s->battery_left);
    set_battery(v->bat_right, SCREEN_TXT_RIGHT, s->battery_right);
}

static void update_pick(struct screen_view *v, const struct screen_state *s) {
    /* One size for the whole list: the smallest any of the names needs. */
    int32_t max_h = v->row_h - 2 * (v->row_h / 12);
    const lv_font_t *font = screen_font_for_height(max_h);
    for (int i = 0; i < v->row_count; i++) {
        uint8_t ep = i == 0 ? CORNIX_LINK_EP_USB : CORNIX_LINK_EP_BLE(i - 1);
        char buf[24];
        struct screen_host tmp;
        const struct screen_host *host = host_for(v, ep, buf, sizeof(buf), &tmp);
        const lv_font_t *f = screen_font_fit(host->name, lv_obj_get_width(v->rows[i].name), max_h);
        if (lv_font_get_line_height(f) < lv_font_get_line_height(font)) {
            font = f;
        }
    }
    for (int i = 0; i < v->row_count; i++) {
        struct row *r = &v->rows[i];
        uint8_t ep = i == 0 ? CORNIX_LINK_EP_USB : CORNIX_LINK_EP_BLE(i - 1);
        char buf[24];
        struct screen_host tmp;
        const struct screen_host *host = host_for(v, ep, buf, sizeof(buf), &tmp);
        bool picked = ep == s->candidate;

        lv_obj_set_style_bg_color(r->box, picked ? kind_bg(host->kind) : COLOR_BG, 0);
        lv_obj_set_style_text_color(r->name, picked ? kind_fg(host->kind) : COLOR_FG, 0);
        lv_obj_set_style_text_color(r->mark, picked ? kind_fg(host->kind) : COLOR_DIM, 0);
        lv_obj_set_style_text_font(r->name, font, 0);
        lv_label_set_text(r->name, host->name);
        show(r->mark, ep == s->endpoint);
    }
}

void screen_view_update(struct screen_view *v, const struct screen_state *s) {
    if (v->has_last && same(&v->last, s)) {
        return;
    }
    v->last = *s;
    v->has_last = true;

    bool pick = !s->waiting && s->candidate != CORNIX_LINK_EP_NONE;
    if (!s->waiting) {
        update_main(v, s);
        update_pick(v, s);
    }
    show(v->page_wait, s->waiting);
    show(v->page_main, !s->waiting && !pick);
    show(v->page_pick, pick);
}
