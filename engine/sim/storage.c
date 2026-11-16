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

/* frank-war2 engine: the world's per-game storage, in the engine's own static data (so that a
 * saved game is the engine's data sections). */
#include "map.h"
#include "storage.h"
#include "world.h"

#include <string.h>

#define CELLS (W2_MAP_CAP * W2_MAP_CAP)

static uint16_t cells[CELLS], squares[CELLS], regions[CELLS];
static w2_unit *ground[CELLS], *air[CELLS];
static uint8_t trav[CELLS], fog_local[CELLS], fog_grey[CELLS], fog_all[CELLS];
static w2_unit units[W2_UNIT_SLOTS];
static w2_missile missiles[W2_MISSILE_SLOTS];

void w2_storage_reset(void) {
    w2_cells = cells, w2_squares = squares, w2_regions = regions;
    w2_ground_units = ground, w2_air_units = air;
    w2_trav = trav, w2_fog_local = fog_local, w2_fog_grey = fog_grey, w2_fog_all = fog_all;
    w2_units = units, w2_missiles = missiles;
    memset(cells, 0, sizeof cells), memset(squares, 0, sizeof squares), memset(regions, 0, sizeof regions);
    memset(ground, 0, sizeof ground), memset(air, 0, sizeof air);
    memset(trav, 0, sizeof trav), memset(fog_local, 0, sizeof fog_local), memset(fog_grey, 0, sizeof fog_grey);
    memset(fog_all, 0, sizeof fog_all), memset(units, 0, sizeof units), memset(missiles, 0, sizeof missiles);
}
