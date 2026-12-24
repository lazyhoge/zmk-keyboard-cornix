/*
 * Copyright (c) 2026 The Cornix keymap authors
 * SPDX-License-Identifier: MIT
 *
 * TEST ONLY. The endpoint the tests have "selected" with &ep (or through host_pick_port_test.c).
 */

#pragma once

#include <zmk/endpoints_types.h>

struct zmk_endpoint_instance cornix_test_endpoint_last(void);

/* Remember the endpoint and raise zmk_endpoint_changed. */
void cornix_test_endpoint_raise(struct zmk_endpoint_instance ep);
