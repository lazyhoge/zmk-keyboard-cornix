/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT cornix_behavior_host_select

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <cornix/host.h>
#include <dt-bindings/cornix/host.h>
#include <dt-bindings/zmk/oskey.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static int on_host_select_binding_pressed(struct zmk_behavior_binding *binding,
                                          struct zmk_behavior_binding_event event) {
    switch (binding->param1) {
    case HOST_OS:
        if (binding->param2 != OS_WIN && binding->param2 != OS_MAC && binding->param2 != OS_LIN) {
            LOG_WRN("host-select: invalid OS %d", binding->param2);
            break;
        }
        cornix_host_override_os(binding->param2);
        break;
    case HOST_LAYOUT_TOG:
        cornix_host_override_toggle_layout();
        break;
    case HOST_AUTO:
        cornix_host_override_clear();
        break;
    default:
        LOG_WRN("host-select: invalid command %d", binding->param1);
        break;
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_host_select_binding_released(struct zmk_behavior_binding *binding,
                                           struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_host_select_driver_api = {
    .binding_pressed = on_host_select_binding_pressed,
    .binding_released = on_host_select_binding_released,
};

static int behavior_host_select_init(const struct device *dev) { return 0; }

#define HOST_SELECT_INST(n)                                                                        \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_host_select_init, NULL, NULL, NULL, POST_KERNEL,           \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                                   \
                            &behavior_host_select_driver_api);

DT_INST_FOREACH_STATUS_OKAY(HOST_SELECT_INST)
