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

/* frank-war2 engine: the map state. */
#ifndef W2_MAP_H
#define W2_MAP_H

#include <stdint.h>

struct w2_unit;

#define W2_MAP_CAP 128 /* every array has room for W2_MAP_CAP² cells, row stride = the map size */

/* the map is square; the one size is both width and height */
extern uint16_t w2_map_size;

/* per-cell arrays (set up before a map loads) */
extern uint16_t *w2_cells;   /* cell map: matrix number, wall damage */
extern uint16_t *w2_squares; /* square map: terrain and occupancy bits */
extern uint16_t *w2_regions; /* region map */
extern uint8_t *w2_trav;     /* traversal scratch map */
extern struct w2_unit **w2_ground_units, **w2_air_units;
extern uint8_t *w2_fog_local, *w2_fog_grey, *w2_fog_all; /* mask maps */

#endif
