/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * Raised when something the status screen shows may have changed: the host being picked with the knob, or the
 * OS / layout of a host (overrides included). No payload: listeners read the current state.
 */

#pragma once

#include <zmk/event_manager.h>

struct cornix_link_changed {
    uint8_t unused;
};

ZMK_EVENT_DECLARE(cornix_link_changed);
