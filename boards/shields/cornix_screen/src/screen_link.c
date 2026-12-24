/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * The only part of the screen that knows ZMK: takes the keyboard's advertisement from the Prospector scanner
 * (prospector-zmk-module), makes a struct screen_state of it, and hands the status screen to ZMK's display code.
 * The table of names comes from config/cornix_screen.overlay.
 */

#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <zmk/display/status_screen.h>
#include <zmk/scanner_core.h>

#include "screen_adv.h"
#include "screen_view.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define POLL_MS 200
/* The scanner takes the data mutex with a short timeout and answers "none" when it cannot; do not flash "waiting". */
#define EMPTY_POLLS_BEFORE_WAITING 3

BUILD_ASSERT(SCREEN_ADV_FLAG_USB_CONNECTED == ZMK_STATUS_FLAG_USB_CONNECTED, "adv flags moved");
BUILD_ASSERT(SCREEN_ADV_FLAG_USB_HID_READY == ZMK_STATUS_FLAG_USB_HID_READY, "adv flags moved");
BUILD_ASSERT(SCREEN_ADV_FLAG_BLE_CONNECTED == ZMK_STATUS_FLAG_BLE_CONNECTED, "adv flags moved");

/* ---- the table of names (devicetree) ---- */

#define MAP DT_NODELABEL(cornix_screen_map)
BUILD_ASSERT(DT_NODE_EXISTS(MAP), "config/cornix_screen.overlay (cornix_screen_map) is not part of this build");

#define LAYER_NAME(node, prop, idx) DT_PROP_BY_IDX(node, prop, idx)
static const char *const layer_names[] = {DT_FOREACH_PROP_ELEM_SEP(MAP, layer_names, LAYER_NAME, (, ))};

static struct screen_host ble_hosts[CORNIX_LINK_EP_BLE_MAX];
static struct screen_table table = {.layers = layer_names, .layer_count = ARRAY_SIZE(layer_names), .ble = ble_hosts};

static void add_host(bool usb, int profile, const char *name, int kind) {
    if (usb) {
        table.usb = (struct screen_host){name, kind};
    } else if (profile >= 0 && profile < CORNIX_LINK_EP_BLE_MAX) {
        ble_hosts[profile] = (struct screen_host){name, kind};
        if (profile >= table.ble_count) {
            table.ble_count = profile + 1;
        }
    }
}

#define ADD_HOST(node)                                                                             \
    add_host(DT_PROP(node, usb), DT_PROP_OR(node, ble_profile, -1), DT_PROP(node, display_name),           \
             DT_ENUM_IDX(node, kind));
BUILD_ASSERT(SCREEN_KIND_PRIVATE == 0 && SCREEN_KIND_WORK == 1, "kind enum of cornix,screen-map");

static void table_init(void) { DT_FOREACH_CHILD_STATUS_OKAY(MAP, ADD_HOST) }

/* ---- scanner -> state ---- */

static struct screen_view *view;
static int empty_polls;

static bool is_cornix(const struct zmk_status_adv_data *d) {
    struct cornix_link link;
    return cornix_link_decode(d->device_index, d->connection_count, &link);
}

/* A Cornix wins over any other Prospector keyboard nearby; without one, show whichever is there. */
static bool get_keyboard(struct zmk_status_adv_data *d) {
    struct zmk_status_adv_data other;
    bool found = false;

    if (scanner_get_active_keyboard_count() <= 0) {
        return false;
    }
    for (int i = 0; i < ZMK_STATUS_SCANNER_MAX_KEYBOARDS; i++) {
        if (!scanner_get_keyboard_data(i, &other, NULL, NULL, 0)) {
            continue;
        }
        if (is_cornix(&other)) {
            *d = other;
            return true;
        }
        if (!found) {
            *d = other;
            found = true;
        }
    }
    return found;
}

static bool read_state(struct screen_state *out) {
    struct zmk_status_adv_data d;

    if (!get_keyboard(&d)) {
        return false;
    }

    struct screen_adv adv = {
        .battery_level = d.battery_level,
        .active_layer = d.active_layer,
        .profile_slot = d.profile_slot,
        .connection_count = d.connection_count,
        .status_flags = d.status_flags,
        .device_index = d.device_index,
        .peripheral_battery0 = d.peripheral_battery[0],
    };
    screen_state_from_adv(out, &adv);
    return true;
}

static void poll_cb(lv_timer_t *timer) {
    struct screen_state st;

    if (read_state(&st)) {
        empty_polls = 0;
    } else if (++empty_polls >= EMPTY_POLLS_BEFORE_WAITING) {
        empty_polls = EMPTY_POLLS_BEFORE_WAITING;
        st = (struct screen_state){.waiting = true};
    } else {
        return;
    }
    screen_view_update(view, &st);
}

lv_obj_t *zmk_display_status_screen(void) {
    table_init();
    lv_obj_t *screen = lv_obj_create(NULL);
    view = screen_view_create(screen, &table);
    if (!view) {
        LOG_ERR("cornix screen: out of LVGL memory");
        return screen;
    }
    lv_timer_create(poll_cb, POLL_MS, NULL);
    return screen;
}
