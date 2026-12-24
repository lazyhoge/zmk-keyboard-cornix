/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT cornix_behavior_host_pick

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include <cornix/events/link_changed.h>
#include <cornix/host_pick.h>
#include <cornix/host_pick_port.h>
#include <cornix/screen_link.h>
#include <dt-bindings/cornix/host.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) == 1, "Only one cornix,behavior-host-pick node may exist");

#define NODE DT_INST(0, DT_DRV_COMPAT)
#define LAYER DT_PROP(NODE, layer)

/* Number of BLE profiles in the loop: the devicetree property, else one per ble-hosts entry of the host map. */
#if DT_NODE_HAS_PROP(NODE, ble_profiles)
#define BLE_COUNT DT_PROP(NODE, ble_profiles)
#elif DT_HAS_COMPAT_STATUS_OKAY(cornix_host_map)
#define BLE_COUNT (DT_PROP_LEN_OR(DT_COMPAT_GET_ANY_STATUS_OKAY(cornix_host_map), ble_hosts, 0) / 2)
#else
#error "cornix,behavior-host-pick needs ble-profiles, or a cornix,host-map node with ble-hosts"
#endif

BUILD_ASSERT(BLE_COUNT >= 1 && BLE_COUNT <= CORNIX_LINK_EP_BLE_MAX, "ble-profiles is out of range");

/* The loop has BLE_COUNT + 1 slots: BLE 0 .. BLE n-1, USB. Nothing else, so never the mouse profile. */
#define SLOTS (BLE_COUNT + 1)

static uint8_t candidate = CORNIX_LINK_EP_NONE;
static uint8_t origin = CORNIX_LINK_EP_NONE; /* the host when the first step was taken */

uint8_t cornix_pick_candidate(void) { return candidate; }

static void notify(void) { raise_cornix_link_changed((struct cornix_link_changed){0}); }

static int slot_of(uint8_t ep) {
    if (ep == CORNIX_LINK_EP_USB) {
        return BLE_COUNT;
    }
    if (ep >= CORNIX_LINK_EP_BLE(0) && ep < CORNIX_LINK_EP_BLE(BLE_COUNT)) {
        return ep - CORNIX_LINK_EP_BLE(0);
    }
    return -1;
}

static uint8_t ep_of(int slot) {
    return slot == BLE_COUNT ? CORNIX_LINK_EP_USB : CORNIX_LINK_EP_BLE(slot);
}

/* The next candidate from `from`, or BLE 0 when `from` is not in the loop. */
static uint8_t step_from(uint8_t from, int dir) {
    int slot = slot_of(from);
    if (slot < 0) {
        return ep_of(0);
    }
    for (int i = 0; i < SLOTS; i++) {
        slot = (slot + dir + SLOTS) % SLOTS;
        if (slot == BLE_COUNT && !cornix_pick_port_usb_ready()) {
            continue;
        }
        return ep_of(slot);
    }
    return from;
}

static void drop(void) {
    if (candidate != CORNIX_LINK_EP_NONE) {
        candidate = CORNIX_LINK_EP_NONE;
        notify();
    }
}

static int on_host_pick_binding_pressed(struct zmk_behavior_binding *binding,
                                        struct zmk_behavior_binding_event event) {
    if (!zmk_keymap_layer_active(LAYER)) {
        return ZMK_BEHAVIOR_OPAQUE;
    }
    int dir = binding->param1 == HOST_PICK_PREV ? -1 : 1;

    if (candidate == CORNIX_LINK_EP_NONE) {
        origin = cornix_pick_port_current();
        candidate = step_from(origin, dir);
    } else {
        candidate = step_from(candidate, dir);
    }
    LOG_DBG("host-pick: candidate %d (from %d)", candidate, origin);
    notify();
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_host_pick_binding_released(struct zmk_behavior_binding *binding,
                                         struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_host_pick_driver_api = {
    .binding_pressed = on_host_pick_binding_pressed,
    .binding_released = on_host_pick_binding_released,
};

static int behavior_host_pick_init(const struct device *dev) { return 0; }

#define HOST_PICK_INST(n)                                                                          \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_host_pick_init, NULL, NULL, NULL, POST_KERNEL,             \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_host_pick_driver_api);

DT_INST_FOREACH_STATUS_OKAY(HOST_PICK_INST)

/* The layer was released: switch unless the candidate is where we already are, or the host was changed by
 * another key in the meantime. */
static void commit(void) {
    uint8_t target = candidate;
    uint8_t from = origin;

    drop();
    if (target == from) {
        return;
    }
    if (cornix_pick_port_current() != from) {
        LOG_DBG("host-pick: host changed meanwhile, dropped");
        return;
    }
    LOG_DBG("host-pick: switch %d -> %d", from, target);
    cornix_pick_port_switch(target);
}

static int host_pick_listener(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *layer = as_zmk_layer_state_changed(eh);
    if (layer != NULL) {
        if (layer->layer == LAYER && !layer->state && candidate != CORNIX_LINK_EP_NONE) {
            commit();
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

    /* The host was changed by another key while picking: follow it. */
    if (candidate != CORNIX_LINK_EP_NONE && cornix_pick_port_current() != origin) {
        drop();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(cornix_host_pick, host_pick_listener);
ZMK_SUBSCRIPTION(cornix_host_pick, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(cornix_host_pick, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(cornix_host_pick, zmk_ble_active_profile_changed);
#endif
