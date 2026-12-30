/**
 * @file src/random.h
 *
 * @brief topology RNG functions
 *
 * Topology RNG functions.
 *
 * SPDX-FileCopyrightText: 2008-2026 HPCS Group <rootsim@googlegroups.com>
 * SPDX-License-Identifier: GPL-3.0-only
 */
#pragma once

#include <stdint.h>

struct topology_default_rng {
	uint64_t state[4];
};

extern struct topology_default_rng *topology_rng_create(void);
extern double topology_random(void *ctx);
