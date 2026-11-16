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

/* frank-war2 engine: a map's PUD into the game: pass 1 and the default
 * tables, pass 2 and what each unit record makes, the cell conversion
 *. */
#include "mapload.h"
#include "aistate.h"
#include "aitactics.h"
#include "archive.h"
#include "counts.h"
#include "hooks.h"
#include "ids.h"
#include "lifecycle.h"
#include "map.h"
#include "players.h"
#include "pud.h"
#include "tables.h"
#include "terrain.h"
#include "victory.h"
#include "world.h"

#include <string.h>

#define TFB_MOBILE 0x0000001Fu
#define RSC_PASSIVE 6
#define RSC_ACTIVE 7
#define DEFAULT_AMOUNT 120
#define TABLE_MAX 8192

uint8_t w2_era;
char w2_map_desc[33];
static uint16_t map_height;

static uint32_t *const allowed_tables[6] = {w2_allowed_units, w2_spells_known, w2_spells_allowed,
                                            w2_spells_researching, w2_tech_allowed, w2_tech_researching};

static int load_default(unsigned id, int units) {
    static uint8_t buf[TABLE_MAX];
    int32_t n = w2_arc_size(id);
    if (n < 0 || n > TABLE_MAX || w2_arc_read(id, 0, buf, (size_t)n) != (size_t)n) return -1;
    return units ? w2_units_load(buf, (size_t)n, 0) : w2_upgrades_load(buf, (size_t)n);
}

int w2_map_header(const uint8_t *pud, size_t len) {
    uint32_t allowed[6 * W2_SLOTS];
    for (int k = 0; k < 6; k++)
        for (int p = 0; p < W2_SLOTS; p++) allowed[k * W2_SLOTS + p] = allowed_tables[k][p];
    uint16_t era = 0, width = 0;
    w2_pud_dest d;
    memset(&d, 0, sizeof d);
    memset(w2_map_desc, 0, sizeof w2_map_desc);
    d.desc = w2_map_desc;
    d.owner = w2_owner_type, d.side = w2_side, d.ai = w2_ai_script;
    d.era = &era, d.width = &width, d.height = &map_height;
    d.gold = w2_gold, d.lumber = w2_lumber, d.oil = w2_oil;
    d.allowed = allowed;
    int units_from_map = 0, upgrades_from_map = 0;
    if (w2_pud_pass1(pud, len, &d, &units_from_map, &upgrades_from_map)) return -1;
    for (int k = 0; k < 6; k++)
        for (int p = 0; p < W2_SLOTS; p++) allowed_tables[k][p] = allowed[k * W2_SLOTS + p];
    w2_map_size = width;
    w2_era = (uint8_t)era;
    if (!units_from_map && load_default(W2_UNIT_TABLE_ID, 1)) return -1;
    if (!upgrades_from_map && load_default(W2_UPGRADE_TABLE_ID, 0)) return -1;
    return 0;
}

static void start_view(void *ctx, int x, int y) {
    (void)ctx;
    w2_map_start_view(x, y);
}

/* a record's unit, and what its data byte does */
static void place(void *ctx, int x, int y, int type, int owner, unsigned data) {
    (void)ctx;
    w2_unit *u = w2_create_unit(x * 32, y * 32, type, owner);
    if (!u) return;
    if (w2_owner_type[u->owner] == RSC_ACTIVE || w2_owner_type[u->owner] == RSC_PASSIVE) {
        u->uflags |= UFB_RESCUE;
        w2_count_rescue(u, 1);
    }
    unsigned v = data & 0xFF;
    uint32_t tf = w2_type_flags[u->type];
    if (u->type == TYPE_GOLD_MINE || u->type == TYPE_OIL_PATCH || (tf & TFB_OIL_PLATFORM)) {
        u->task.bldg.gold = (uint16_t)((v ? v : DEFAULT_AMOUNT) * 25);
    } else if (v) {
        w2_count_ai(u, -1);
        u->ai.flags |= AIB_PASSIVE;
        if ((tf & TFB_MOBILE) && (tf & TFB_CAN_ATTACK) && !(tf & TFB_WORKER)) w2_ai_set_order(u, AIO_DEFEND, u->at);
    }
}

int w2_map_body(const uint8_t *pud, size_t len, int one_peasant) {
    w2_pud_dest d;
    memset(&d, 0, sizeof d);
    d.owner = w2_owner_type, d.side = w2_side;
    d.width = &w2_map_size, d.height = &map_height;
    d.cells = w2_cells, d.squares = w2_squares, d.regions = w2_regions;
    d.circle_victory = w2_victory_wants_region();
    d.circle_region = &w2_vic_region;
    d.one_peasant = one_peasant;
    d.local_slot = w2_local_slot;
    d.start_at = start_view;
    d.unit = place;
    if (w2_pud_pass2(pud, len, &d)) return -1;
    return w2_convert_cells(w2_era);
}
