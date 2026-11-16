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

/* frank-war2 engine: the path step, targets and ranges, waiting, docking
 *. */
#ifndef W2_MOVESTEP_H
#define W2_MOVESTEP_H

#include "state.h"

/* the path step's answers */
enum { STEP_DISPATCH, STEP_MOVE, STEP_NEITHER };

int w2_path_step(w2_unit *u);
/* 0 if the target unit is gone (it is then cleared) */
int w2_target_valid(w2_unit *u);
/* with its side effects */
int w2_in_range_for(w2_unit *u, int order);
int w2_in_range(w2_unit *u); /* for the current order */

void w2_path_init_target(w2_unit *u);

void w2_shore_search(w2_unit *u);
int w2_across_water(w2_unit *transport);
int w2_dock_handler(w2_unit *u);   /* order 30 */
int w2_undock_handler(w2_unit *u); /* order 31 */

#endif
