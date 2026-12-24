/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#include "screen_adv.h"

static int percent(uint8_t v) { return v > 100 ? SCREEN_BATTERY_UNKNOWN : v; }

void screen_state_from_adv(struct screen_state *out, const struct screen_adv *adv) {
    struct cornix_link link;

    *out = (struct screen_state){0};
    if (cornix_link_decode(adv->device_index, adv->connection_count, &link)) {
        out->endpoint = link.endpoint;
        out->candidate = link.candidate;
        out->os = link.os;
        out->has_layout = true;
        out->jis = link.jis;
    } else {
        out->endpoint = CORNIX_LINK_EP_BLE(adv->profile_slot & 0x07);
        out->candidate = CORNIX_LINK_EP_NONE;
        out->os = CORNIX_LINK_OS_UNKNOWN;
    }

    if (out->endpoint == CORNIX_LINK_EP_USB) {
        out->connected =
            (adv->status_flags & (SCREEN_ADV_FLAG_USB_CONNECTED | SCREEN_ADV_FLAG_USB_HID_READY)) != 0;
    } else if (out->endpoint != CORNIX_LINK_EP_NONE) {
        out->connected = (adv->status_flags & SCREEN_ADV_FLAG_BLE_CONNECTED) != 0;
    }

    out->layer = adv->active_layer;
    out->battery_left = percent(adv->battery_level);
    out->battery_right = adv->peripheral_battery0 == 0 ? SCREEN_BATTERY_UNKNOWN : percent(adv->peripheral_battery0);
}
