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

/* frank-war2 engine: the AI's book-keeping of its build list (built and
 * requested marks), the alerts for created and killed units, and when the
 * strategy and tactics steps run. */
#include "aiplan.h"
#include "aiscript.h"
#include "aistate.h"
#include "aiwaves.h"
#include "sites.h"
#include "counts.h"
#include "hooks.h"
#include "aitactics.h"
#include "aiworkers.h"
#include "ids.h"
#include "players.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

#define REQUESTS 27
#define LIST_END 0xFF
#define REQUEST 0x80
#define STEP_PERIOD 50

/* request values (0x80 + k) */
enum {
    RQ_ARROWS1 = REQUEST, RQ_ARROWS2, RQ_RANGERS, RQ_SKILL1, RQ_SKILL2, RQ_SKILL3, RQ_SWORDS1, RQ_SWORDS2,
    RQ_SHIELDS1, RQ_SHIELDS2, RQ_CATAPULT1, RQ_CATAPULT2, RQ_BOAT_ATTACK1, RQ_BOAT_ATTACK2, RQ_BOAT_ARMOUR1,
    RQ_BOAT_ARMOUR2, RQ_CLERICS, RQ_CLERIC1, RQ_CLERIC2, RQ_WIZARD1, RQ_WIZARD2, RQ_WIZARD3, RQ_WIZARD4,
    RQ_WIZARD5, RQ_KEEP, RQ_CASTLE
};

uint8_t w2_ai_built[W2_PLAYER_SLOTS][W2_BUILD_LIST];
static uint8_t requested[W2_PLAYER_SLOTS * REQUESTS];
static uint16_t strategy_wait, tactics_wait;

uint8_t *w2_ai_request(int slot, int value) { return &requested[slot * REQUESTS + value]; }

static int computer(int slot) { return w2_owner_type[slot] == OWNER_COMPUTER; }
static int is_building(const w2_unit *u) { return (w2_type_flags[u->type] & TFB_BUILDING) != 0; }
static int race_type(const w2_unit *u, int entry) { return (entry & ~1) | (u->type & 1); }

/* mark every entry equal to `value` */
static void mark_all(int slot, int value) {
    const uint8_t *list = w2_ai_build_list(slot);
    for (int i = 0; i < W2_BUILD_LIST && list[i] != LIST_END; i++)
        if (list[i] == value) w2_ai_built[slot][i] = 1;
}

/* mark the first unmarked entry equal to `value` */
static void mark_first(int slot, int value) {
    const uint8_t *list = w2_ai_build_list(slot);
    for (int i = 0; i < W2_BUILD_LIST && list[i] != LIST_END; i++)
        if (list[i] == value && !w2_ai_built[slot][i]) {
            w2_ai_built[slot][i] = 1;
            return;
        }
}

/* from research levels and spells */
static void mark_research(int p) {
    static const struct {
        uint32_t bits;
        uint8_t value;
    } spells[] = {
        {0x100000, RQ_CLERICS},          {0x002 | 0x800, RQ_CLERIC1},  {0x008 | 0x40000, RQ_CLERIC2},
        {0x010 | 0x2000, RQ_WIZARD1},    {0x040 | 0x10000, RQ_WIZARD2}, {0x080 | 0x8000, RQ_WIZARD3},
        {0x100 | 0x20000, RQ_WIZARD4},   {0x200 | 0x80000, RQ_WIZARD5},
    };
    const struct {
        const uint8_t *level;
        uint8_t first;
        uint8_t two;
    } lines[] = {
        {w2_lvl_arrows, RQ_ARROWS1, 1},          {w2_lvl_swords, RQ_SWORDS1, 1},
        {w2_lvl_shields, RQ_SHIELDS1, 1},        {w2_lvl_boat_attack, RQ_BOAT_ATTACK1, 1},
        {w2_lvl_boat_armor, RQ_BOAT_ARMOUR1, 1}, {w2_lvl_catapult, RQ_CATAPULT1, 1},
        {w2_lvl_ranger, RQ_RANGERS, 0},          {w2_lvl_marks, RQ_SKILL1, 0},
        {w2_lvl_longbow, RQ_SKILL2, 0},          {w2_lvl_scouts, RQ_SKILL3, 0},
    };
    for (size_t i = 0; i < sizeof lines / sizeof *lines; i++) {
        if (lines[i].level[p] > 0) mark_all(p, lines[i].first);
        if (lines[i].two && lines[i].level[p] > 1) mark_all(p, lines[i].first + 1);
    }
    for (size_t i = 0; i < sizeof spells / sizeof *spells; i++)
        if (w2_spells_known[p] & spells[i].bits) mark_all(p, spells[i].value);
}

