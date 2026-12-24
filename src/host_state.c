/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>

#include <cornix/events/link_changed.h>
#include <cornix/host.h>
#include <dt-bindings/cornix/host.h>
#include <oskey/os_state.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if !DT_HAS_COMPAT_STATUS_OKAY(cornix_host_map)
#error "A cornix,host-map devicetree node is required by the host behaviors"
#endif

#define HOST_MAP DT_COMPAT_GET_ANY_STATUS_OKAY(cornix_host_map)

struct host_entry {
    uint8_t os;
    uint8_t layout;
};

#define BLE_COUNT (DT_PROP_LEN_OR(HOST_MAP, ble_hosts, 0) / 2)

BUILD_ASSERT(DT_PROP_LEN(HOST_MAP, default_host) == 2, "default-host takes one <OS LAYOUT> pair");
BUILD_ASSERT(DT_PROP_LEN_OR(HOST_MAP, usb_host, 2) == 2, "usb-host takes one <OS LAYOUT> pair");
BUILD_ASSERT(DT_PROP_LEN_OR(HOST_MAP, ble_hosts, 0) % 2 == 0,
             "ble-hosts takes <OS LAYOUT> pairs");

/* DT_PROP() of an array property expands to a brace initializer: flat <OS LAYOUT> pairs. */
static const uint8_t default_flat[] = DT_PROP(HOST_MAP, default_host);
static const uint8_t usb_flat[] = COND_CODE_1(DT_NODE_HAS_PROP(HOST_MAP, usb_host),
                                              (DT_PROP(HOST_MAP, usb_host)), ({0, 0}));
static const uint8_t ble_flat[] = COND_CODE_1(DT_NODE_HAS_PROP(HOST_MAP, ble_hosts),
                                              (DT_PROP(HOST_MAP, ble_hosts)), ({0, 0}));

#define HAS_USB_ENTRY DT_NODE_HAS_PROP(HOST_MAP, usb_host)

static struct host_entry entry_at(const uint8_t *flat, int i) {
    return (struct host_entry){.os = flat[2 * i], .layout = flat[2 * i + 1]};
}

/* Manual overrides, RAM only. Slot 0 is USB, slot 1 + n is BLE profile n. */
#define SLOT_COUNT (1 + CONFIG_CORNIX_HOST_MAX_BLE_PROFILES)

struct host_override {
    bool os_set;
    bool layout_set;
    uint8_t os;
    uint8_t layout;
};

static struct host_override overrides[SLOT_COUNT];

/* The endpoint of the last zmk_endpoint_changed. NONE until the first one arrives. */
static struct zmk_endpoint_instance endpoint = {.transport = ZMK_TRANSPORT_NONE};
static uint8_t current_layout = HOST_US;

static int slot_of(struct zmk_endpoint_instance ep) {
    switch (ep.transport) {
    case ZMK_TRANSPORT_USB:
        return 0;
    case ZMK_TRANSPORT_BLE:
        if (ep.ble.profile_index >= 0 && ep.ble.profile_index < CONFIG_CORNIX_HOST_MAX_BLE_PROFILES) {
            return 1 + ep.ble.profile_index;
        }
        return -1;
    default:
        return -1;
    }
}

static struct host_entry lookup(struct zmk_endpoint_instance ep) {
    switch (ep.transport) {
#if HAS_USB_ENTRY
    case ZMK_TRANSPORT_USB:
        return entry_at(usb_flat, 0);
#endif
    case ZMK_TRANSPORT_BLE:
        if (ep.ble.profile_index >= 0 && ep.ble.profile_index < BLE_COUNT) {
            return entry_at(ble_flat, ep.ble.profile_index);
        }
        return entry_at(default_flat, 0);
    default:
        return entry_at(default_flat, 0);
    }
}

static struct host_entry resolve(struct zmk_endpoint_instance ep) {
    struct host_entry entry = lookup(ep);
    int slot = slot_of(ep);
    if (slot >= 0) {
        if (overrides[slot].os_set) {
            entry.os = overrides[slot].os;
        }
        if (overrides[slot].layout_set) {
            entry.layout = overrides[slot].layout;
        }
    }
    return entry;
}

void cornix_host_lookup(struct zmk_endpoint_instance ep, uint8_t *os, uint8_t *layout) {
    struct host_entry entry = resolve(ep);
    *os = entry.os;
    *layout = entry.layout;
}

/* Push the state of the current endpoint to oskey and to cornix_host_get_layout(). */
static void apply(void) {
    /* The status screen shows OS and layout of the host being aimed at, connected or not. */
    raise_cornix_link_changed((struct cornix_link_changed){0});

    if (endpoint.transport == ZMK_TRANSPORT_NONE) {
        return; /* keep the last host while disconnected */
    }

    struct host_entry entry = resolve(endpoint);

    LOG_DBG("host: os %d layout %d", entry.os, entry.layout);
    zmk_oskey_set_os(entry.os);
    current_layout = entry.layout;
}

uint8_t cornix_host_get_layout(void) { return current_layout; }

void cornix_host_override_os(uint8_t os) {
    int slot = slot_of(endpoint);
    if (slot < 0) {
        return;
    }
    overrides[slot].os_set = true;
    overrides[slot].os = os;
    apply();
}

void cornix_host_override_toggle_layout(void) {
    int slot = slot_of(endpoint);
    if (slot < 0) {
        return;
    }
    overrides[slot].layout_set = true;
    overrides[slot].layout = current_layout == HOST_JIS ? HOST_US : HOST_JIS;
    apply();
}

void cornix_host_override_clear(void) {
    int slot = slot_of(endpoint);
    if (slot < 0) {
        return;
    }
    overrides[slot] = (struct host_override){0};
    apply();
}

static int host_endpoint_listener(const zmk_event_t *eh) {
    const struct zmk_endpoint_changed *ev = as_zmk_endpoint_changed(eh);
    if (ev == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    endpoint = ev->endpoint;
    apply();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(cornix_host, host_endpoint_listener);
ZMK_SUBSCRIPTION(cornix_host, zmk_endpoint_changed);

static int host_state_init(void) {
    /* The endpoint may still be NONE here; until it is known, use the default entry. */
    struct host_entry def = entry_at(default_flat, 0);
    zmk_oskey_set_os(def.os);
    current_layout = def.layout;
    endpoint = zmk_endpoint_get_selected();
    apply();
    return 0;
}

SYS_INIT(host_state_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
