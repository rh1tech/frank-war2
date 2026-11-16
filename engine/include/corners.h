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

/* frank-war2 engine: target points and building corners. */
#ifndef W2_CORNERS_H
#define W2_CORNERS_H

#include "state.h"

/* the unit's target point: its target cell, or a corner of its target building */
w2_point w2_target_point(const w2_unit *u);
/* the corner rules applied to the unit's target cell in place (target building only) */
void w2_corner_target(w2_unit *u);
/* the corner of a building of `type` at *at that the unit goes to for building
 * it; 0 if a shore building has no corner in the unit's region */
int w2_entry_corner(const w2_unit *u, w2_point *at, int type);

#endif
