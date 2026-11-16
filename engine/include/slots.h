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

/* frank-war2 engine: unit slots and the per-owner lists. */
#ifndef W2_SLOTS_H
#define W2_SLOTS_H

#include "state.h"

#define W2_FREE_OWNER 14

/* every slot free, the free list 599 .. 0 */
void w2_slots_init(void);
/* a slot for a new unit of `owner`, zeroed but for its link, or NULL */
w2_unit *w2_slot_alloc(int owner);
void w2_slot_free(w2_unit *u);
void w2_change_owner(w2_unit *u, int owner);
/* the current per-player unit limit */
int w2_unit_limit(void);

#endif
