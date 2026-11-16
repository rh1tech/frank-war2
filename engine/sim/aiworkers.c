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

/* frank-war2 engine: what the computer's workers and tankers do next
 *. */
#include "aiworkers.h"
#include "actions.h"
#include "aistate.h"
#include "counts.h"
#include "dropoff.h"
#include "footprint.h"
#include "ids.h"
#include "map.h"
#include "orderstate.h"
#include "players.h"
#include "rng.h"
#include "sites.h"
#include "tables.h"
#include "targeting.h"
#include "terrain.h"
#include "training.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

/* the worker's task bits (unit AI flags) */
enum { T_GOLD = 0x01, T_LUMBER = 0x02, T_FARM = 0x08, T_BUILD = 0x10, T_REPAIR = 0x20 };
#define T_ALL (T_GOLD | T_LUMBER | T_FARM | T_BUILD | T_REPAIR)
#define FARM 58
#define HALL 74
#define PLATFORM 86
#define FIRST_BUILDING 58
#define BUILDING_KINDS 47
#define HALL_WAIT 10
#define IDLE_WAIT 300

static struct {
    uint16_t gold[W2_PLAYER_SLOTS], lumber[W2_PLAYER_SLOTS], repair[W2_PLAYER_SLOTS];
    uint16_t builders[W2_PLAYER_SLOTS][BUILDING_KINDS];
    uint8_t hall_wait[W2_PLAYER_SLOTS];
} book;

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int near_dead(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) != 0; }
static int race(const w2_unit *u, int human_type) { return (human_type & ~1) | (u->type & 1); }

void w2_ai_workers_reset(void) { memset(&book, 0, sizeof book); }

static void clear_tasks(w2_unit *u) {
    int o = u->owner;
    if (u->ai_flags & T_REPAIR) book.repair[o]--;
    if (u->ai_flags & T_GOLD) book.gold[o]--;
    if (u->ai_flags & T_LUMBER) book.lumber[o]--;
    for (int bit = T_FARM; bit <= T_BUILD; bit <<= 1)
        if (u->ai_flags & bit) {
            book.builders[o][u->role.man.ai_arg]--;
            w2_release_site(u->ai.dest, u->ai.wait);
        }
    u->ai_flags &= (uint16_t)~T_ALL;
}

void w2_ai_worker_lost(w2_unit *u) { clear_tasks(u); }

/* ---- can build (table) ---- */

int w2_can_build(int p, int type) {
    static const struct {
        uint8_t type;
        uint32_t allowed;
    } bits[] = {
        {58, 0x00010000}, {60, 0x00020000}, {62, 0x01000000}, {64, 0x02000000}, {66, 0x00080000},
        {68, 0x00800000}, {70, 0x00008000}, {72, 0x40000000}, {74, 0x04000000}, {76, 0x00040000},
        {78, 0x00200000}, {80, 0x00100000}, {82, 0x20000000}, {84, 0x00400000}, {103, 0x80000000},
    };
    int t = type & ~1;
    if (t == PLATFORM) return 1;
    uint32_t allowed = 0;
    for (size_t i = 0; i < sizeof bits / sizeof *bits; i++)
        if (bits[i].type == t) allowed = bits[i].allowed;
    if (!(w2_allowed_units[p] & allowed)) return 0;
    switch (t) {
    case 62: case 70: case 80: return w2_cnt_castles[p] != 0;
    case 66: case 68: return w2_cnt_keeps[p] || w2_cnt_castles[p];
    case 72: return w2_cnt_mills[p] != 0;
    case 78: case 84: return w2_cnt_shipyards[p] != 0;
    case 103: return w2_multiplayer;
    default: return 1;
    }
}

/* ---- building ---- */

static void reserve(w2_unit *u, w2_point at, int type) {
    u->ai.dest = at;
    u->ai.wait = (uint16_t)type;
    w2_reserve_site(at, type);
}

/* the order and the book-keeping; the build list reserves its site before this, the farm and
 * the town hall after it ("starting a building") */
static void start_building(w2_unit *u, int type, w2_point at, int task) {
    u->task.target.build_at = at;
    u->task.target.build_type = (uint8_t)type;
    w2_give_target(u, at.x, at.y, NULL, w2_act_create_building);
    w2_cost_pay(u->owner);
    u->ai_flags |= (uint16_t)task;
    u->role.man.ai_arg = (uint16_t)(type - FIRST_BUILDING);
    book.builders[u->owner][type - FIRST_BUILDING]++;
}

