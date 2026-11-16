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

/* frank-war2 engine: terrain that changes during play. */
#ifndef W2_TERRAIN_H
#define W2_TERRAIN_H

#include <stdint.h>
#include "state.h"

/* region values */
#define TER_LAND_FIRST 0x4000
#define TER_SHORE_BLOCKED 0xFFFA
#define TER_WALL 0xFFFB
#define TER_CHOPPING 0xFFFC
#define TER_ROCK 0xFFFD
#define TER_TREE 0xFFFE

/* the cell map's PUD tile codes become matrix numbers by the
 * era's CV4 table; 0 on success */
int w2_convert_cells(int era);

/* the era's wall, tree and rock tables; 0 on success */
int w2_terrain_load(int era);

uint16_t w2_region_at(int x, int y);

/* a worker starts / stops chopping the tree at (x, y); felling it */
void w2_chop_mark(int x, int y);
void w2_chop_unmark(int x, int y);
void w2_fell_tree(int x, int y, uint16_t new_region);

/* the nearest reachable tree around *at within `range`; *at is the
 * tree on success */
int w2_find_tree(w2_point *at, int range);

/* a demolition explosion's terrain changes at (x, y) */
void w2_demolish_terrain(int x, int y);
/* one stage of damage to the wall at (x, y) */
void w2_wall_stage(int x, int y);
/* a wall built at (x, y) by `owner` */
void w2_wall_build(int x, int y, int owner);

#endif
