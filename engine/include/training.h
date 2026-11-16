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

/* frank-war2 engine: costs, and what buildings make: units, research,
 * spells and building upgrades. */
#ifndef W2_TRAINING_H
#define W2_TRAINING_H

#include "state.h"

/* what a cost check found short (0: nothing) */
enum { SHORT_FOOD = 1, SHORT_GOLD, SHORT_LUMBER, SHORT_OIL };
/* build kinds (`bl` first value) */
enum { KIND_TRAIN, KIND_SPELL, KIND_RESEARCH, KIND_UPGRADE };

/* these write the cost registers (except after a failed food check) */
int w2_cost_of_type(const w2_unit *u, int type);
int w2_cost_of_upgrade(const w2_unit *u, int entry);

void w2_cost_pay(int owner);
void w2_cost_refund(int owner);
/* 1 if started */
int w2_build_start(w2_unit *b, int parm, int kind);
/* the stop packet */
void w2_build_stop(w2_unit *b);
/* order 37 */
int w2_training_handler(w2_unit *b);

#endif
