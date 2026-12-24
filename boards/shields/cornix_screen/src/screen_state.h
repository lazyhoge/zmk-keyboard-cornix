/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * What the picture needs to know, and nothing else. The view (screen_view.c) depends on this and on lvgl.h only,
 * so it builds on the host (tests/screen) and does not care which panel or which radio code is behind it.
 * screen_link.c fills it from the Prospector scanner.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cornix/screen_link.h"

#define SCREEN_BATTERY_UNKNOWN (-1)
/* At or below this the battery number is drawn in the alert colour. */
#define SCREEN_BATTERY_LOW_PERCENT 20

/* Colour of a host in the band and in the list. */
enum screen_kind {
    SCREEN_KIND_PRIVATE = 0,
    SCREEN_KIND_WORK = 1,
};

struct screen_host {
    const char *name; /* NULL: not in the table, the view writes a number instead */
    uint8_t kind;     /* enum screen_kind */
};

/* The part of the picture the owner edits (config/cornix_screen.overlay). */
struct screen_table {
    struct screen_host usb;
    const struct screen_host *ble; /* index = BLE profile */
    int ble_count;
    const char *const *layers; /* index = layer number */
    int layer_count;
};

struct screen_state {
    bool waiting;       /* no advertisement yet, or it stopped */
    uint8_t endpoint;   /* CORNIX_LINK_EP_*: where the keyboard sends now */
    uint8_t candidate;  /* CORNIX_LINK_EP_*: picked with the knob, NONE = not picking */
    bool connected;     /* the selected endpoint is really connected */
    uint8_t os;         /* CORNIX_LINK_OS_*; UNKNOWN = not shown */
    bool has_layout;    /* false: the keyboard did not say US or JIS */
    bool jis;
    int layer;          /* layer number */
    int battery_left;   /* percent, or SCREEN_BATTERY_UNKNOWN */
    int battery_right;
};
