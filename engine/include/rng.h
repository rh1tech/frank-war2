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

/* frank-war2 engine: the game's random numbers. */
#ifndef W2_RNG_H
#define W2_RNG_H

#include <stdint.h>

/* the next number, 0..32767; `site` names the caller for the trace hook only */
unsigned w2_rng(unsigned site);
void w2_rng_seed(uint32_t state);
uint32_t w2_rng_state(void);

/* called with `site` on every draw when set (the trace counts draws per site) */
extern void (*w2_rng_hook)(unsigned site);

#endif
