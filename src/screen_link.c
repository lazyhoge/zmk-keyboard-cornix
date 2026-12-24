/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Fills the two bytes of Prospector's advertisement that the status screen reads as a struct cornix_link
 * (include/cornix/screen_link.h). Called from build_manufacturer_payload() through
 * patches/prospector/status-advertisement-screen-link.patch, and pushes a new advertisement the moment one of
 * the inputs changes.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/status_advertisement.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include <cornix/events/link_changed.h>
#include <cornix/host.h>
#include <cornix/host_pick.h>
#include <cornix/link_endpoint.h>
#include <cornix/screen_link.h>
#include <dt-bindings/cornix/host.h>
#include <dt-bindings/zmk/oskey.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* OS_WIN/MAC/LIN are 0/1/2 (oskey); CORNIX_LINK_OS_* is the same order shifted by one (0 = unknown). */
BUILD_ASSERT(OS_WIN + 1 == CORNIX_LINK_OS_WIN && OS_MAC + 1 == CORNIX_LINK_OS_MAC &&
                 OS_LIN + 1 == CORNIX_LINK_OS_LIN,
             "oskey's OS_* no longer maps onto CORNIX_LINK_OS_*");

void cornix_screen_link_apply(uint8_t *device_index, uint8_t *connection_count) {
    struct zmk_endpoint_instance ep = cornix_target_endpoint();
    uint8_t os;
    uint8_t layout;

    cornix_host_lookup(ep, &os, &layout);

    struct cornix_link link = {
        .endpoint = cornix_link_ep_of(ep),
#if IS_ENABLED(CONFIG_CORNIX_BEHAVIOR_HOST_PICK)
        .candidate = cornix_pick_candidate(),
#else
        .candidate = CORNIX_LINK_EP_NONE,
#endif
        .os = os + 1,
        .jis = layout == HOST_JIS,
    };
    cornix_link_encode(&link, device_index, connection_count);
}

/* While picking, the advertisement stays fast even if no key is pressed (called from the same patch). */
bool cornix_screen_link_picking(void) {
#if IS_ENABLED(CONFIG_CORNIX_BEHAVIOR_HOST_PICK)
    return cornix_pick_candidate() != CORNIX_LINK_EP_NONE;
#else
    return false;
#endif
}

static int screen_link_listener(const zmk_event_t *eh) {
    zmk_status_advertisement_update();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(cornix_screen_link, screen_link_listener);
ZMK_SUBSCRIPTION(cornix_screen_link, cornix_link_changed);
ZMK_SUBSCRIPTION(cornix_screen_link, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
/* The profile can change while nothing is connected, which raises no endpoint change. */
ZMK_SUBSCRIPTION(cornix_screen_link, zmk_ble_active_profile_changed);
#endif
