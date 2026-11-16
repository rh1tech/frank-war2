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

/* frank-war2 engine: the PK_CHEAT effects and the kill score
 *. */
#ifndef W2_CHEATS_H
#define W2_CHEATS_H

#include <stdint.h>
#include "state.h"
#include "world.h"

extern uint32_t w2_player_score[W2_PLAYER_SLOTS];
extern uint16_t w2_kills_men[W2_PLAYER_SLOTS], w2_kills_buildings[W2_PLAYER_SLOTS];

/* the new cheat word from player `from` */
void w2_apply_cheats(uint32_t bits, int from);

void w2_score_kill(int owner, const w2_unit *target);

#endif
