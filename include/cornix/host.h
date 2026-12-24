/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>

#include <zmk/endpoints_types.h>

/**
 * @brief Layout (HOST_US or HOST_JIS) of the host the keyboard is currently talking to.
 *
 * Holds its last value while no endpoint is connected.
 */
uint8_t cornix_host_get_layout(void);

/**
 * @brief Override the OS of the current host (OS_WIN, OS_MAC or OS_LIN).
 *
 * Does nothing while no endpoint is connected.
 */
void cornix_host_override_os(uint8_t os);

/**
 * @brief Toggle US/JIS for the current host. Does nothing while no endpoint is connected.
 */
void cornix_host_override_toggle_layout(void);

/**
 * @brief Drop both overrides of the current host, back to the host map.
 *
 * Does nothing while no endpoint is connected.
 */
void cornix_host_override_clear(void);

/**
 * @brief OS (OS_WIN, OS_MAC or OS_LIN) and layout (HOST_US or HOST_JIS) of a given endpoint, overrides included.
 *
 * Unlike the state kept for the current host, this also answers for an endpoint that is not connected, and for
 * ZMK_TRANSPORT_NONE (the default host).
 */
void cornix_host_lookup(struct zmk_endpoint_instance ep, uint8_t *os, uint8_t *layout);