static int town_hall(w2_unit *u) {
    int o = u->owner, type = race(u, HALL);
    w2_point at;
    if (!w2_can_build(o, HALL)) return 0;
    if (book.hall_wait[o]) {
        book.hall_wait[o]--;
        return 0;
    }
    if (book.builders[o][type - FIRST_BUILDING] || w2_cost_of_type(u, type)) return 0;
    w2_big_hall = 1;
    int found = w2_find_site(u, &at, type);
    w2_big_hall = 0;
    if (!found && !w2_find_site(u, &at, type)) return 0;
    start_building(u, type, at, T_BUILD);
    book.hall_wait[o] = HALL_WAIT;
    reserve(u, at, type);
    return 1;
}

static int farm(w2_unit *u) {
    int o = u->owner, type = race(u, FARM);
    w2_point at;
    if (!w2_can_build(o, FARM)) return 0;
    unsigned produced = (uint16_t)(w2_cnt_food[o] + 4 * book.builders[o][type - FIRST_BUILDING]);
    unsigned needed = (uint16_t)(w2_cnt_total_men[o] - w2_cnt_monsters[o] + 3);
    if (produced > needed || w2_cost_of_type(u, type) || !w2_find_site(u, &at, type)) return 0;
    start_building(u, type, at, T_FARM);
    reserve(u, at, type);
    return 1;
}

enum { B_STOP, B_NEXT, B_STARTED };

static int list_building(w2_unit *u, int t) {
    int o = u->owner, type = race(u, t);
    w2_point at;
    if (!w2_can_build(o, t) || w2_cost_of_type(u, type)) return B_STOP;
    if (book.builders[o][type - FIRST_BUILDING]) return B_NEXT;
    int found = t == HALL ? w2_find_new_hall_site(u, &at, type) : w2_find_site(u, &at, type);
    if (!found) return B_NEXT;
    reserve(u, at, t); /* the list's own (human-numbered) type */
    start_building(u, type, at, T_BUILD);
    return B_STARTED;
}

static int build_list(w2_unit *u) {
    int o = u->owner;
    const uint8_t *list = w2_ai_build_list(o);
    for (int i = 0; list[i] != 0xFF && i < w2_ai[o].build_limit && i < W2_BUILD_LIST; i++) {
        if (w2_ai_built[o][i]) continue;
        if (list[i] & 0x80) {
            *w2_ai_request(o, list[i]) = 1;
            return 0;
        }
        int r = list_building(u, list[i]);
        if (r == B_STARTED) return 1;
        if (r == B_STOP) return 0;
    }
    return 0;
}

/* ---- repair ---- */

static int threat_at(const w2_unit *b, int x, int y) {
    const w2_unit *g = w2_ground_units[y * w2_map_size + x];
    if (!g) return 0;
    if (w2_enemy[b->owner][g->owner] && (tf(g) & TFB_CAN_ATTACK)) return 1;
    const w2_unit *a = w2_air_units[y * w2_map_size + x];
    return a && w2_enemy[b->owner][a->owner] && (tf(a) & TFB_CAN_ATTACK);
}

static int in_danger(const w2_unit *b) {
    for (int y = b->at.y - 3; y < b->at.y + 6; y++)
        for (int x = b->at.x - 3; x < b->at.x + 6; x++)
            if ((unsigned)x < w2_map_size && (unsigned)y < w2_map_size && threat_at(b, x, y)) return 1;
    return 0;
}

static int repair(w2_unit *u) {
    int o = u->owner;
    if (book.repair[o] >= (uint8_t)((w2_cnt_workers[o] - 1) / 2 + 1)) return 0;
    int halls_only = w2_gold[o] < 200 && w2_lumber[o] < 100;
    w2_unit *best = NULL;
    unsigned top = 0;
    for (w2_unit *b = w2_unit_list[o]; b; b = b->next) {
        if ((b->sflags & SFB_NEAR_DEAD) || b->owner != o) continue;
        if (!(tf(b) & TFB_BUILDING) || !(b->sflags & SFB_COMPLETED) || (tf(b) & TFB_OIL_PLATFORM)) continue;
        if (halls_only && !(tf(b) & TFB_TOWN_HALL)) continue;
        if (!w2_same_island(b, u) || b->hp >= w2_hp[b->type] * 3 / 4 || in_danger(b)) continue;
        if (w2_repair_pri[b->type] > top) top = w2_repair_pri[b->type], best = b;
    }
    if (!best) return 0;
    u->ai_flags |= T_REPAIR;
    book.repair[o]++;
    w2_give_target(u, 0, 0, best, w2_act_repair);
    return 1;
}

/* ---- harvest ---- */

static void harvest_flags(w2_unit *u, int gold) {
    u->role.man.flags = (uint8_t)((u->role.man.flags & ~(MANB_GOLD | MANB_LUMBER)) | (gold ? MANB_GOLD : MANB_LUMBER));
}

