/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * The host the keyboard is aimed at, as a CORNIX_LINK_EP_* value (screen_link.h).
 *
 * zmk_endpoint_get_selected() says NONE while the chosen transport is not connected, which would hide which
 * host was chosen. In that case this falls back to the preferred transport, and for BLE to the active profile.
 * So "host 0, not connected" stays distinguishable from "nothing chosen".
 */

#pragma once

#include <zephyr/kernel.h>

#include <zmk/ble.h>
#include <zmk/endpoints.h>

#include <cornix/screen_link.h>

static inline struct zmk_endpoint_instance cornix_target_endpoint(void) {
    struct zmk_endpoint_instance ep = zmk_endpoint_get_selected();

    if (ep.transport == ZMK_TRANSPORT_NONE) {
        ep = zmk_endpoint_get_preferred();
    }
    return ep;
}

static inline uint8_t cornix_link_ep_of(struct zmk_endpoint_instance ep) {
    switch (ep.transport) {
    case ZMK_TRANSPORT_USB:
        return CORNIX_LINK_EP_USB;
    case ZMK_TRANSPORT_BLE:
        if (ep.ble.profile_index >= 0 && ep.ble.profile_index < CORNIX_LINK_EP_BLE_MAX) {
            return CORNIX_LINK_EP_BLE(ep.ble.profile_index);
        }
        return CORNIX_LINK_EP_NONE;
    default:
        return CORNIX_LINK_EP_NONE;
    }
}
