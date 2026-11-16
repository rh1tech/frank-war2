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

/* frank-war2 engine: a new game, everything before tick 0. */
#ifndef W2_NEWGAME_H
#define W2_NEWGAME_H

#include <stdint.h>

/* set while the map loads: units created then are pre-placed and complete */
extern uint8_t w2_map_loading;
int w2_in_setup(void); /* w2_map_loading */

/* runs steps 1-17; 0, or -1 if the map could not be read */
int w2_new_game(void);

#endif
