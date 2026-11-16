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

/* frank-war2 engine: who can hit whom, target searches and the reactions to
 * an attack. */
#ifndef W2_TARGETING_H
#define W2_TARGETING_H

#include "hooks.h"
#include "state.h"

int w2_attack_range(const w2_unit *u);       /* with the longbow bonus */
int w2_can_hit(const w2_unit *a, const w2_unit *t);
w2_unit *w2_find_target(w2_unit *a, int in_range_only);
int w2_react_to_attacker(w2_unit *u);        /* 1 if it gave an order */
void w2_retarget(w2_unit *u, w2_action action);
void w2_note_attacker(w2_unit *u, w2_unit *attacker);

#endif
