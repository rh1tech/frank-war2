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

/* frank-war2 engine: spells: the action routine, the dispatches, the effects
 * and the runes. */
#ifndef W2_CASTING_H
#define W2_CASTING_H

#include "state.h"

#define W2_FIRST_SPELL 38
#define W2_LAST_SPELL 56

/* the mana cost of a spell order (0 for other orders) */
int w2_spell_cost(int order);
/* "spell": the action routine of the spell orders */
void w2_act_spell(w2_unit *u);

int w2_spell_area_handler(w2_unit *u);
int w2_spell_unit_handler(w2_unit *u);
int w2_spell_living_handler(w2_unit *u);
/* the spell's effect, from the attack opcode */
void w2_spell_hit(w2_unit *u);

void w2_runes_clear(void);
void w2_runes_pass(void);

#endif
