# Copyright (c) 2026 The Cornix keymap authors
# SPDX-License-Identifier: MIT

if(CONFIG_SHIELD_CORNIX_SCREEN)
    # Pure: lvgl.h only (built on the host by tests/screen too)
    target_sources(app PRIVATE src/screen_view.c src/screen_fonts.c src/screen_adv.c)
    file(GLOB cornix_screen_fonts ${CMAKE_CURRENT_LIST_DIR}/src/fonts/cornix_font_*.c)
    target_sources(app PRIVATE ${cornix_screen_fonts})
    # ZMK / Zephyr side
    target_sources(app PRIVATE src/screen_link.c src/backlight.c)
    target_include_directories(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)
endif()
