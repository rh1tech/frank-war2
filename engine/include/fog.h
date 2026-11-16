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

/* frank-war2 engine: revealing and re-fogging the mask maps. */
#ifndef W2_FOG_H
#define W2_FOG_H

#include <stdint.h>

extern uint8_t w2_fog_enabled;

/* reveal the n × n sight shape (n odd, 3..19) centred on cell (cx, cy) for player p */
void w2_reveal(int cx, int cy, int n, int p);
/* the periodic reset */
void w2_fog_reset(void);
/* turning fog off */
void w2_fog_disable(void);

#endif
