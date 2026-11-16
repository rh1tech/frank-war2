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

/* frank-war2 engine: units on the map grid. */
#ifndef W2_FOOTPRINT_H
#define W2_FOOTPRINT_H

#include <stdint.h>
#include "state.h"

#define W2_BLDG_MAX 4 /* the largest footprint side */

/* the cell's square bits that are in `mask` (the cell must be in the map) */
unsigned w2_cell_has(int x, int y, unsigned mask);
/* the bits that block movement class `cls` */
unsigned w2_blocks(int cls);

/* whether any footprint cell has region r */
int w2_on_region(const w2_unit *u, uint16_t r);
/* "unit distance" from a cell to a unit */
unsigned w2_unit_dist(w2_point p, const w2_unit *u);

/* buildings and men on and off the map */
void w2_put_building(w2_unit *u);
void w2_take_building(w2_unit *u);
void w2_put_man(w2_unit *u);
void w2_take_man(w2_unit *u);

/* can a unit of type t (movement class cls) stand at (x, y) */
int w2_can_stand(int cls, int x, int y, int type);
/* the build check's code (0 = OK); `cells`, if given, gets each
 * footprint cell's own code for the interface */
int w2_build_check(const w2_unit *builder, int x, int y, int type, uint8_t cells[W2_BLDG_MAX][W2_BLDG_MAX]);
/* the neutral oil patch whose cell is exactly (x, y), or NULL */
w2_unit *w2_oil_patch_at(int x, int y);

/* the nearest accepted cell around a start box; *at is the
 * start in and the found cell out. 1 if found. */
typedef int (*w2_cell_test)(void *ctx, w2_point p);
int w2_find_spot(w2_point *at, w2_point size, w2_point aim, int range, w2_cell_test ok, void *ctx);
/* the "cell with bit b" use: around `aim`, passable for `cls`, with bit `bits`,
 * and with the aim's region when `same_region` */
int w2_find_cell_with(w2_point *at, w2_point aim, int cls, unsigned bits, int range, int same_region);

/* the ring search; the test sets *touched for a cell of the
 * start region (the search ends after a ring without one) */
typedef int (*w2_ring_test)(void *ctx, w2_point p, int *touched);
int w2_find_ring(w2_point *at, int range, w2_ring_test ok, void *ctx);

#endif
