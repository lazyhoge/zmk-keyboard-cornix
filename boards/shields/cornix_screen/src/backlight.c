/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Backlight on at boot (the node and its polarity are in cornix_screen.overlay / the panel shield).
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/led.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define BACKLIGHT DT_NODELABEL(cornix_backlight)

static int backlight_init(void) {
    const struct device *leds = DEVICE_DT_GET(DT_PARENT(BACKLIGHT));

    if (!device_is_ready(leds)) {
        LOG_ERR("cornix screen: backlight device not ready");
        return -ENODEV;
    }
    return led_set_brightness(leds, DT_NODE_CHILD_IDX(BACKLIGHT), CONFIG_CORNIX_SCREEN_BACKLIGHT_PERCENT);
}

SYS_INIT(backlight_init, APPLICATION, 50);
