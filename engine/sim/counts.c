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

/* frank-war2 engine: the per-player counters. */
#include "counts.h"
#include "hooks.h"
#include "ids.h"
#include "tables.h"

#include <stddef.h>
#include <string.h>

uint16_t w2_cnt_footmen[W2_CNT_SLOTS];
uint16_t w2_cnt_workers[W2_CNT_SLOTS];
uint16_t w2_cnt_catapults[W2_CNT_SLOTS];
uint16_t w2_cnt_knights[W2_CNT_SLOTS];
uint16_t w2_cnt_archers[W2_CNT_SLOTS];
uint16_t w2_cnt_casters[W2_CNT_SLOTS];
uint16_t w2_cnt_demolition[W2_CNT_SLOTS];
uint16_t w2_cnt_rangers[W2_CNT_SLOTS];
uint16_t w2_cnt_tankers[W2_CNT_SLOTS];
uint16_t w2_cnt_transports[W2_CNT_SLOTS];
uint16_t w2_cnt_destroyers[W2_CNT_SLOTS];
uint16_t w2_cnt_battleships[W2_CNT_SLOTS];
uint16_t w2_cnt_submarines[W2_CNT_SLOTS];
uint16_t w2_cnt_flyers[W2_CNT_SLOTS];
uint16_t w2_cnt_dragons[W2_CNT_SLOTS];
uint16_t w2_cnt_monsters[W2_CNT_SLOTS];
uint16_t w2_cnt_farms[W2_CNT_SLOTS];
uint16_t w2_cnt_barracks[W2_CNT_SLOTS];
uint16_t w2_cnt_churches[W2_CNT_SLOTS];
uint16_t w2_cnt_towers[W2_CNT_SLOTS];
uint16_t w2_cnt_stables[W2_CNT_SLOTS];
uint16_t w2_cnt_inventors[W2_CNT_SLOTS];
uint16_t w2_cnt_aviaries[W2_CNT_SLOTS];
uint16_t w2_cnt_shipyards[W2_CNT_SLOTS];
uint16_t w2_cnt_halls[W2_CNT_SLOTS];
uint16_t w2_cnt_mills[W2_CNT_SLOTS];
uint16_t w2_cnt_foundries[W2_CNT_SLOTS];
uint16_t w2_cnt_smithies[W2_CNT_SLOTS];
uint16_t w2_cnt_refineries[W2_CNT_SLOTS];
uint16_t w2_cnt_platforms[W2_CNT_SLOTS];
uint16_t w2_cnt_keeps[W2_CNT_SLOTS];
uint16_t w2_cnt_castles[W2_CNT_SLOTS];
uint16_t w2_cnt_portals[W2_CNT_SLOTS];
uint16_t w2_cnt_runestones[W2_CNT_SLOTS];
uint16_t w2_ai_footmen[W2_CNT_SLOTS];
uint16_t w2_ai_catapults[W2_CNT_SLOTS];
uint16_t w2_ai_knights[W2_CNT_SLOTS];
uint16_t w2_ai_archers[W2_CNT_SLOTS];
uint16_t w2_ai_mages[W2_CNT_SLOTS];
uint16_t w2_ai_demolition[W2_CNT_SLOTS];
uint16_t w2_ai_transports[W2_CNT_SLOTS];
uint16_t w2_ai_destroyers[W2_CNT_SLOTS];
uint16_t w2_ai_battleships[W2_CNT_SLOTS];
uint16_t w2_ai_submarines[W2_CNT_SLOTS];
uint16_t w2_ai_flyers[W2_CNT_SLOTS];
uint16_t w2_ai_dragons[W2_CNT_SLOTS];
uint16_t w2_cnt_total_men[W2_CNT_SLOTS];
uint16_t w2_cnt_total_bldgs[W2_CNT_SLOTS];
uint16_t w2_cnt_complete_bldgs[W2_CNT_SLOTS];
uint16_t w2_cnt_factories[W2_CNT_SLOTS];
uint16_t w2_cnt_food[W2_CNT_SLOTS];
uint16_t w2_cnt_bldgs_in_progress[W2_CNT_SLOTS];
uint16_t w2_cnt_men_in_progress[W2_CNT_SLOTS];
uint16_t w2_cnt_dead_men[W2_CNT_SLOTS];
uint16_t w2_cnt_dead_bldgs[W2_CNT_SLOTS];
uint16_t w2_cnt_ai_land[W2_CNT_SLOTS];
uint16_t w2_cnt_ai_sea[W2_CNT_SLOTS];
uint16_t w2_cnt_ai_air[W2_CNT_SLOTS];
uint16_t w2_rescue_total, w2_rescue_npcs;

