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

/* frank-war2 engine: group orders and the formation. */
#ifndef W2_FORMATION_H
#define W2_FORMATION_H

#include "state.h"

/* for the active player's selection and the cell (x, y) */
void w2_formation_start(int x, int y);
/* the cell for unit u (x, y in: the clicked cell) */
void w2_formation_cell(const w2_unit *u, int16_t *x, int16_t *y);
/* the whole group order */
void w2_group_order(int x, int y, w2_unit *target, int order);

void w2_deselect(w2_unit *u);

void w2_right_click(int x, int y, w2_unit *target);

#endif
