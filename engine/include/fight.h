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

/* frank-war2 engine: the attack cycle and the move-type handlers
 *. */
#ifndef W2_FIGHT_H
#define W2_FIGHT_H

#include "state.h"

void w2_fidget(w2_unit *u);
int w2_attack_handler(w2_unit *u);
int w2_tower_handler(w2_unit *u);
int w2_demolish_handler(w2_unit *u);
int w2_arrival_handler(w2_unit *u);
int w2_ground_move_handler(w2_unit *u);
int w2_follow_handler(w2_unit *u);
int w2_follow_guard_handler(w2_unit *u);
int w2_patrol_handler(w2_unit *u);
void w2_anim_attack(w2_unit *u);       /* the damage opcode */

#endif
