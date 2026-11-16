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

/* frank-war2 engine: the game-wide state the systems share. */
#ifndef W2_WORLD_H
#define W2_WORLD_H

#include <stddef.h>
#include <stdint.h>
#include "state.h"

#define W2_PLAYER_SLOTS 16
#define W2_NEUTRAL_SLOT 15

extern uint8_t w2_local_slot;   /* the local player's slot (0xFF before a game) */
extern uint8_t w2_active_slot;  /* the player whose view the interface shows (the local one) */
extern uint8_t w2_in_commands;  /* set while the tick's player commands run */
extern uint32_t w2_cheats;      /* cheat bits (CHEAT_* in ids.h) */
extern uint8_t w2_custom_game;  /* a custom game (not a campaign mission) */
extern uint8_t w2_multiplayer;
extern uint16_t w2_map_entry;   /* the map's MAINDAT entry */
extern uint16_t w2_action_type; /* the order an action command or the AI is giving */
extern uint8_t w2_owner_type[W2_PLAYER_SLOTS];
extern uint8_t w2_side[W2_PLAYER_SLOTS];
extern uint8_t w2_enemy[W2_PLAYER_SLOTS][W2_PLAYER_SLOTS]; /* [a][b]: b is an enemy of a */       /* race: 0 human, 1 orc, 2 neutral */

extern w2_unit *w2_units;       /* W2_UNIT_SLOTS slots */
extern w2_missile *w2_missiles; /* W2_MISSILE_SLOTS slots */
extern w2_unit *w2_unit_list[W2_PLAYER_SLOTS]; /* each owner's units, newest first */

#define W2_SELECT_PLAYERS 8
#define W2_SELECT_MAX 16
extern w2_unit *w2_selected[W2_SELECT_PLAYERS][W2_SELECT_MAX];

#endif
