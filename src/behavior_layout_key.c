/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Modeled on oskey's os-key: pick one of the bindings by state at press time and
 * remember it, so the release goes to the same binding even if the state changes.
 */

#define DT_DRV_COMPAT cornix_behavior_layout_key

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>
#include <zmk/behavior.h>

#include <cornix/host.h>
#include <dt-bindings/cornix/host.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

struct behavior_layout_key_config {
    struct zmk_behavior_binding us_binding;
    struct zmk_behavior_binding jis_binding;
};

#define ZMK_BHV_MAX_ACTIVE_LAYOUT_KEYS 10

struct active_layout_key {
    bool active;
    uint32_t position;
    struct zmk_behavior_binding binding;
};

static struct active_layout_key active_layout_keys[ZMK_BHV_MAX_ACTIVE_LAYOUT_KEYS];

static struct active_layout_key *find_active_layout_key(uint32_t position) {
    for (int i = 0; i < ZMK_BHV_MAX_ACTIVE_LAYOUT_KEYS; i++) {
        if (active_layout_keys[i].active && active_layout_keys[i].position == position) {
            return &active_layout_keys[i];
        }
    }
    return NULL;
}

static struct active_layout_key *alloc_active_layout_key(uint32_t position,
                                                         const struct zmk_behavior_binding *binding) {
    for (int i = 0; i < ZMK_BHV_MAX_ACTIVE_LAYOUT_KEYS; i++) {
        if (!active_layout_keys[i].active) {
            active_layout_keys[i].active = true;
            active_layout_keys[i].position = position;
            active_layout_keys[i].binding = *binding;
            return &active_layout_keys[i];
        }
    }
    return NULL;
}

static int on_layout_key_binding_pressed(struct zmk_behavior_binding *binding,
                                         struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct behavior_layout_key_config *cfg = dev->config;
    const struct zmk_behavior_binding *target =
        cornix_host_get_layout() == HOST_JIS ? &cfg->jis_binding : &cfg->us_binding;

    struct active_layout_key *key = alloc_active_layout_key(event.position, target);
    if (!key) {
        LOG_ERR("layout-key: no free active-key slots");
        return ZMK_BEHAVIOR_OPAQUE;
    }

    return zmk_behavior_invoke_binding(&key->binding, event, true);
}

static int on_layout_key_binding_released(struct zmk_behavior_binding *binding,
                                          struct zmk_behavior_binding_event event) {
    struct active_layout_key *key = find_active_layout_key(event.position);
    if (!key) {
        LOG_ERR("layout-key: release with no matching press at position %d", event.position);
        return ZMK_BEHAVIOR_OPAQUE;
    }

    int ret = zmk_behavior_invoke_binding(&key->binding, event, false);
    key->active = false;
    return ret;
}

static const struct behavior_driver_api behavior_layout_key_driver_api = {
    .binding_pressed = on_layout_key_binding_pressed,
    .binding_released = on_layout_key_binding_released,
};

static int behavior_layout_key_init(const struct device *dev) { return 0; }

#define _LAYOUT_KEY_BINDING(n, idx)                                                                \
    {                                                                                              \
        .behavior_dev = DEVICE_DT_NAME(DT_INST_PHANDLE_BY_IDX(n, bindings, idx)),                  \
        .param1 = COND_CODE_0(DT_INST_PHA_HAS_CELL_AT_IDX(n, bindings, idx, param1), (0),          \
                              (DT_INST_PHA_BY_IDX(n, bindings, idx, param1))),                     \
        .param2 = COND_CODE_0(DT_INST_PHA_HAS_CELL_AT_IDX(n, bindings, idx, param2), (0),          \
                              (DT_INST_PHA_BY_IDX(n, bindings, idx, param2))),                     \
    }

#define LAYOUT_KEY_INST(n)                                                                         \
    BUILD_ASSERT(DT_INST_PROP_LEN(n, bindings) == 2,                                               \
                 "layout-key needs exactly two bindings: US, JIS");                                \
    static struct behavior_layout_key_config behavior_layout_key_config_##n = {                    \
        .us_binding = _LAYOUT_KEY_BINDING(n, 0),                                                   \
        .jis_binding = _LAYOUT_KEY_BINDING(n, 1),                                                  \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, behavior_layout_key_init, NULL, NULL,                               \
                            &behavior_layout_key_config_##n, POST_KERNEL,                          \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_layout_key_driver_api);

DT_INST_FOREACH_STATUS_OKAY(LAYOUT_KEY_INST)
