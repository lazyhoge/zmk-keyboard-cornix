/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Host-side test of the status screen: draws the view (boards/shields/cornix_screen/src/screen_view.c) with LVGL
 * into a memory display, at several resolutions and states, and
 *   - checks that no text is wider or higher than the label that holds it, that every part lies inside its parent,
 *     and that parts of one parent do not overlap;
 *   - writes the pictures as PNG (see run.sh for where);
 *   - checks the advertisement -> state mapping and the encode/decode of cornix/screen_link.h.
 * Exit status is non-zero on any failure.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <lvgl.h>

#include "cornix/screen_link.h"
#include "screen_adv.h"
#include "screen_view.h"

static int failures;
#define FAIL(...)                                                                                  \
    do {                                                                                           \
        failures++;                                                                                \
        printf("FAIL: ");                                                                          \
        printf(__VA_ARGS__);                                                                       \
        printf("\n");                                                                              \
    } while (0)

/* ---- PNG (stored deflate: no zlib needed) ---- */

static uint32_t crc_table[256];

static void crc_init(void) {
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++) {
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        crc_table[n] = c;
    }
}

static uint32_t crc_update(uint32_t crc, const uint8_t *buf, size_t len) {
    uint32_t c = crc;
    for (size_t i = 0; i < len; i++) {
        c = crc_table[(c ^ buf[i]) & 0xFF] ^ (c >> 8);
    }
    return c;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len) {
    uint8_t head[8];
    put32(head, len);
    memcpy(head + 4, type, 4);
    fwrite(head, 1, 8, f);
    if (len) {
        fwrite(data, 1, len, f);
    }
    uint32_t crc = crc_update(0xFFFFFFFFu, (const uint8_t *)type, 4);
    crc = crc_update(crc, data, len) ^ 0xFFFFFFFFu;
    uint8_t tail[4];
    put32(tail, crc);
    fwrite(tail, 1, 4, f);
}

/* argb: w*h pixels, bytes B,G,R,X (LV_COLOR_FORMAT_XRGB8888 on a little-endian host) */
static void write_png(const char *path, const uint8_t *argb, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        FAIL("cannot write %s", path);
        return;
    }
    size_t raw_len = (size_t)h * (1 + (size_t)w * 3);
    uint8_t *raw = malloc(raw_len);
    uint8_t *p = raw;
    for (int y = 0; y < h; y++) {
        *p++ = 0;
        for (int x = 0; x < w; x++) {
            const uint8_t *s = argb + ((size_t)y * w + x) * 4;
            *p++ = s[2];
            *p++ = s[1];
            *p++ = s[0];
        }
    }
    size_t blocks = (raw_len + 65534) / 65535;
    size_t z_len = 2 + raw_len + blocks * 5 + 4;
    uint8_t *z = malloc(z_len);
    size_t o = 0;
    z[o++] = 0x78;
    z[o++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t pos = 0; pos < raw_len;) {
        size_t n = raw_len - pos > 65535 ? 65535 : raw_len - pos;
        z[o++] = pos + n == raw_len;
        z[o++] = n & 0xFF;
        z[o++] = n >> 8;
        z[o++] = ~n & 0xFF;
        z[o++] = (~n >> 8) & 0xFF;
        memcpy(z + o, raw + pos, n);
        for (size_t i = 0; i < n; i++) {
            a = (a + raw[pos + i]) % 65521;
            b = (b + a) % 65521;
        }
        o += n;
        pos += n;
    }
    put32(z + o, (b << 16) | a);
    o += 4;

    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13];
    put32(ihdr, w);
    put32(ihdr + 4, h);
    ihdr[8] = 8;
    ihdr[9] = 2;
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", z, (uint32_t)o);
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(raw);
    free(z);
}

/* ---- the table the view draws (the same names as config/cornix_screen.overlay, plus a very long layer) ---- */

static const struct screen_host ble_hosts[] = {
    {"主力機", SCREEN_KIND_PRIVATE},
    {"Fold5", SCREEN_KIND_PRIVATE},
    {"職場ノート", SCREEN_KIND_WORK},
    {"職場の開発機", SCREEN_KIND_WORK},
    {"Mac", SCREEN_KIND_PRIVATE},
};
static const char *const layer_names[] = {"Base",    "Onishi",  "num",     "Symbols",
                                          "Navi",    "Mouse",   "Adjust",  "appswin",
                                          "layer_8", "Gaming Navigation Pad"};
static const struct screen_table table = {
    .usb = {"USB", SCREEN_KIND_PRIVATE},
    .ble = ble_hosts,
    .ble_count = 5,
    .layers = layer_names,
    .layer_count = 10,
};

