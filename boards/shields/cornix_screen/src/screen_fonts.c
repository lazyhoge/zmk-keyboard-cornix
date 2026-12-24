/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#include "screen_fonts.h"

#include "fonts/ladder.h"

#define DECLARE(px) extern const lv_font_t cornix_font_##px;
CORNIX_FONT_LADDER(DECLARE)
#undef DECLARE

/* Smallest first. */
#define ENTRY(px) &cornix_font_##px,
static const lv_font_t *const ladder[] = {CORNIX_FONT_LADDER(ENTRY)};
#undef ENTRY

#define LADDER_LEN ((int)(sizeof(ladder) / sizeof(ladder[0])))

const lv_font_t *screen_font_for_height(int32_t max_h) {
    for (int i = LADDER_LEN - 1; i > 0; i--) {
        if (lv_font_get_line_height(ladder[i]) <= max_h) {
            return ladder[i];
        }
    }
    return ladder[0];
}

const lv_font_t *screen_font_fit(const char *text, int32_t max_w, int32_t max_h) {
    for (int i = LADDER_LEN - 1; i > 0; i--) {
        if (lv_font_get_line_height(ladder[i]) <= max_h &&
            lv_text_get_width(text, (uint32_t)lv_strlen(text), ladder[i], 0) <= max_w) {
            return ladder[i];
        }
    }
    return ladder[0];
}
