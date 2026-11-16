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

/* frank-war2 engine: what a cheat word does when it arrives, and the score
 * of a kill. */
#include "cheats.h"
#include "hooks.h"
#include "ids.h"
#include "players.h"
#include "tables.h"

enum { C_SHOW_MAP = 0x01, C_MAGIC = 0x08, C_UPGRADE = 0x10, C_CASH = 0x20, C_FINALE = 0x40, C_OIL = 0x1000 };
static const uint32_t message_bits[3] = {0x4000, 0x8000, 0x10000};
#define TOP_LEVEL 2

uint32_t w2_player_score[W2_PLAYER_SLOTS];
uint16_t w2_kills_men[W2_PLAYER_SLOTS], w2_kills_buildings[W2_PLAYER_SLOTS];

static void for_players(void (*fn)(int)) {
    for (int p = 0; p < W2_PLAYER_SLOTS; p++)
        if (w2_owner_type[p] == OWNER_HUMAN) fn(p);
}

static void all_spells(int p) {
    w2_spells_allowed[p] = w2_spells_known[p] = 0xFFFFFFFFu;
    w2_spells_researching[p] = 0;
}

static void all_research(int p) {
    uint8_t *const top[] = {w2_lvl_swords, w2_lvl_arrows, w2_lvl_shields, w2_lvl_boat_attack,
                            w2_lvl_boat_armor, w2_lvl_boat_speed, w2_lvl_catapult};
    uint8_t *const one[] = {w2_lvl_ranger, w2_lvl_longbow, w2_lvl_scouts, w2_lvl_marks};
    for (int i = 0; i < 7; i++) top[i][p] = TOP_LEVEL;
    for (int i = 0; i < 4; i++) one[i][p] = 1;
}

void w2_apply_cheats(uint32_t bits, int from) {
    uint32_t was = w2_cheats;
    w2_cheats = bits;
    if ((was ^ w2_cheats) & C_SHOW_MAP) w2_cheat_shown(C_SHOW_MAP, from);
    if (w2_cheats & C_MAGIC) {
        w2_panel_refresh();
        for_players(all_spells);
        w2_cheat_shown(C_MAGIC, from);
    }
    if (w2_cheats & C_UPGRADE) {
        w2_panel_refresh();
        for_players(all_research);
        w2_cheat_shown(C_UPGRADE, from);
    }
    if (w2_cheats & C_CASH) {
        w2_cheats &= ~(uint32_t)C_CASH;
        for (int p = 0; p < W2_PLAYER_SLOTS; p++) w2_lumber[p] += 5000, w2_gold[p] += 10000, w2_oil[p] += 5000;
    }
    if (w2_cheats & C_OIL) {
        w2_cheats &= ~(uint32_t)C_OIL;
        for (int p = 0; p < W2_PLAYER_SLOTS; p++) w2_oil[p] += 5000;
    }
    for (int i = 0; i < 3; i++)
        if (w2_cheats & message_bits[i]) {
            w2_cheats &= ~message_bits[i];
            w2_cheat_shown(message_bits[i], from);
            return;
        }
    if (w2_cheats & C_FINALE) w2_cheat_shown(C_FINALE, from);
    else w2_cheat_shown(w2_cheats >= was ? 1u << 31 : 0, from); /* the on/off message */
}

void w2_score_kill(int owner, const w2_unit *t) {
    if (owner == t->owner) return;
    if (t->type < 58) w2_kills_men[owner]++;
    else w2_kills_buildings[owner]++;
    w2_player_score[owner] += w2_score[t->type];
}
