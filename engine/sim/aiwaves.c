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

/* frank-war2 engine: the AI's strategy step: the power map, attack waves
 * against the strongest player, and the last-stand attack
 *. */
#include "aiwaves.h"
#include "actions.h"
#include "aistate.h"
#include "anim.h"
#include "counts.h"
#include "footprint.h"
#include "hooks.h"
#include "aitactics.h"
#include "ids.h"
#include "map.h"
#include "orderstate.h"
#include "sites.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

#define GRUNT 1
#define NET_PLAYERS 8
#define NEUTRAL 15
#define NO_OWNER_ABOVE (-100)
#define TFB_MOBILE 0x0000001Fu
#define TFB_NON_AGGRESSIVE_ALL (TFB_WORKER | TFB_TANKER | 0x04000000u | 0x02000000u)
enum { CAN_LAND = 1, CAN_SEA = 2 };
enum { WAVE_LAND, WAVE_SEA, WAVE_AIR };

w2_sector w2_sectors[W2_SECTORS_MAX * W2_SECTORS_MAX];
uint8_t w2_sector_rows, w2_sector_cols;

static uint16_t value_of[W2_MOBILE];

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int mobile(const w2_unit *u) { return (tf(u) & TFB_MOBILE) != 0; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int fights(const w2_unit *u) { return mobile(u) && (tf(u) & TFB_CAN_ATTACK); }

static int16_t power_of(const w2_unit *u, int sea) {
    if (u->owner == NEUTRAL || (u->sflags & SFB_NEAR_DEAD)) return 0;
    uint32_t f = tf(u);
    if (f & TFB_WORKER) return -2;
    if (f & TFB_TOWN_HALL) return -1;
    if (f & TFB_TRANSPORT) return -5;
    if (f & TFB_TANKER) return -2;
    if (!mobile(u)) return -1;
    if (!(w2_targets[u->type] & (sea ? CAN_SEA : CAN_LAND)) || !value_of[u->type]) return 0;
    return (int16_t)(value_of[u->type] * u->hp / w2_hp[GRUNT]);
}

static uint8_t terrain_kind(int sx, int sy) {
    unsigned land = 0, water = 0;
    for (int y = sy * W2_SECTOR; y < (sy + 1) * W2_SECTOR; y++)
        for (int x = sx * W2_SECTOR; x < (sx + 1) * W2_SECTOR; x++) {
            uint16_t q = w2_squares[y * w2_map_size + x];
            if (q & SQB_WATER) water++;
            else if (q & SQB_LAND) land++;
        }
    return land > water ? SECTOR_LAND : water > land ? SECTOR_WATER : SECTOR_SHORE;
}

static void weigh(w2_sector *s, int sx, int sy) {
    for (int p = 0; p < W2_PLAYER_SLOTS; p++) s->power[p].land = s->power[p].sea = 0;
    for (int y = sy * W2_SECTOR; y < (sy + 1) * W2_SECTOR; y++)
        for (int x = sx * W2_SECTOR; x < (sx + 1) * W2_SECTOR; x++) {
            const w2_unit *u = w2_ground_units[y * w2_map_size + x];
            if (!u) continue;
            s->power[u->owner].land = (int16_t)(s->power[u->owner].land + power_of(u, 0));
            s->power[u->owner].sea = (int16_t)(s->power[u->owner].sea + power_of(u, 1));
        }
    s->owner = -1;
    if (s->type == SECTOR_SHORE) return;
    int best = NO_OWNER_ABOVE;
    for (int p = 0; p < NET_PLAYERS; p++) {
        int v = s->type == SECTOR_LAND ? s->power[p].land : s->power[p].sea;
        if (v > best) best = v, s->owner = (int8_t)p;
    }
}

static void size_map(void) {
    w2_sector_rows = (uint8_t)(w2_map_size / W2_SECTOR);
    w2_sector_cols = (uint8_t)(w2_map_size / W2_SECTOR);
}

void w2_ai_power_map(void) {
    size_map();
    for (int r = 0; r < w2_sector_rows; r++)
        for (int c = 0; c < w2_sector_cols; c++) weigh(&w2_sectors[r * w2_sector_cols + c], c, r);
}

void w2_ai_strategy_init(void) {
    for (int t = 0; t < W2_MOBILE; t++) {
        value_of[t] = 0;
        if (!w2_attack_speed[t]) continue;
        unsigned v = w2_attack_speed[t] * ((w2_damage[t] - 1) / 2 + w2_pierce[t]);
        value_of[t] = (uint16_t)(v / w2_attack_speed[GRUNT]);
    }
    size_map();
    for (int r = 0; r < w2_sector_rows; r++)
        for (int c = 0; c < w2_sector_cols; c++) w2_sectors[r * w2_sector_cols + c].type = terrain_kind(c, r);
    w2_ai_power_map();
    for (int p = 0; p < NET_PLAYERS; p++) {
        w2_ai[p].strategy_on = 1;
        w2_ai[p].next_side = 0;
    }
}

/* ---- target points ---- */

/* the player with the most men, or -1 */
static int strongest_player(void) {
    int best = 0, who = -1;
    for (int p = 0; p < NET_PLAYERS; p++)
        if (w2_owner_type[p] == OWNER_HUMAN && w2_cnt_total_men[p] > best) best = w2_cnt_total_men[p], who = p;
    return who;
}

static const w2_unit *centre_of(int slot) {
    const w2_unit *first = w2_unit_list[slot], *u = w2_find_home(first);
    if (u) return u;
    for (u = first; u && !(tf(u) & TFB_BUILDING); u = u->next) {}
    return u ? u : first;
}

/* the target's nearest unit to a point: dying or hidden, ships, fighting flyers and oil
 * platforms skipped */
static const w2_unit *nearest_to(w2_point at, int slot) {
    const w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (const w2_unit *u = w2_unit_list[slot]; u; u = u->next) {
        if (gone(u) || (tf(u) & TFB_SHIP) || (fights(u) && (tf(u) & TFB_FLYER)) || (tf(u) & TFB_OIL_PLATFORM)) continue;
        unsigned d = w2_unit_dist(at, u);
        if (d < dist) dist = d, best = u;
    }
    return best;
}

static int land_point(int slot, w2_point *at) {
    const w2_unit *centre = centre_of(slot);
    int row = centre->at.y / W2_SECTOR, col = centre->at.x / W2_SECTOR;
    unsigned far = 0;
    for (int r = 0; r < w2_sector_rows; r++)
        for (int c = 0; c < w2_sector_cols; c++) {
            const w2_sector *s = &w2_sectors[r * w2_sector_cols + c];
            if (s->owner != slot || s->type != SECTOR_LAND) continue;
            w2_point probe = {(int16_t)(r * W2_SECTOR + 4), (int16_t)(c * W2_SECTOR + 4)}; /* sic: x from the row */
            unsigned d = w2_unit_dist(probe, centre);
            if (d > far) far = d, row = r, col = c;
        }
    w2_point p = {(int16_t)(col * W2_SECTOR + 4), (int16_t)(row * W2_SECTOR + 4)};
    const w2_unit *near = nearest_to(p, slot);
    *at = near ? near->at : p;
    return 1;
}

static w2_point base_of(const w2_unit *first) {
    const w2_unit *home = w2_find_home(first);
    return home ? home->at : first->at;
}

static int sea_point(int slot, w2_point *at) {
    const w2_unit *first = w2_unit_list[slot], *yard = NULL, *ship = NULL;
    if (!first) return 0;
    w2_point base = base_of(first);
    unsigned far = 0;
    for (const w2_unit *u = first; u; u = u->next) {
        if (tf(u) & TFB_OIL_PLATFORM) {
            *at = u->at;
            return 1;
        }
        if (u->type == 72 || u->type == 73) yard = u;
        if (tf(u) & TFB_SHIP) {
            unsigned d = w2_unit_dist(base, u);
            if (d > far) far = d, ship = u;
        }
    }
    const w2_unit *pick = yard ? yard : ship;
    if (!pick) return 0;
    *at = pick->at;
    return 1;
}

static int air_point(int slot, w2_point *at) {
    const w2_unit *first = w2_unit_list[slot], *mine = NULL, *hall = NULL, *far_unit = NULL;
    if (!first) return 0;
    w2_point base = base_of(first);
    unsigned near = 0xFFFF, far = 0;
    for (const w2_unit *u = first; u; u = u->next) {
        unsigned d = w2_unit_dist(base, u);
        if (u->type == TYPE_GOLD_MINE && d < near) near = d, mine = u;
        if (tf(u) & TFB_TOWN_HALL) hall = u;
        if (d > far) far = d, far_unit = u;
    }
    const w2_unit *pick = mine ? mine : hall ? hall : far_unit;
    *at = pick ? pick->at : base;
    return 1;
}

/* ---- the waves ---- */

static int joins(const w2_unit *u, int kind) {
    if (!fights(u) || (tf(u) & TFB_NON_AGGRESSIVE_ALL)) return 0;
    switch (kind) {
    case WAVE_LAND: return !(tf(u) & (TFB_SHIP | TFB_FLYER | TFB_WORKER));
    case WAVE_SEA: return (tf(u) & TFB_SHIP) != 0;
    default: return (tf(u) & TFB_FLYER) != 0;
    }
}

static void attack(int slot, int target, int kind, int size) {
    static int (*const point[])(int, w2_point *) = {land_point, sea_point, air_point};
    w2_point at;
    if (!size || !point[kind](target, &at)) return;
    int sent = 0;
    for (w2_unit *u = w2_unit_list[slot]; u && sent < size; u = u->next) {
        if (!joins(u, kind) || (u->ai.flags & AIB_PASSIVE) || u->ai.order == AIO_ATTACK) continue;
        w2_ai_set_order(u, AIO_ATTACK, at);
        sent++;
    }
}

static void waves(int slot, uint8_t *flag, int kind, int size, int count) {
    if (!*flag) return;
    for (int i = 0; i < count; i++) {
        int target = strongest_player();
        if (target >= 0) attack(slot, target, kind, size);
    }
    *flag = 0;
}

void w2_ai_strategy_run(void) {
    w2_ai_power_map();
    for (int p = 0; p < NET_PLAYERS; p++) {
        w2_ai_player *a = &w2_ai[p];
        if (!w2_unit_list[p] || w2_owner_type[p] != OWNER_COMPUTER) continue;
        waves(p, &a->attack_land, WAVE_LAND, a->land_size, a->land_count);
        waves(p, &a->attack_sea, WAVE_SEA, a->sea_size, a->sea_count);
        waves(p, &a->attack_air, WAVE_AIR, a->air_size, a->air_count);
    }
}

void w2_ai_last_stand(int slot) {
    if (!w2_unit_list[slot]) return;
    int target = strongest_player();
    if (target < 0) return;
    w2_point at;
    land_point(target, &at);
    for (w2_unit *u = w2_unit_list[slot]; u; u = u->next) {
        if (mobile(u) && !gone(u)) w2_ai_set_order(u, AIO_ATTACK, at);
        if (tf(u) & (TFB_WORKER | TFB_TANKER)) w2_give_target(u, at.x, at.y, NULL, w2_act_move);
    }
}
