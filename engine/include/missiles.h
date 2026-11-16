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

/* frank-war2 engine: missiles. */
#ifndef W2_MISSILES_H
#define W2_MISSILES_H

#include "state.h"

#define W2_MISSILE_TYPES 30

int w2_missile_splash(int type);
int w2_missile_no_armor(int type);
int w2_missile_min_range(int type);

/* the lowest free slot, cleared; NULL if none */
w2_missile *w2_missile_slot(void);
/* a unit's missile at its target;: a tower's */
w2_missile *w2_fire(w2_unit *u);
void w2_fire_tower(w2_unit *u, w2_unit *target);
/* effects; slots 0 and 1 at game start */
w2_missile *w2_effect_at(int x, int y, int type);
void w2_effect_explosion(const w2_unit *u);
void w2_effect_on(const w2_unit *u, int type);
w2_missile *w2_building_fire(int type);

void w2_area_damage(const w2_missile *m, int with_flyers);
/* spell missiles */
void w2_cast_blizzard(w2_unit *u, int shards);
void w2_cast_rot(w2_unit *u, int waves);
void w2_cast_fireball(w2_unit *u);
void w2_cast_fireshield(w2_unit *u);
void w2_cast_whirlwind(w2_unit *u);
/* the dispatch of the missile's current action */
void w2_missile_dispatch(w2_missile *m);

#endif
