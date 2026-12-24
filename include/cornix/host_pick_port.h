/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * What &host_pick needs from the outside world, kept thin so that native_sim tests can replace it
 * (src/host_pick_port.c on hardware, tests/support/host_pick_port_test.c under CONFIG_CORNIX_HOST_TESTING).
 * Endpoints are CORNIX_LINK_EP_* values (screen_link.h).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

/** The host the keyboard is aimed at now (connected or not). */
uint8_t cornix_pick_port_current(void);

/** Whether USB can be offered as a candidate (USB HID is ready). */
bool cornix_pick_port_usb_ready(void);

/**
 * Switch to the endpoint: the same as the keys of the Adjust layer (output to BLE and select the profile, or output
 * to USB, then LANG2 to the new host).
 */
void cornix_pick_port_switch(uint8_t endpoint);
