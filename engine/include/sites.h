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

/* frank-war2 engine: the computer players' building sites and ground
 * reservations. */
#ifndef W2_SITES_H
#define W2_SITES_H

#include "state.h"

#include <stdint.h>

extern uint8_t w2_big_hall; /* "big town hall" (set) */

/* the worker's nearest own town hall, or NULL */
w2_unit *w2_find_home(const w2_unit *worker);
/* a site for building `type`; 1 and *at set if found */
int w2_find_site(const w2_unit *worker, w2_point *at, int type);
/* a site for a new town hall by a gold mine */
int w2_find_new_hall_site(const w2_unit *worker, w2_point *at, int type);
/* the ground mark primitive */
void w2_ground_mark(int x, int y, int size);
/* a computer building was created: its reservations */
void w2_reserve_around(const w2_unit *b);

#endif