struct scene {
    const char *name;
    struct screen_state st;
};

static struct screen_state base_state(void) {
    return (struct screen_state){.endpoint = CORNIX_LINK_EP_BLE(0),
                                 .connected = true,
                                 .os = CORNIX_LINK_OS_LIN,
                                 .has_layout = true,
                                 .layer = 0,
                                 .battery_left = 82,
                                 .battery_right = 76};
}

static void make_scenes(struct scene *s, int *n) {
    int i = 0;
    s[i] = (struct scene){"01-private", base_state()};
    i++;
    s[i] = (struct scene){"02-work", base_state()};
    s[i].st.endpoint = CORNIX_LINK_EP_BLE(2);
    s[i].st.os = CORNIX_LINK_OS_WIN;
    s[i].st.layer = 3;
    i++;
    s[i] = (struct scene){"03-long-name", base_state()};
    s[i].st.endpoint = CORNIX_LINK_EP_BLE(3);
    s[i].st.layer = 4;
    s[i].st.jis = true;
    i++;
    s[i] = (struct scene){"04-not-connected", base_state()};
    s[i].st.endpoint = CORNIX_LINK_EP_BLE(1);
    s[i].st.connected = false;
    i++;
    s[i] = (struct scene){"05-picking", base_state()};
    s[i].st.candidate = CORNIX_LINK_EP_BLE(3);
    i++;
    s[i] = (struct scene){"06-waiting", base_state()};
    s[i].st.waiting = true;
    i++;
    s[i] = (struct scene){"07-low-battery", base_state()};
    s[i].st.endpoint = CORNIX_LINK_EP_BLE(4);
    s[i].st.os = CORNIX_LINK_OS_MAC;
    s[i].st.battery_left = 15;
    s[i].st.battery_right = SCREEN_BATTERY_UNKNOWN;
    i++;
    s[i] = (struct scene){"08-longest-layer", base_state()};
    s[i].st.layer = 9;
    s[i].st.battery_left = 100;
    s[i].st.battery_right = 100;
    i++;
    s[i] = (struct scene){"09-usb-picking-usb", base_state()};
    s[i].st.endpoint = CORNIX_LINK_EP_USB;
    s[i].st.candidate = CORNIX_LINK_EP_USB;
    i++;
    s[i] = (struct scene){"10-plain-prospector", base_state()};
    s[i].st.has_layout = false;
    s[i].st.os = CORNIX_LINK_OS_UNKNOWN;
    i++;
    *n = i;
}

/* ---- the checks ---- */

static bool inside(const lv_area_t *in, const lv_area_t *out) {
    return in->x1 >= out->x1 && in->y1 >= out->y1 && in->x2 <= out->x2 && in->y2 <= out->y2;
}

static bool overlap(const lv_area_t *a, const lv_area_t *b) {
    return a->x1 <= b->x2 && b->x1 <= a->x2 && a->y1 <= b->y2 && b->y1 <= a->y2;
}

static const char *describe(lv_obj_t *o, char *buf, size_t n) {
    if (lv_obj_check_type(o, &lv_label_class)) {
        snprintf(buf, n, "label \"%s\"", lv_label_get_text(o));
    } else {
        snprintf(buf, n, "obj %dx%d", (int)lv_obj_get_width(o), (int)lv_obj_get_height(o));
    }
    return buf;
}

static void check_tree(lv_obj_t *o, const char *where) {
    char a[96], b[96];
    lv_area_t box;
    lv_obj_get_coords(o, &box);

    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *text = lv_label_get_text(o);
        const lv_font_t *font = lv_obj_get_style_text_font(o, LV_PART_MAIN);
        bool wrap = lv_label_get_long_mode(o) == LV_LABEL_LONG_MODE_WRAP;
        int32_t cw = lv_obj_get_content_width(o);
        int32_t ch = lv_obj_get_content_height(o);
        lv_point_t size;
        lv_text_get_size(&size, text, font, 0, 0, wrap ? cw : LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x > cw || size.y > ch) {
            FAIL("%s: %s needs %dx%d but its box is %dx%d", where, describe(o, a, sizeof a), (int)size.x,
                 (int)size.y, (int)cw, (int)ch);
        }
    }

    uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) {
            continue;
        }
        lv_area_t ca;
        lv_obj_get_coords(c, &ca);
        if (!inside(&ca, &box)) {
            FAIL("%s: %s (%d,%d)-(%d,%d) sticks out of its parent (%d,%d)-(%d,%d)", where,
                 describe(c, a, sizeof a), (int)ca.x1, (int)ca.y1, (int)ca.x2, (int)ca.y2, (int)box.x1,
                 (int)box.y1, (int)box.x2, (int)box.y2);
        }
        for (uint32_t j = i + 1; j < n; j++) {
            lv_obj_t *d = lv_obj_get_child(o, j);
            if (lv_obj_has_flag(d, LV_OBJ_FLAG_HIDDEN)) {
                continue;
            }
            lv_area_t da;
            lv_obj_get_coords(d, &da);
            if (overlap(&ca, &da)) {
                FAIL("%s: %s and %s overlap", where, describe(c, a, sizeof a), describe(d, b, sizeof b));
            }
        }
        check_tree(c, where);
    }
}

