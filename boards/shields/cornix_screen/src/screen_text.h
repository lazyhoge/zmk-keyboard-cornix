/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Every fixed string the view draws. scripts/gen-screen-fonts.sh reads the characters from here (and from the
 * table in config/cornix_screen.overlay) to decide which glyphs go into the fonts; scripts/check-screen-map.sh
 * fails when a character is missing from them. Keep the strings as plain "..." literals.
 */

#pragma once

#define SCREEN_TXT_BLUETOOTH "Bluetooth"
#define SCREEN_TXT_USB "USB"
#define SCREEN_TXT_NONE "--"
#define SCREEN_TXT_US "US"
#define SCREEN_TXT_JIS "JIS"
#define SCREEN_TXT_OS_LINUX "Linux"
#define SCREEN_TXT_OS_WINDOWS "Windows"
#define SCREEN_TXT_OS_MAC "Mac"
#define SCREEN_TXT_NOT_CONNECTED "未接続"
#define SCREEN_TXT_CURRENT "（今）"
#define SCREEN_TXT_RELEASE "離すと切り替え"
#define SCREEN_TXT_WAITING "Cornix を\n待っています"
#define SCREEN_TXT_LEFT "左"
#define SCREEN_TXT_RIGHT "右"
