/*
 * frank-war2 — Warcraft II (PlayStation version) for the FRANK M2 (RP2350)
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
 * file for details.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/* frank-war2 engine: the game's random numbers.
 *
 * A 32-bit linear congruential generator; a draw advances it once and returns
 * bits 16..30 of the new state. */
#include "rng.h"

#define RNG_MUL 0x015A4E35u

static uint32_t state;
void (*w2_rng_hook)(unsigned site);

unsigned w2_rng(unsigned site) {
    if (w2_rng_hook) w2_rng_hook(site);
    state = state * RNG_MUL + 1u;
    return (state >> 16) & 0x7FFFu;
}

void w2_rng_seed(uint32_t s) { state = s; }

uint32_t w2_rng_state(void) { return state; }
