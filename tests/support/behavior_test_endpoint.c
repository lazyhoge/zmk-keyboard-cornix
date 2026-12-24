/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * TEST ONLY (CONFIG_CORNIX_HOST_TESTING). native_sim has no real endpoint, so this
 * behavior raises zmk_endpoint_changed on demand: &ep <transport> <profile>.
 */

#define DT_DRV_COMPAT cornix_behavior_test_endpoint

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/endpoints_types.h>
#include <zmk/events/endpoint_changed.h>

#include "behavior_test_endpoint.h"

static struct zmk_endpoint_instance last = {.transport = ZMK_TRANSPORT_NONE};

struct zmk_endpoint_instance cornix_test_endpoint_last(void) { return last; }

void cornix_test_endpoint_raise(struct zmk_endpoint_instance ep) {
    last = ep;
    raise_zmk_endpoint_changed((struct zmk_endpoint_changed){.endpoint = ep});
}

static int on_test_endpoint_binding_pressed(struct zmk_behavior_binding *binding,
                                            struct zmk_behavior_binding_event event) {
    struct zmk_endpoint_instance instance = {.transport = binding->param1};
    if (instance.transport == ZMK_TRANSPORT_BLE) {
        instance.ble.profile_index = binding->param2;
    }
    cornix_test_endpoint_raise(instance);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_test_endpoint_binding_released(struct zmk_behavior_binding *binding,
                                             struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_test_endpoint_driver_api = {
    .binding_pressed = on_test_endpoint_binding_pressed,
    .binding_released = on_test_endpoint_binding_released,
};

static int behavior_test_endpoint_init(const struct device *dev) { return 0; }

#define TEST_ENDPOINT_INST(n)                                                                      \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_test_endpoint_init, NULL, NULL, NULL, POST_KERNEL,         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                                   \
                            &behavior_test_endpoint_driver_api);

DT_INST_FOREACH_STATUS_OKAY(TEST_ENDPOINT_INST)