/* the own counter of a type, or NULL */
static uint16_t *own_counter(int type) {
    switch (type) {
    case 0: case 1: return w2_cnt_footmen;
    case 2: case 3: case 16: case 17: return w2_cnt_workers;
    case 4: case 5: return w2_cnt_catapults;
    case 6: case 7: case 12: case 13: return w2_cnt_knights;
    case 8: case 9: return w2_cnt_archers;
    case 10: case 11: return w2_cnt_casters;
    case 14: case 15: return w2_cnt_demolition;
    case 18: case 19: return w2_cnt_rangers;
    case 26: case 27: return w2_cnt_tankers;
    case 28: case 29: return w2_cnt_transports;
    case 30: case 31: return w2_cnt_destroyers;
    case 32: case 33: return w2_cnt_battleships;
    case 38: case 39: return w2_cnt_submarines;
    case 40: case 41: return w2_cnt_flyers;
    case 42: case 43: return w2_cnt_dragons;
    case 55: case 56: case 57: return w2_cnt_monsters;
    case 58: case 59: return w2_cnt_farms;
    case 60: case 61: return w2_cnt_barracks;
    case 62: case 63: return w2_cnt_churches;
    case 64: case 65: case 96: case 97: case 98: case 99: return w2_cnt_towers;
    case 66: case 67: return w2_cnt_stables;
    case 68: case 69: return w2_cnt_inventors;
    case 70: case 71: return w2_cnt_aviaries;
    case 72: case 73: return w2_cnt_shipyards;
    case 74: case 75: return w2_cnt_halls;
    case 76: case 77: return w2_cnt_mills;
    case 78: case 79: return w2_cnt_foundries;
    case 82: case 83: return w2_cnt_smithies;
    case 84: case 85: return w2_cnt_refineries;
    case 86: case 87: return w2_cnt_platforms;
    case 88: case 89: return w2_cnt_keeps;
    case 90: case 91: return w2_cnt_castles;
    case 101: return w2_cnt_portals;
    case 102: return w2_cnt_runestones;
    default: return NULL;
    }
}

static uint16_t *ai_counter(int type) {
    switch (type) {
    case 0: case 1: return w2_ai_footmen;
    case 4: case 5: return w2_ai_catapults;
    case 6: case 7: case 12: case 13: return w2_ai_knights;
    case 8: case 9: case 18: case 19: return w2_ai_archers;
    case 10: case 11: return w2_ai_mages;
    case 14: case 15: return w2_ai_demolition;
    case 28: case 29: return w2_ai_transports;
    case 30: case 31: return w2_ai_destroyers;
    case 32: case 33: return w2_ai_battleships;
    case 38: case 39: return w2_ai_submarines;
    case 40: case 41: return w2_ai_flyers;
    case 42: case 43: return w2_ai_dragons;
    default: return NULL;
    }
}

/* the counting routine of a type */
enum { R_NONE, R_MAN, R_BUILDING, R_FARM, R_FACTORY, R_TOWN };
static int routine(int t) {
    if (t <= 19 || (t >= 26 && t <= 43) || (t >= 49 && t <= 53) || (t >= 55 && t <= 57)) return R_MAN;
    if (t == 58 || t == 59) return R_FARM;
    if (t == 60 || t == 61 || t == 72 || t == 73 || (t >= 96 && t <= 99)) return R_FACTORY;
    if (t == 74 || t == 75 || (t >= 88 && t <= 91)) return R_TOWN;
    if ((t >= 62 && t <= 71) || (t >= 76 && t <= 87) || t == 101) return R_BUILDING;
    return R_NONE;
}

static void run_routine(const w2_unit *u, int d) {
    int o = u->owner, r = routine(u->type);
    switch (r) {
    case R_MAN:
        if (d < 0) w2_cnt_dead_men[o]++;
        return;
    case R_TOWN: w2_cnt_food[o] = (uint16_t)(w2_cnt_food[o] + d); /* fall through */
    case R_FACTORY:
        if (r != R_FARM) w2_cnt_factories[o] = (uint16_t)(w2_cnt_factories[o] + d);
        break;
    case R_FARM: w2_cnt_food[o] = (uint16_t)(w2_cnt_food[o] + 4 * d); break;
    case R_BUILDING: break;
    default: return;
    }
    w2_cnt_complete_bldgs[o] = (uint16_t)(w2_cnt_complete_bldgs[o] + d);
    if (d < 0) w2_cnt_dead_bldgs[o]++;
}

#define TF_CAN_ATTACK 0x00080000u
#define TF_WORKER 0x00000100u
#define TF_HERO 0x00800000u
#define MOBILE (0x01u | TFB_FLYER | 0x04u | TFB_SHIP | 0x10u) /* walking, flying, rolling, ship, monster */
#define AIM_PASSIVE 0x02

