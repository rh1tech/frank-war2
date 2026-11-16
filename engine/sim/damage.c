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

/* frank-war2 engine: damage. */
#include "damage.h"
#include "hooks.h"
#include "targeting.h"
#include "cheats.h"
#include "ids.h"
#include "lifecycle.h"
#include "map.h"
#include "movestep.h"
#include "players.h"
#include "rng.h"
#include "tables.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

#define TF_CATAPULT 0x00000004u /* types 4, 5 */
#define CH_GOD 0x04u
#define WALL_HITS_PER_STAGE 20
#define WALL_COUNTER_SHIFT 11
#define CELL_MATRIX 0x07FF
enum { RANGER = 18, KHADGAR = 24, PORTAL = 101 };

static int is_archer(int t) { return t == 8 || t == 9 || t == 18 || t == 19; }
static int is_ship(const w2_unit *u) { return (w2_type_flags[u->type] & TFB_SHIP) != 0; }
static int marksman(const w2_unit *u) { return u->type == RANGER && w2_lvl_marks[u->owner]; }
static int god_human(const w2_unit *u) { return w2_owner_type[u->owner] == OWNER_HUMAN; }

int w2_basic_damage(const w2_unit *u) {
    if ((w2_cheats & CH_GOD) && !god_human(u)) return 0;
    if (marksman(u)) return 0;
    int d = w2_damage[u->type], o = u->owner;
    if (w2_atk_upg[u->type]) {
        if (is_ship(u)) d += 5 * w2_lvl_boat_attack[o];
        else if (w2_type_flags[u->type] & TF_CATAPULT) d += 15 * w2_lvl_catapult[o];
        else if (!is_archer(u->type)) d += 2 * w2_lvl_swords[o];
    }
    return u->rage_time ? 2 * d : d;
}

int w2_piercing_damage(const w2_unit *u) {
    if (w2_cheats & CH_GOD) return god_human(u) ? 200 : 0;
    int d = w2_pierce[u->type];
    if (is_archer(u->type)) d += w2_lvl_arrows[u->owner];
    if (marksman(u)) d += w2_damage[u->type];
    return u->rage_time ? 2 * d : d;
}

int w2_sum_damage(const w2_unit *u) {
    int d = w2_basic_damage(u) + w2_piercing_damage(u);
    return d > 255 ? 255 : d;
}

int w2_armor_of(const w2_unit *u) {
    int a = w2_armor[u->type];
    if (w2_arm_upg[u->type]) a += is_ship(u) ? 5 * w2_lvl_boat_armor[u->owner] : 2 * w2_lvl_shields[u->owner];
    return a;
}

uint8_t w2_damage_roll(const w2_unit *u, const w2_unit *target) {
    int d = w2_basic_damage(u) - (target ? w2_armor_of(target) : 0);
    if (d < 0) d = 0;
    d += w2_piercing_damage(u);
    if (d == 0) return 0;
    int half = (d + 1) / 2;
    int r = half + (int)(w2_rng(0x41) % (unsigned)(half + 1));
    return (uint8_t)(r > 255 ? 255 : r);
}

static int portal_guarded(const w2_unit *attacker, const w2_unit *target) {
    if (w2_custom_game || w2_multiplayer || target->type != PORTAL || attacker->type == KHADGAR) return 0;
    return w2_map_entry == 1259 || w2_map_entry == 1261 || w2_map_entry == 1277;
}

void w2_damage_unit(w2_unit *attacker, w2_unit *target, uint8_t amount) {
    if (target->sflags & SFB_NEAR_DEAD) return;
    if (portal_guarded(attacker, target)) return;
    if (target->sflags & SFB_HIDDEN) return;
    w2_note_attacker(target, attacker);
    if (target->armor_time || amount == 0) return;
    if (amount >= target->hp) {
        w2_score_kill(attacker->owner, target);
        w2_kill(target);
        w2_target_valid(attacker);
    } else {
        target->hp = (uint16_t)(target->hp - amount);
        if (target->owner == w2_local_slot && !w2_demo_mode()) target->sflags |= SFB_UNDER_ATTACK;
        w2_hit_alert(target);
    }
}

void w2_damage_wall(int x, int y, uint8_t amount) {
    if (x < 0 || y < 0 || x >= w2_map_size || y >= w2_map_size) return;
    int k = y * w2_map_size + x;
    if (!(w2_squares[k] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL))) return;
    int a = amount / 4;
    if (!a) a = 1;
    int hits = (w2_cells[k] >> WALL_COUNTER_SHIFT) + a;
    if (hits >= WALL_HITS_PER_STAGE)
        w2_wall_stage(x, y);
    else
        w2_cells[k] = (uint16_t)((w2_cells[k] & CELL_MATRIX) | hits << WALL_COUNTER_SHIFT);
}
