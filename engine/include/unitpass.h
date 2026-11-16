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

/* frank-war2 engine: the unit pass and the per-tick unit updates
 *. */
#ifndef W2_UNITPASS_H
#define W2_UNITPASS_H

#include "state.h"

/* the unit, missile, buildings and spells passes and
 * the priority sort; `reveal` is set on the fog's reset ticks */
void w2_run_units(int reveal);

void w2_force_anim(w2_unit *u, int kind);
/* a COL_PLAYER unit reveals its shape at its centre */
void w2_reveal_step(w2_unit *u);
/* "guard check" */
void w2_transport_guard_check(w2_unit *u);

void w2_convert(int owner, int from, int into, int allow_rescue);

#endif
