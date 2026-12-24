/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * The hardware side of host_pick_port.h (native_sim tests use tests/support/host_pick_port_test.c instead).
 */

#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include <zmk/behavior.h>
#include <zmk/behavior_queue.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/usb.h>

#include <cornix/host_pick_port.h>
#include <cornix/link_endpoint.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define NODE DT_COMPAT_GET_ANY_STATUS_OKAY(cornix_behavior_host_pick)

BUILD_ASSERT(DT_NODE_HAS_PROP(NODE, ble_binding) && DT_NODE_HAS_PROP(NODE, usb_binding),
             "cornix,behavior-host-pick needs ble-binding and usb-binding on hardware");

uint8_t cornix_pick_port_current(void) { return cornix_link_ep_of(cornix_target_endpoint()); }

bool cornix_pick_port_usb_ready(void) {
#if IS_ENABLED(CONFIG_ZMK_USB)
    return zmk_usb_is_hid_ready();
#else
    return false;
#endif
}

/* Press and release, as a key would. The macros queue their own steps (output, profile, LANG2) with their own waits. */
static void tap(const struct zmk_behavior_binding *binding) {
    struct zmk_behavior_binding_event event = {
        .position = 0,
        .timestamp = k_uptime_get(),
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
#endif
    };
    zmk_behavior_queue_add(&event, *binding, true, 0);
    zmk_behavior_queue_add(&event, *binding, false, 0);
}

void cornix_pick_port_switch(uint8_t endpoint) {
    if (endpoint == CORNIX_LINK_EP_USB) {
        const struct zmk_behavior_binding usb = {.behavior_dev = DEVICE_DT_NAME(DT_PHANDLE(NODE, usb_binding))};
        tap(&usb);
    } else if (endpoint >= CORNIX_LINK_EP_BLE(0) && endpoint < CORNIX_LINK_EP_BLE(CORNIX_LINK_EP_BLE_MAX)) {
        const struct zmk_behavior_binding ble = {
            .behavior_dev = DEVICE_DT_NAME(DT_PHANDLE(NODE, ble_binding)),
            .param1 = endpoint - CORNIX_LINK_EP_BLE(0),
        };
        tap(&ble);
    }
}