static int lumber(w2_unit *u) {
    w2_point at = u->at;
    harvest_flags(u, 0);
    if (!w2_find_tree(&at, (uint8_t)(3 * w2_map_size / 4))) return 0;
    w2_give_target(u, at.x, at.y, NULL, w2_act_harvest);
    book.lumber[u->owner]++;
    u->ai_flags |= T_LUMBER;
    return 1;
}

/* the best of `list`'s units passing `ok`, by the drop-off and worker distances */
static w2_unit *nearest_source(const w2_unit *u, const w2_unit *drop, w2_unit *list, int (*ok)(const w2_unit *, const w2_unit *)) {
    w2_unit *best = NULL;
    unsigned dist = 0xFFFF;
    for (w2_unit *m = list; m; m = m->next) {
        if (near_dead(m) || !ok(m, u)) continue;
        unsigned d = (uint16_t)(w2_unit_dist(drop->at, m) + w2_unit_dist(m->at, u) / 2);
        if (d < dist) dist = d, best = m;
    }
    return best;
}

static int gold_mine_for(const w2_unit *m, const w2_unit *u) {
    return m->type == TYPE_GOLD_MINE && m->task.bldg.gold && w2_same_island(m, u);
}

static int gold(w2_unit *u) {
    harvest_flags(u, 1);
    const w2_unit *drop = w2_dropoff(u);
    if (!drop) return 0;
    w2_unit *mine = nearest_source(u, drop, w2_unit_list[W2_NEUTRAL_SLOT], gold_mine_for);
    if (!mine) return 0;
    w2_give_target(u, 0, 0, mine, w2_act_harvest);
    u->ai_flags |= T_GOLD;
    book.gold[u->owner]++;
    harvest_flags(u, 1);
    w2_reserve_mine_path(u, mine);
    return 1;
}

static int harvest(w2_unit *u) {
    int o = u->owner;
    unsigned jacks, workers = w2_cnt_workers[o];
    if (w2_gold[o] < 500 && workers < 5) jacks = 0;
    else if (w2_lumber[o] >= 2000) jacks = 0;
    else if (w2_gold[o] < 1000 && w2_lumber[o] >= 500) jacks = 0;
    else if (w2_lumber[o] < 500 && w2_gold[o] >= 1000) jacks = (3 * workers + 3) / 4;
    else jacks = workers / 2;
    if (book.lumber[o] < jacks && lumber(u)) return 1;
    return gold(u) || lumber(u);
}

/* ---- the strategies ---- */

static int worker(w2_unit *u) {
    clear_tasks(u);
    int loaded = (u->role.man.flags & MANB_LOADED) != 0;
    if (w2_react_to_attacker(u)) return 1;
    w2_unit *drop = w2_dropoff(u);
    if (!drop) {
        if (town_hall(u)) return 1;
    } else if (loaded) {
        w2_give_target(u, 0, 0, drop, w2_act_return);
        return 1;
    } else if (farm(u) || build_list(u)) {
        return 1;
    }
    if (!loaded && (repair(u) || harvest(u))) return 1;
    u->anim.timer = (uint8_t)(IDLE_WAIT + w2_rng(0x53) % 16);
    return 0;
}

static int platform_for(const w2_unit *p, const w2_unit *u) {
    return (tf(p) & TFB_OIL_PLATFORM) && p->owner == u->owner && p->task.bldg.gold;
}

static int tanker(w2_unit *u) {
    if (w2_react_to_attacker(u)) return 1;
    const w2_unit *drop = w2_dropoff(u);
    if (u->role.man.flags & MANB_LOADED) {
        if (!drop) return 0;
        w2_give_target(u, 0, 0, (w2_unit *)drop, w2_act_return);
        return 1;
    }
    if (!drop) return 0;
    w2_unit *rig = nearest_source(u, drop, w2_unit_list[u->owner], platform_for);
    if (rig) {
        w2_give_target(u, 0, 0, rig, w2_act_harvest);
        return 1;
    }
    const w2_unit *patch = NULL;
    unsigned dist = 0xFFFF;
    for (const w2_unit *p = w2_unit_list[W2_NEUTRAL_SLOT]; p; p = p->next) {
        if (near_dead(p) || p->type != TYPE_OIL_PATCH) continue;
        unsigned d = w2_unit_dist(drop->at, p);
        if (d < dist) dist = d, patch = p;
    }
    int type = race(u, PLATFORM);
    if (!patch || w2_cost_of_type(u, type)) return 0;
    u->task.target.build_type = (uint8_t)type;
    u->task.target.build_at = patch->at;
    w2_give_target(u, patch->at.x, patch->at.y, NULL, w2_act_create_building);
    w2_cost_pay(u->owner);
    return 1;
}

int w2_worker_strategy(w2_unit *u) { return (tf(u) & TFB_TANKER) ? tanker(u) : worker(u); }
