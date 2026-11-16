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

/* frank-war2 engine: gold, lumber and oil. */
#ifndef W2_HARVEST_H
#define W2_HARVEST_H

#include "state.h"

int w2_harvest_handler(w2_unit *u); /* order 23 */
int w2_return_handler(w2_unit *u);  /* order 24 */
int w2_enter_handler(w2_unit *u);   /* order 25 */
int w2_leave_handler(w2_unit *u);   /* order 26 */
/* start entering the target building */
void w2_start_entering(w2_unit *u);
/* 1 if the target building took the cargo */
int w2_deliver(w2_unit *u);
/* inside the target building, then current order `order` */
void w2_go_inside(w2_unit *u, int order);

#endif
