/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * From the fields of a Prospector advertisement (struct zmk_status_adv_data) to the state the picture needs.
 * Plain integers in, so it builds on the host too (tests/screen); screen_link.c does the reading from the scanner.
 */

#pragma once

#include <stdint.h>

#include "screen_state.h"

/* Same values as ZMK_STATUS_FLAG_* in zmk/status_advertisement.h (screen_link.c checks that they are). */
#define SCREEN_ADV_FLAG_USB_CONNECTED (1 << 2)
#define SCREEN_ADV_FLAG_USB_HID_READY (1 << 3)
#define SCREEN_ADV_FLAG_BLE_CONNECTED (1 << 4)

struct screen_adv {
    uint8_t battery_level;       /* left half (the central) */
    uint8_t active_layer;
    uint8_t profile_slot;        /* [2:0] BLE profile */
    uint8_t connection_count;    /* Cornix: see cornix/screen_link.h */
    uint8_t status_flags;
    uint8_t device_index;        /* Cornix: see cornix/screen_link.h */
    uint8_t peripheral_battery0; /* right half; 0 = unknown */
};

/* waiting is false. A sender that is not a Cornix (no screen_link bytes) is taken to be on BLE profile
 * profile_slot, and neither its OS nor its US/JIS is shown. */
void screen_state_from_adv(struct screen_state *out, const struct screen_adv *adv);