/* ---- rendering ---- */

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px) {
    (void)area;
    (void)px;
    lv_display_flush_ready(disp);
}

static uint32_t tick;
static uint32_t tick_cb(void) { return tick += 20; }

struct size {
    int w, h;
};

#define MAX_SCENES 16

int main(int argc, char **argv) {
    const char *out = argc > 1 ? argv[1] : NULL;
    crc_init();
    lv_init();
    lv_tick_set_cb(tick_cb);

    static const struct size sizes[] = {{240, 320}, {320, 240}, {172, 320}, {320, 480}, {360, 640}};
    struct scene scenes[MAX_SCENES];
    int nscenes;
    make_scenes(scenes, &nscenes);

    /* the sheet of the 240x320 scenes */
    const int gutter = 8, cols = 5;
    int rows = (nscenes + cols - 1) / cols;
    int sheet_w = cols * (240 + gutter) + gutter, sheet_h = rows * (320 + gutter) + gutter;
    uint8_t *sheet = calloc((size_t)sheet_w * sheet_h, 4);
    for (size_t i = 0; i < (size_t)sheet_w * sheet_h; i++) {
        memcpy(sheet + i * 4, (uint8_t[]){0x40, 0x40, 0x40, 0xFF}, 4);
    }

    for (size_t r = 0; r < sizeof(sizes) / sizeof(sizes[0]); r++) {
        int w = sizes[r].w, h = sizes[r].h;
        lv_display_t *disp = lv_display_create(w, h);
        uint8_t *buf = malloc((size_t)w * h * 4);
        lv_display_set_color_format(disp, LV_COLOR_FORMAT_XRGB8888);
        lv_display_set_buffers(disp, buf, NULL, (uint32_t)w * h * 4, LV_DISPLAY_RENDER_MODE_DIRECT);
        lv_display_set_flush_cb(disp, flush_cb);
        lv_display_set_default(disp);

        lv_obj_t *scr = lv_screen_active();
        struct screen_view *view = screen_view_create(scr, &table);
        if (!view) {
            FAIL("%dx%d: out of memory", w, h);
            continue;
        }
        for (int i = 0; i < nscenes; i++) {
            char where[64];
            snprintf(where, sizeof where, "%dx%d %s", w, h, scenes[i].name);
            screen_view_update(view, &scenes[i].st);
            lv_obj_update_layout(scr);

            lv_area_t screen_box;
            lv_obj_get_coords(scr, &screen_box);
            if (screen_box.x2 + 1 != w || screen_box.y2 + 1 != h) {
                FAIL("%s: screen is %dx%d", where, (int)screen_box.x2 + 1, (int)screen_box.y2 + 1);
            }
            check_tree(scr, where);

            lv_obj_invalidate(scr);
            lv_refr_now(disp);
            if (out) {
                char path[512];
                snprintf(path, sizeof path, "%s/%dx%d", out, w, h);
                char cmd[600];
                snprintf(cmd, sizeof cmd, "mkdir -p '%s'", path);
                if (system(cmd) != 0) {
                    FAIL("cannot make %s", path);
                }
                snprintf(path, sizeof path, "%s/%dx%d/%s.png", out, w, h, scenes[i].name);
                write_png(path, buf, w, h);
                if (w == 240 && h == 320) {
                    int ox = gutter + (i % cols) * (240 + gutter), oy = gutter + (i / cols) * (320 + gutter);
                    for (int y = 0; y < 320; y++) {
                        memcpy(sheet + ((size_t)(oy + y) * sheet_w + ox) * 4, buf + (size_t)y * 240 * 4, 240 * 4);
                    }
                }
            }
        }
        lv_display_delete(disp);
        free(buf);
    }
    if (out) {
        char path[512];
        snprintf(path, sizeof path, "%s/sheet-240x320.png", out);
        write_png(path, sheet, sheet_w, sheet_h);
    }
    free(sheet);

    /* ---- screen_link.h: encode, decode ---- */
    int pairs = 0;
    for (int ep = 0; ep < 16; ep++) {
        for (int cand = 0; cand < 16; cand++) {
            for (int os = 0; os < 4; os++) {
                for (int jis = 0; jis < 2; jis++) {
                    struct cornix_link in = {ep, cand, os, jis}, back = {0xAA, 0xAA, 0xAA, true};
                    uint8_t di, cc;
                    cornix_link_encode(&in, &di, &cc);
                    if (!cornix_link_decode(di, cc, &back) || back.endpoint != in.endpoint ||
                        back.candidate != in.candidate || back.os != in.os || back.jis != in.jis) {
                        FAIL("screen_link round trip: ep %d cand %d os %d jis %d", ep, cand, os, jis);
                    }
                    pairs++;
                }
            }
        }
    }
    struct cornix_link untouched = {1, 2, 3, true};
    for (int cc = 0; cc < 0x80; cc++) {
        if (cornix_link_decode(0x12, (uint8_t)cc, &untouched) || untouched.endpoint != 1 ||
            untouched.candidate != 2 || untouched.os != 3 || !untouched.jis) {
            FAIL("screen_link: a connection_count without bit 7 (0x%02x) must not decode", cc);
            break;
        }
    }

    /* ---- advertisement -> state ---- */
    struct screen_state st;
    struct cornix_link lk = {CORNIX_LINK_EP_BLE(2), CORNIX_LINK_EP_BLE(4), CORNIX_LINK_OS_WIN, true};
    struct screen_adv adv = {.battery_level = 82, .active_layer = 3, .profile_slot = 0x0A, .status_flags = SCREEN_ADV_FLAG_BLE_CONNECTED,
                             .peripheral_battery0 = 76};
    cornix_link_encode(&lk, &adv.device_index, &adv.connection_count);
    screen_state_from_adv(&st, &adv);
    if (st.waiting || st.endpoint != CORNIX_LINK_EP_BLE(2) || st.candidate != CORNIX_LINK_EP_BLE(4) ||
        st.os != CORNIX_LINK_OS_WIN || !st.has_layout || !st.jis || !st.connected || st.layer != 3 ||
        st.battery_left != 82 || st.battery_right != 76) {
        FAIL("screen_state_from_adv: Cornix advertisement");
    }
    adv.status_flags = 0;
    screen_state_from_adv(&st, &adv);
    if (st.connected) {
        FAIL("screen_state_from_adv: BLE without BLE_CONNECTED must not be connected");
    }
    adv.device_index = 0;
    adv.connection_count = 1; /* a stock Prospector: bit 7 clear */
    adv.status_flags = SCREEN_ADV_FLAG_BLE_CONNECTED;
    adv.peripheral_battery0 = 0;
    screen_state_from_adv(&st, &adv);
    if (st.endpoint != CORNIX_LINK_EP_BLE(2) || st.has_layout || st.os != CORNIX_LINK_OS_UNKNOWN ||
        st.candidate != CORNIX_LINK_EP_NONE || st.battery_right != SCREEN_BATTERY_UNKNOWN) {
        FAIL("screen_state_from_adv: stock Prospector advertisement (endpoint %d)", st.endpoint);
    }
    lk = (struct cornix_link){CORNIX_LINK_EP_USB, CORNIX_LINK_EP_NONE, CORNIX_LINK_OS_LIN, false};
    cornix_link_encode(&lk, &adv.device_index, &adv.connection_count);
    adv.status_flags = SCREEN_ADV_FLAG_USB_HID_READY;
    screen_state_from_adv(&st, &adv);
    if (!st.connected || st.endpoint != CORNIX_LINK_EP_USB) {
        FAIL("screen_state_from_adv: USB with HID ready");
    }
    adv.status_flags = 0;
    screen_state_from_adv(&st, &adv);
    if (st.connected) {
        FAIL("screen_state_from_adv: USB without a link must not be connected");
    }
    lk.endpoint = CORNIX_LINK_EP_NONE;
    cornix_link_encode(&lk, &adv.device_index, &adv.connection_count);
    adv.status_flags = 0xFF;
    screen_state_from_adv(&st, &adv);
    if (st.connected) {
        FAIL("screen_state_from_adv: no endpoint must not be connected");
    }

    printf("%s: %d scenes x %zu sizes, %d link combinations\n", failures ? "FAILED" : "ok", nscenes,
           sizeof(sizes) / sizeof(sizes[0]), pairs);
    return failures ? 1 : 0;
}
