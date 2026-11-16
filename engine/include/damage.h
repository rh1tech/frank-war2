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

/* frank-war2 engine: damage. */
#ifndef W2_DAMAGE_H
#define W2_DAMAGE_H

#include <stdint.h>
#include "state.h"

int w2_basic_damage(const w2_unit *u);
int w2_piercing_damage(const w2_unit *u);
int w2_sum_damage(const w2_unit *u); /* basic + piercing, at most 255 */
int w2_armor_of(const w2_unit *u);
/* the roll of u against target (NULL: a wall or the ground) */
uint8_t w2_damage_roll(const w2_unit *u, const w2_unit *target);

void w2_damage_unit(w2_unit *attacker, w2_unit *target, uint8_t amount);

void w2_damage_wall(int x, int y, uint8_t amount);

#endif
