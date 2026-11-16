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

/* frank-war2 engine: a unit's order state. */
#ifndef W2_ORDERSTATE_H
#define W2_ORDERSTATE_H

#include "hooks.h"
#include "state.h"

#define OD_NONE 60

void w2_set_current(w2_unit *u, int order);
void w2_set_next(w2_unit *u, int order);
/* "take the next order": 1 if one was taken */
int w2_take_next(w2_unit *u);
/* give a target (cell and/or unit) with an action routine */
void w2_give_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action);
/* the player's give-a-target */
void w2_player_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action);
/* a worker stops chopping (its tree is released) */
void w2_release_tree(w2_unit *u);

#endif
