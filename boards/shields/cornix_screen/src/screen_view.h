/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * The picture. Depends on lvgl.h and screen_state.h only: no ZMK, no Zephyr, no devicetree. Every size is worked
 * out from the resolution of the LVGL display the parent sits on, so another panel (or another orientation) needs
 * no change here.
 */

#pragma once

#include <lvgl.h>

#include "screen_state.h"

struct screen_view;

/* Builds the three pages (main, host list, waiting) under parent, which should cover the whole display.
 * The table must outlive the view. Returns NULL when LVGL is out of memory. */
struct screen_view *screen_view_create(lv_obj_t *parent, const struct screen_table *table);

/* Shows the page the state asks for. Cheap when nothing changed. */
void screen_view_update(struct screen_view *view, const struct screen_state *state);
