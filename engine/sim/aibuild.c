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

/* frank-war2 engine: what a computer's building trains or researches when its
 * wait runs out. */
#include "aibuild.h"
#include "aistate.h"
#include "counts.h"
#include "ids.h"
#include "players.h"
#include "rng.h"
#include "tables.h"
#include "training.h"
#include "world.h"

#include <stddef.h>

#define UFB_BUILDING 0x0010
#define CLERICS 0x100000u
#define REQUEST 0x80
#define LIST_END 0xFF
#define SIDE_ORC 1

typedef struct {
    const uint8_t *want; /* the AI record's wanted count */
    const uint16_t *have;
} stock;

static int need(const w2_unit *b, stock s) { return *s.want > s.have[b->owner]; }
static int starting(const w2_unit *b, stock s) { return *s.want && !s.have[b->owner]; }
static int race(const w2_unit *b, int human_type) { return (human_type & ~1) | (b->type & 1); }

/* ---- makes ---- */

enum { MK_GRUNT, MK_WORKER, MK_ARCHER, MK_CATAPULT, MK_KNIGHT, MK_DESTROYER, MK_TRANSPORT, MK_BATTLESHIP,
       MK_TANKER, MK_SUB, MK_MAGE, MK_FLYER, MK_DRAGON };

/* 1 if the make succeeded (the start was tried) */
static int make(w2_unit *b, int what) {
    int o = b->owner, type;
    switch (what) {
    case MK_GRUNT: type = 0; break;
    case MK_WORKER: type = 2; break;
    case MK_ARCHER:
        if (!w2_cnt_mills[o]) return 0;
        type = w2_lvl_ranger[o] ? 18 : 8;
        break;
    case MK_CATAPULT:
        if (!w2_cnt_smithies[o] || !w2_cnt_mills[o]) return 0;
        type = 4;
        break;
    case MK_KNIGHT:
        if (!w2_cnt_smithies[o] || !w2_cnt_stables[o]) return 0;
        type = (w2_spells_known[o] & CLERICS) ? 12 : 6;
        break;
    case MK_DESTROYER: type = 30; break;
    case MK_TRANSPORT:
        if (!w2_cnt_foundries[o]) return 0;
        type = 28;
        break;
    case MK_BATTLESHIP:
        if (!w2_cnt_foundries[o]) return 0;
        type = 32;
        break;
    case MK_TANKER: type = 26; break;
    case MK_SUB:
        if (!w2_cnt_inventors[o]) return 0;
        type = 38;
        break;
    case MK_MAGE: type = 10; break;
    case MK_FLYER:
        if (!w2_cnt_mills[o]) return 0;
        type = 40;
        break;
    default: type = 42; break;
    }
    w2_build_start(b, race(b, type), KIND_TRAIN);
    return 1;
}

/* a choice step: `when` holds (and, with a draw, the draw hits) and the make succeeds */
static int step(w2_unit *b, int when, int what) { return when && make(b, what); }
static int lucky(int site, unsigned mask) { return (w2_rng((unsigned)site) & mask) == 1; }

/* ---- recording ("recording") ---- */

static void record(const w2_unit *b, int request) {
    const uint8_t *list = w2_ai_build_list(b->owner);
    for (int i = 0; i < W2_BUILD_LIST && list[i] != LIST_END; i++)
        if (list[i] == request) {
            w2_ai_built[b->owner][i] = 1;
            *w2_ai_request(b->owner, request) = 0;
        }
}

/* ---- the stocks of one owner ---- */

typedef struct {
    stock grunts, archers, catapults, knights, mages, workers, tankers, destroyers, transports, battleships,
        subs, flyers, dragons;
} stocks;

static stocks stocks_of(const w2_unit *b) {
    const w2_ai_player *a = &w2_ai[b->owner];
    stocks s = {
        {&a->want_footmen, w2_ai_footmen},       {&a->want_archers, w2_ai_archers},
        {&a->want_catapults, w2_ai_catapults},   {&a->want_knights, w2_ai_knights},
        {&a->want_casters, w2_ai_mages},         {&a->want_workers, w2_cnt_workers},
        {&a->want_tankers, w2_cnt_tankers},      {&a->want_destroyers, w2_ai_destroyers},
        {&a->want_transports, w2_ai_transports}, {&a->want_battleships, w2_ai_battleships},
        {&a->want_subs, w2_ai_submarines},       {&a->want_flyers, w2_ai_flyers},
        {&a->want_dragons, w2_ai_dragons},
    };
    return s;
}

/* ---- the units ---- */