void w2_count_ai(const w2_unit *u, int d) {
    int o = u->owner;
    uint32_t tf = w2_type_flags[u->type];
    if (u->ai.flags & AIM_PASSIVE) return;
    uint16_t *per_type = own_counter(u->type) ? ai_counter(u->type) : NULL;
    if (per_type) per_type[o] = (uint16_t)(per_type[o] + d);
    if (!(tf & MOBILE) || !(tf & TF_CAN_ATTACK)) return;
    uint16_t *group = (tf & TFB_SHIP) ? w2_cnt_ai_sea : (tf & TFB_FLYER) ? w2_cnt_ai_air : (tf & TF_WORKER) ? NULL : w2_cnt_ai_land;
    if (group) group[o] = (uint16_t)(group[o] + d);
}

void w2_count_rescue(const w2_unit *u, int d) {
    w2_rescue_total = (uint16_t)(w2_rescue_total + d);
    if (w2_type_flags[u->type] & TF_HERO) w2_rescue_npcs = (uint16_t)(w2_rescue_npcs + d);
}

static void count(const w2_unit *u, int d) {
    int o = u->owner;
    if (u->uflags & UFB_RESCUE) w2_count_rescue(u, d);
    uint16_t *total = (w2_type_flags[u->type] & TFB_BUILDING) ? w2_cnt_total_bldgs : w2_cnt_total_men;
    total[o] = (uint16_t)(total[o] + d);
    if (!(u->sflags & SFB_COMPLETED)) return;
    uint16_t *c = own_counter(u->type);
    if (c) {
        uint16_t before = c[o];
        c[o] = (uint16_t)(c[o] + d);
        w2_count_shown(u, before, d);
    }
    run_routine(u, d);
    w2_count_ai(u, d);
}

void w2_count_add(const w2_unit *u) { count(u, 1); }
void w2_count_remove(const w2_unit *u) { count(u, -1); }

#define ZERO(a) memset(a, 0, sizeof a)
void w2_counts_reset(void) {
    ZERO(w2_cnt_footmen);
    ZERO(w2_cnt_workers);
    ZERO(w2_cnt_catapults);
    ZERO(w2_cnt_knights);
    ZERO(w2_cnt_archers);
    ZERO(w2_cnt_casters);
    ZERO(w2_cnt_demolition);
    ZERO(w2_cnt_rangers);
    ZERO(w2_cnt_tankers);
    ZERO(w2_cnt_transports);
    ZERO(w2_cnt_destroyers);
    ZERO(w2_cnt_battleships);
    ZERO(w2_cnt_submarines);
    ZERO(w2_cnt_flyers);
    ZERO(w2_cnt_dragons);
    ZERO(w2_cnt_monsters);
    ZERO(w2_cnt_farms);
    ZERO(w2_cnt_barracks);
    ZERO(w2_cnt_churches);
    ZERO(w2_cnt_towers);
    ZERO(w2_cnt_stables);
    ZERO(w2_cnt_inventors);
    ZERO(w2_cnt_aviaries);
    ZERO(w2_cnt_shipyards);
    ZERO(w2_cnt_halls);
    ZERO(w2_cnt_mills);
    ZERO(w2_cnt_foundries);
    ZERO(w2_cnt_smithies);
    ZERO(w2_cnt_refineries);
    ZERO(w2_cnt_platforms);
    ZERO(w2_cnt_keeps);
    ZERO(w2_cnt_castles);
    ZERO(w2_cnt_portals);
    ZERO(w2_cnt_runestones);
    ZERO(w2_ai_footmen);
    ZERO(w2_ai_catapults);
    ZERO(w2_ai_knights);
    ZERO(w2_ai_archers);
    ZERO(w2_ai_mages);
    ZERO(w2_ai_demolition);
    ZERO(w2_ai_transports);
    ZERO(w2_ai_destroyers);
    ZERO(w2_ai_battleships);
    ZERO(w2_ai_submarines);
    ZERO(w2_ai_flyers);
    ZERO(w2_ai_dragons);
    ZERO(w2_cnt_total_men);
    ZERO(w2_cnt_total_bldgs);
    ZERO(w2_cnt_complete_bldgs);
    ZERO(w2_cnt_factories);
    ZERO(w2_cnt_food);
    ZERO(w2_cnt_bldgs_in_progress);
    ZERO(w2_cnt_men_in_progress);
    ZERO(w2_cnt_dead_men);
    ZERO(w2_cnt_dead_bldgs);
    ZERO(w2_cnt_ai_land);
    ZERO(w2_cnt_ai_sea);
    ZERO(w2_cnt_ai_air);
    w2_rescue_total = w2_rescue_npcs = 0;
}
