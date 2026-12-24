/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * What the keyboard tells the status screen on top of the Prospector advertisement (struct zmk_status_adv_data,
 * 26 bytes, full). Prospector does not say whether the output goes to USB or BLE, and has no room for the host being
 * picked with the knob, so two bytes that its scanners do not read are reused:
 *
 *   device_index      [3:0] selected endpoint   [7:4] endpoint being picked (CORNIX_LINK_EP_NONE = not picking)
 *   connection_count  [7] 1 = these two bytes are Cornix's   [2] 1 = JIS, 0 = US   [1:0] CORNIX_LINK_OS_*
 *
 * Endpoint nibble: 0 = none, 1 + n = BLE profile n, 15 = USB. Names of the hosts are never advertised
 * (advertisements are not encrypted); the screen has its own table.
 *
 * Only <stdint.h> and <stdbool.h>: shared by the keyboard, the screen and the host-side tests.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CORNIX_LINK_EP_NONE 0
#define CORNIX_LINK_EP_BLE(n) (1 + (n))
#define CORNIX_LINK_EP_USB 15
#define CORNIX_LINK_EP_BLE_MAX 8

#define CORNIX_LINK_OS_UNKNOWN 0
#define CORNIX_LINK_OS_WIN 1
#define CORNIX_LINK_OS_MAC 2
#define CORNIX_LINK_OS_LIN 3

struct cornix_link {
    uint8_t endpoint;  /* CORNIX_LINK_EP_* */
    uint8_t candidate; /* CORNIX_LINK_EP_*, NONE while not picking */
    uint8_t os;        /* CORNIX_LINK_OS_* of the selected endpoint, overrides included */
    bool jis;
};

static inline void cornix_link_encode(const struct cornix_link *in, uint8_t *device_index,
                                      uint8_t *connection_count) {
    *device_index = (uint8_t)((in->endpoint & 0x0F) | ((in->candidate & 0x0F) << 4));
    *connection_count = (uint8_t)(0x80 | (in->jis ? 0x04 : 0) | (in->os & 0x03));
}

/* false: the sender is not a Cornix with this extension, *out is untouched. */
static inline bool cornix_link_decode(uint8_t device_index, uint8_t connection_count,
                                      struct cornix_link *out) {
    if (!(connection_count & 0x80)) {
        return false;
    }
    out->endpoint = device_index & 0x0F;
    out->candidate = device_index >> 4;
    out->os = connection_count & 0x03;
    out->jis = (connection_count & 0x04) != 0;
    return true;
}