void w2_ai_start(void) {
    memset(w2_ai_built, 0, sizeof w2_ai_built);
    memset(requested, 0, sizeof requested);
    memset(w2_ai, 0, sizeof w2_ai);
    w2_ai_workers_reset();
    w2_ai_load();
    strategy_wait = tactics_wait = 1;
    w2_ai_scripts_start();
    for (int p = 0; p < W2_PLAYER_SLOTS; p++)
        if (computer(p)) mark_research(p);
}

void w2_ai_mark_existing(void) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        const w2_unit *u = &w2_units[i];
        if (!is_building(u) || (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) || !computer(u->owner)) continue;
        int kind = u->type & ~1;
        if (kind == 96 || kind == 98) {
            mark_first(u->owner, 64);
        } else if (kind == 88) {
            mark_all(u->owner, RQ_KEEP);
            mark_first(u->owner, 74);
        } else if (kind == 90) {
            mark_all(u->owner, RQ_KEEP);
            mark_all(u->owner, RQ_CASTLE);
            mark_first(u->owner, 74);
        } else {
            mark_first(u->owner, kind);
        }
    }
}

/* "requesting", for a slot with no workers */
void w2_ai_request_next(int slot) {
    const uint8_t *list = w2_ai_build_list(slot);
    int limit = w2_ai[slot].build_limit;
    for (int i = 0; list[i] != LIST_END && i < limit && i < W2_BUILD_LIST; i++) {
        if (w2_ai_built[slot][i]) continue;
        if (list[i] & REQUEST) {
            *w2_ai_request(slot, list[i]) = 1;
            return;
        }
    }
}

/* ---- and the kill side ---- */

static int entry_of(const w2_unit *u, int want_built) {
    const uint8_t *list = w2_ai_build_list(u->owner);
    for (int i = 0; i < W2_BUILD_LIST && list[i] != LIST_END; i++)
        if (u->type == race_type(u, list[i]) && w2_ai_built[u->owner][i] == want_built) return i;
    return -1;
}

void w2_ai_unit_created(w2_unit *u) {
    w2_ai_unit_init(u);
    if (!computer(u->owner) || !is_building(u)) return;
    w2_reserve_around(u);
    int i = entry_of(u, 0);
    if (i >= 0) w2_ai_built[u->owner][i] = 1;
}

void w2_ai_unit_killed(w2_unit *u) {
    int o = u->owner;
    if (!computer(o)) return;
    if (is_building(u)) {
        int i = entry_of(u, 1);
        if (i >= 0) w2_ai_built[o][i] = 0;
        if (w2_cnt_total_bldgs[o] - w2_cnt_platforms[o] < 3) w2_ai_last_stand(o);
    } else if (w2_type_flags[u->type] & TFB_WORKER) {
        w2_ai_worker_lost(u);
    }
}

void w2_ai_strategy_pass(void) {
    w2_ai_scripts_run();
    if (!--strategy_wait) {
        strategy_wait = STEP_PERIOD;
        w2_ai_strategy_run();
        for (int p = 0; p < W2_PLAYER_SLOTS; p++)
            if (computer(p) && !w2_cnt_workers[p]) w2_ai_request_next(p);
    }
    if (!--tactics_wait) {
        tactics_wait = STEP_PERIOD;
        w2_ai_tactics_step();
    }
}