static void barracks(w2_unit *b) {
    stocks s = stocks_of(b);
    if (step(b, starting(b, s.grunts), MK_GRUNT)) return;
    if (step(b, starting(b, s.knights), MK_KNIGHT)) return;
    if (step(b, starting(b, s.archers), MK_ARCHER)) return;
    if (step(b, need(b, s.archers) && lucky(0xb0, 3), MK_ARCHER)) return;
    if (step(b, need(b, s.catapults) && lucky(0xb1, 7), MK_CATAPULT)) return;
    if (step(b, need(b, s.knights), MK_KNIGHT)) return;
    if (step(b, need(b, s.grunts), MK_GRUNT)) return;
    if (step(b, starting(b, s.catapults), MK_CATAPULT)) return;
    if (step(b, need(b, s.archers), MK_ARCHER)) return;
    step(b, need(b, s.catapults), MK_CATAPULT);
}

static void shipyard(w2_unit *b) {
    stocks s = stocks_of(b);
    if (step(b, starting(b, s.tankers), MK_TANKER)) return;
    if (step(b, starting(b, s.destroyers), MK_DESTROYER)) return;
    if (step(b, starting(b, s.transports), MK_TRANSPORT)) return;
    if (step(b, need(b, s.destroyers) && lucky(0xb2, 3), MK_DESTROYER)) return;
    if (step(b, need(b, s.battleships) && lucky(0xb3, 7), MK_BATTLESHIP)) return;
    if (step(b, need(b, s.subs) && lucky(0xb4, 7), MK_SUB)) return;
    if (step(b, need(b, s.transports) && lucky(0xb5, 7), MK_TRANSPORT)) return;
    if (step(b, need(b, s.tankers), MK_TANKER)) return;
    if (step(b, need(b, s.destroyers), MK_DESTROYER)) return;
    if (step(b, need(b, s.battleships), MK_BATTLESHIP)) return;
    if (step(b, need(b, s.transports), MK_TRANSPORT)) return;
    step(b, need(b, s.subs), MK_SUB);
}

static void upgrade_to(w2_unit *b, int human_type, int request) {
    if (w2_build_start(b, race(b, human_type), KIND_UPGRADE)) record(b, request);
}

static void hall(w2_unit *b) {
    int o = b->owner;
    if (step(b, need(b, stocks_of(b).workers), MK_WORKER)) return;
    if (b->type == race(b, 74)) {
        if (*w2_ai_request(o, REQUEST + 24) && w2_cnt_barracks[o]) upgrade_to(b, 88, REQUEST + 24);
    } else if (b->type == race(b, 88)) {
        if (*w2_ai_request(o, REQUEST + 25) && w2_cnt_stables[o] && w2_cnt_smithies[o] && w2_cnt_mills[o])
            upgrade_to(b, 90, REQUEST + 25);
    }
}

/* ---- research (tables) ---- */

enum { L_ARROWS, L_SWORDS, L_SHIELDS, L_BOAT_ATTACK, L_BOAT_ARMOUR, L_CATAPULT, L_RANGER, L_LONGBOW, L_SCOUTS,
       L_MARKS, L_SPELL };
enum { PRE_NONE, PRE_KEEP, PRE_RANGERS, PRE_CLERICS };

typedef struct {
    uint8_t k;            /* request 0x80 + k */
    uint8_t entry[2];     /* human, orc */
    uint8_t line, level;  /* research: line and level; spells: L_SPELL */
    uint32_t bit;         /* research bit, or the two spell bits (human, orc) folded below */
    uint32_t orc_bit;
    uint8_t pre;
} row;

static const row mill_rows[] = {
    {0, {4, 6}, L_ARROWS, 0, 0x1, 0, PRE_NONE},          {1, {5, 7}, L_ARROWS, 1, 0x2, 0, PRE_NONE},
    {2, {24, 28}, L_RANGER, 0, 0x10000, 0, PRE_KEEP},    {3, {27, 31}, L_MARKS, 0, 0x80000, 0, PRE_RANGERS},
    {4, {25, 29}, L_LONGBOW, 0, 0x20000, 0, PRE_RANGERS}, {5, {26, 30}, L_SCOUTS, 0, 0x40000, 0, PRE_RANGERS},
};
static const row foundry_rows[] = {
    {12, {12, 14}, L_BOAT_ATTACK, 0, 0x40, 0, PRE_NONE}, {14, {16, 18}, L_BOAT_ARMOUR, 0, 0x100, 0, PRE_NONE},
    {13, {13, 15}, L_BOAT_ATTACK, 1, 0x80, 0, PRE_NONE}, {15, {17, 19}, L_BOAT_ARMOUR, 1, 0x200, 0, PRE_NONE},
};
static const row smithy_rows[] = {
    {6, {0, 2}, L_SWORDS, 0, 0x4, 0, PRE_NONE},       {8, {8, 10}, L_SHIELDS, 0, 0x10, 0, PRE_NONE},
    {7, {1, 3}, L_SWORDS, 1, 0x8, 0, PRE_NONE},       {9, {9, 11}, L_SHIELDS, 1, 0x20, 0, PRE_NONE},
    {10, {22, 20}, L_CATAPULT, 0, 0x1000, 0, PRE_NONE}, {11, {23, 21}, L_CATAPULT, 1, 0x2000, 0, PRE_NONE},
};
static const row church_rows[] = {
    {16, {33, 32}, L_SPELL, 0, CLERICS, CLERICS, PRE_NONE},
    {17, {35, 44}, L_SPELL, 0, 0x2, 0x800, PRE_CLERICS},
    {18, {36, 50}, L_SPELL, 0, 0x8, 0x40000, PRE_CLERICS},
};
static const row tower_rows[] = {
    {19, {37, 45}, L_SPELL, 0, 0x10, 0x2000, PRE_NONE},  {20, {39, 48}, L_SPELL, 0, 0x40, 0x10000, PRE_NONE},
    {21, {40, 47}, L_SPELL, 0, 0x80, 0x8000, PRE_NONE},  {22, {41, 49}, L_SPELL, 0, 0x100, 0x20000, PRE_NONE},
    {23, {42, 51}, L_SPELL, 0, 0x200, 0x80000, PRE_NONE},
};

