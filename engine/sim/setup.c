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

/* frank-war2 engine: who plays which slot, and who is whose enemy
 *. */
#include "setup.h"
#include "hooks.h"
#include "ids.h"
#include "rng.h"
#include "players.h"
#include "rng.h"
#include "world.h"

#include <string.h>

enum { EITHER_COMPUTER = 4, EITHER_HUMAN = 5, RSC_PASSIVE = 6, RSC_ACTIVE = 7 };
#define NET_PLAYERS 8
#define MAP_RACE 2

/* the network layer's initialisation seeds the RNG with 0 */
static void net_reset(void) {
    w2_net_reset();
    w2_rng_seed(0);
}

/* "pick a slot of type k": from the start, at most 8 slots upward with wrap */
static int pick(unsigned start, int type) {
    for (int i = 0; i < NET_PLAYERS; i++, start++) {
        start &= NET_PLAYERS - 1;
        if (w2_owner_type[start] == type) return (int)start;
    }
    return -1;
}

static int first_of(int type) { return pick(0, type); }

static void fill_computers(int n, int fixed_place) {
    static const struct {
        uint8_t type, site;
    } rounds[2] = {{EITHER_COMPUTER, 0x70}, {EITHER_HUMAN, 0x71}};
    for (int r = 0; r < 2; r++)
        while (n) {
            unsigned start = fixed_place ? 0 : (uint8_t)w2_rng(rounds[r].site);
            int s = pick(start, rounds[r].type);
            if (s < 0) break;
            w2_owner_type[s] = OWNER_COMPUTER;
            n--;
        }
}

int w2_setup_custom(int race, int opponents, int fixed_place) {
    net_reset();
    int me = pick((uint8_t)w2_rng(0x72), EITHER_HUMAN);
    if (me < 0) return -1;
    w2_local_slot = (uint8_t)me;
    w2_owner_type[me] = OWNER_HUMAN;
    if (race != MAP_RACE) w2_side[me] = (uint8_t)race;
    if (!opponents)
        for (int s = 0; s < NET_PLAYERS; s++) opponents += w2_owner_type[s] == EITHER_COMPUTER;
    if (!opponents) opponents = 1;
    fill_computers(opponents, fixed_place);
    return me;
}

void w2_setup_campaign(void) {
    net_reset();
    w2_local_slot = (uint8_t)first_of(EITHER_HUMAN);
    w2_owner_type[w2_local_slot] = OWNER_HUMAN;
    for (int s = 0; s < NET_PLAYERS; s++)
        if (w2_owner_type[s] == EITHER_COMPUTER) w2_owner_type[s] = OWNER_COMPUTER;
}

void w2_setup_demo(void) {
    net_reset();
    w2_local_slot = (uint8_t)first_of(EITHER_COMPUTER);
    for (int s = 0; s < NET_PLAYERS; s++)
        if (w2_owner_type[s] == EITHER_COMPUTER || s == w2_local_slot) w2_owner_type[s] = OWNER_COMPUTER;
}

void w2_setup_resources(int level) {
    static const int32_t stock[4][3] = {{0, 0, 0}, {2000, 1000, 1000}, {5000, 2000, 2000}, {10000, 5000, 5000}};
    if (level < 1 || level > 3) return;
    for (int s = 0; s < NET_PLAYERS; s++) {
        w2_gold[s] = stock[level][0];
        w2_lumber[s] = stock[level][1];
        w2_oil[s] = stock[level][2];
    }
}

void w2_drop_unused_slots(void) {
    for (int s = 0; s < NET_PLAYERS; s++)
        if (w2_owner_type[s] == EITHER_COMPUTER || w2_owner_type[s] == EITHER_HUMAN) w2_owner_type[s] = OWNER_NONE;
}

static int hostile(int a, int b, int demo) {
    int ta = w2_owner_type[a], tb = w2_owner_type[b];
    if (demo) return w2_side[a] != w2_side[b];
    if (ta == RSC_PASSIVE || tb == RSC_PASSIVE) return 0;
    if ((ta == OWNER_HUMAN && tb == RSC_ACTIVE) || (tb == OWNER_HUMAN && ta == RSC_ACTIVE)) return 0;
    return !(ta == OWNER_COMPUTER && tb == OWNER_COMPUTER);
}

void w2_setup_enemies(int demo) {
    memset(w2_enemy, 0, sizeof w2_enemy);
    for (int a = 0; a < W2_PLAYER_SLOTS - 1; a++)
        for (int b = 0; b < W2_PLAYER_SLOTS - 1; b++)
            if (a != b && hostile(a, b, demo)) w2_enemy[a][b] = 1;
}

void w2_settle_rescue_owners(void) {
    for (int s = 0; s < W2_PLAYER_SLOTS - 1; s++) {
        if (w2_owner_type[s] == RSC_PASSIVE) w2_owner_type[s] = OWNER_NEUTRAL;
        else if (w2_owner_type[s] == RSC_ACTIVE) w2_owner_type[s] = OWNER_COMPUTER;
    }
}
