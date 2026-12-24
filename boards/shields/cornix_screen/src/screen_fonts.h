/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * The ladder of font sizes. The sizes are listed once, in scripts/gen-screen-fonts.sh (which writes
 * fonts/ladder.h); the view only asks for "the largest one that fits".
 */

#pragma once

#include <lvgl.h>

/* The largest size whose line height is at most max_h; the smallest one if none is. */
const lv_font_t *screen_font_for_height(int32_t max_h);

/* The largest size that is at most max_h high and in which the text is at most max_w wide on one line. */
const lv_font_t *screen_font_fit(const char *text, int32_t max_w, int32_t max_h);
