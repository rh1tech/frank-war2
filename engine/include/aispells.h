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

/* frank-war2 engine: the AI's casters. */
#ifndef W2_AISPELLS_H
#define W2_AISPELLS_H

#include "state.h"

/* "nearest enemy" */
w2_unit *w2_ai_nearest_enemy(const w2_unit *u);
/* 1 if a cast (or the eye, attack back, go home) was ordered */
int w2_ai_cast(w2_unit *caster);

#endif
