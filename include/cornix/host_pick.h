/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

/**
 * @brief The host being picked with the knob (CORNIX_LINK_EP_*), CORNIX_LINK_EP_NONE while not picking.
 */
uint8_t cornix_pick_candidate(void);
