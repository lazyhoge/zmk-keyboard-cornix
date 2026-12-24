/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * TEST ONLY (CONFIG_CORNIX_HOST_TESTING). Replaces src/host_pick_port.c: nothing is switched, the call is
 * written to the log ("pick-test: ...") and the new endpoint is raised like ZMK would, so the tests can read
 * what &host_pick did from the output. The current endpoint is the one of the last &ep.
 */

#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>

#include <cornix/events/link_changed.h>
#include <cornix/host_pick.h>
#include <cornix/host_pick_port.h>
#include <cornix/link_endpoint.h>

#include "behavior_test_endpoint.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

uint8_t cornix_pick_port_current(void) { return cornix_link_ep_of(cornix_test_endpoint_last()); }

bool cornix_pick_port_usb_ready(void) { return IS_ENABLED(CONFIG_CORNIX_PICK_TEST_USB_READY); }

void cornix_pick_port_switch(uint8_t endpoint) {
    struct zmk_endpoint_instance ep = {.transport = ZMK_TRANSPORT_NONE};

    if (endpoint == CORNIX_LINK_EP_USB) {
        LOG_INF("pick-test: switch USB");
        ep.transport = ZMK_TRANSPORT_USB;
    } else {
        LOG_INF("pick-test: switch BLE %d", endpoint - CORNIX_LINK_EP_BLE(0));
        ep.transport = ZMK_TRANSPORT_BLE;
        ep.ble.profile_index = endpoint - CORNIX_LINK_EP_BLE(0);
    }
    cornix_test_endpoint_raise(ep);
}

/* The candidate, logged when it changes (the event is also raised for OS and layout changes). */
static uint8_t logged = CORNIX_LINK_EP_NONE;

static int pick_log_listener(const zmk_event_t *eh) {
    uint8_t now = cornix_pick_candidate();

    if (now == logged) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    logged = now;
    if (now == CORNIX_LINK_EP_NONE) {
        LOG_INF("pick-test: candidate none");
    } else if (now == CORNIX_LINK_EP_USB) {
        LOG_INF("pick-test: candidate USB");
    } else {
        LOG_INF("pick-test: candidate BLE %d", now - CORNIX_LINK_EP_BLE(0));
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(cornix_pick_test_log, pick_log_listener);
ZMK_SUBSCRIPTION(cornix_pick_test_log, cornix_link_changed);
