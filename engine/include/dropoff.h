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

/* frank-war2 engine: drop-offs and the computer's ground reservations
 *. */
#ifndef W2_DROPOFF_H
#define W2_DROPOFF_H

#include "state.h"

/* the nearer of a and b to `from`'s cell by unit distance; a tie goes to b */
w2_unit *w2_nearer(const w2_unit *from, w2_unit *a, w2_unit *b);
/* the regions at the two units' cells are equal */
int w2_same_island(const w2_unit *a, const w2_unit *b);
/* a worker could deliver its cargo to b */
int w2_accepts_cargo(const w2_unit *b, const w2_unit *worker);
/* the worker's or tanker's drop-off, or NULL */
w2_unit *w2_dropoff(const w2_unit *u);
/* reservations: a build site given, its end, a mine assignment */
void w2_reserve_site(w2_point at, int type);
void w2_release_site(w2_point at, int type);
void w2_reserve_mine_path(const w2_unit *worker, const w2_unit *mine);

#endif