static const uint8_t *level_of(int line) {
    const uint8_t *const lines[] = {w2_lvl_arrows, w2_lvl_swords,  w2_lvl_shields, w2_lvl_boat_attack,
                                    w2_lvl_boat_armor, w2_lvl_catapult, w2_lvl_ranger, w2_lvl_longbow,
                                    w2_lvl_scouts, w2_lvl_marks};
    return lines[line];
}

static int passes(const w2_unit *b, const row *r, int orc) {
    int o = b->owner;
    if (r->pre == PRE_RANGERS && !w2_lvl_ranger[o]) return 0;
    if (!*w2_ai_request(o, REQUEST + r->k)) return 0;
    if (r->line == L_SPELL) {
        uint32_t bit = orc ? r->orc_bit : r->bit;
        if (r->pre == PRE_CLERICS && !(w2_spells_known[o] & CLERICS)) return 0;
        return !(w2_spells_known[o] & bit) && !(w2_spells_researching[o] & bit);
    }
    if (r->pre == PRE_KEEP && !w2_cnt_keeps[o] && !w2_cnt_castles[o]) return 0;
    return !(w2_tech_researching[o] & r->bit) && level_of(r->line)[o] == r->level;
}

static void research(w2_unit *b, const row *rows, size_t n) {
    int orc = w2_side[b->owner] == SIDE_ORC;
    for (size_t i = 0; i < n; i++) {
        const row *r = &rows[i];
        if (!passes(b, r, orc)) continue;
        int kind = r->line == L_SPELL ? KIND_SPELL : KIND_RESEARCH;
        if (w2_build_start(b, r->entry[orc], kind)) record(b, REQUEST + r->k);
    }
}

#define RESEARCH(b, rows) research(b, rows, sizeof rows / sizeof *rows)

/* the aviary's and inventor's (and mage tower's) brake */
static int behind(const w2_unit *b) {
    stocks s = stocks_of(b);
    return w2_cnt_barracks[b->owner] && starting(b, s.knights) && starting(b, s.grunts);
}

void w2_ai_building_choice(w2_unit *b) {
    if (!(b->sflags & SFB_COMPLETED) || (b->uflags & UFB_BUILDING)) return;
    stocks s = stocks_of(b);
    switch (b->type & ~1) {
    case 60: barracks(b); break;
    case 72: shipyard(b); break;
    case 74: case 88: case 90: hall(b); break;
    case 64: w2_build_start(b, race(b, 96), KIND_UPGRADE); break;
    case 76:
        if (!starting(b, s.archers)) RESEARCH(b, mill_rows);
        break;
    case 78:
        if (!starting(b, s.destroyers)) RESEARCH(b, foundry_rows);
        break;
    case 82:
        if (!(starting(b, s.knights) && starting(b, s.grunts))) RESEARCH(b, smithy_rows);
        break;
    case 62:
        if (!starting(b, s.knights)) RESEARCH(b, church_rows);
        break;
    case 80:
        if (behind(b)) break;
        if (step(b, starting(b, s.mages), MK_MAGE)) break;
        RESEARCH(b, tower_rows);
        step(b, need(b, s.mages), MK_MAGE);
        break;
    case 70:
        if (!behind(b)) step(b, need(b, s.dragons), MK_DRAGON);
        break;
    case 68:
        if (!behind(b)) step(b, need(b, s.flyers), MK_FLYER);
        break;
    default: break;
    }
}
