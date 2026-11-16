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

/* frank-war2 engine: when a game is won or lost: the timer, the standard
 * check, the per-mission routines and their set-ups. */
#include "victory.h"
#include "counts.h"
#include "footprint.h"
#include "hooks.h"
#include "ids.h"
#include "players.h"
#include "unitpass.h"

#include <stddef.h>

#define WIN_GENOCIDE 0x0100
#define WIN_RESCUE 0x0200
#define WIN_EXIT 0x0400
#define HERO_RESCUE 0x1000
#define CH_LOSS 0x080u
#define CH_WIN 0x100u
#define CH_NO_VICTORY 0x200u
#define WORKER_COST 400
#define CHECK_PERIOD 200
#define DEMO_LENGTH 1400
#define NET_PLAYERS 8
#define NEUTRAL 15

uint16_t w2_rescued[W2_PLAYER_SLOTS], w2_captured[W2_PLAYER_SLOTS];
uint16_t w2_vic_condition, w2_vic_target, w2_vic_region;

typedef enum {
    R_STANDARD, R_WIN, R_LOSE, R_DEMO, R_MULTI,
    R_BUILD, R_PLATFORMS, R_H7, R_H8, R_H10, R_H11, R_H12, R_H13, R_H14, R_O8, R_O9,
    R_XH1, R_XH2, R_XH3, R_XH4, R_XH5, R_XH6, R_XH7, R_XH9, R_XH10, R_XH11, R_XH12,
    R_XO1, R_XO2, R_XO4, R_XO5, R_XO7, R_XO9, R_XO10, R_XO11, R_XO12,
} routine;

enum { GO_ON, LOST, WON };

static routine chosen, pending;
static uint16_t timer;

/* spell bits */
enum {
    SPL_VISION = 0x1, SPL_HEAL = 0x2, S_AREA_HEAL = 0x4, SPL_EXORCISM = 0x8, S_FLAME_SHIELD = 0x10, SPL_FIREBALL = 0x20,
    SPL_SLOW = 0x40, SPL_INVISIBLE = 0x80, SPL_POLYMORPH = 0x100, SPL_BLIZZARD = 0x200, SPL_EYE = 0x400, SPL_BLOODLUST = 0x800,
    S_RAISE_DEAD = 0x2000, S_DEATH_COIL = 0x4000, SPL_WHIRLWIND = 0x8000, SPL_HASTE = 0x10000, SPL_ARMOUR = 0x20000,
    SPL_RUNES = 0x40000, SPL_ROT = 0x80000, SPL_CLERICS = 0x100000,
};
#define HUMAN_NINE (SPL_VISION | SPL_HEAL | SPL_EXORCISM | S_FLAME_SHIELD | SPL_FIREBALL | SPL_SLOW | SPL_INVISIBLE | SPL_BLIZZARD | SPL_POLYMORPH)

static int L(void) { return w2_local_slot; }
static int near_dead(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) != 0; }

static uint16_t effective_men(int p) {
    return (uint16_t)(w2_cnt_total_men[p] - (w2_cnt_tankers[p] + w2_cnt_transports[p] + w2_cnt_flyers[p]));
}

/* a human slot is never alive in single player */
static int alive(int p) { return w2_owner_type[p] != OWNER_HUMAN && (effective_men(p) || w2_cnt_total_bldgs[p]); }

/* any slot 0..7 other than L (and other than `skip`) with a nonzero count */
static int others_have(const uint16_t *count, int skip) {
    for (int p = 0; p < NET_PLAYERS; p++)
        if (p != L() && p != skip && count[p]) return 1;
    return 0;
}

static int rescue_done(void) { return w2_rescued[L()] >= w2_vic_target; }

static int rescue_possible(void) {
    uint16_t m = (w2_rescue_npcs || (w2_rescued[L()] & HERO_RESCUE)) ? HERO_RESCUE : 0;
    m = (uint16_t)(m + (w2_rescued[L()] & ~HERO_RESCUE) + w2_rescue_total);
    return m >= w2_vic_target;
}

static int decide(routine r) {
    pending = r;
    return r == R_WIN ? WON : LOST;
}

static int genocide_won(void) {
    for (int p = 0; p < NET_PLAYERS; p++) {
        if (p == L()) continue;
        if (w2_cnt_total_bldgs[p] || effective_men(p) > 0) return 0;
    }
    return 1;
}

static int standard(void) {
    if (w2_cheats & CH_WIN) return decide(R_WIN);
    if (w2_cheats & CH_LOSS) return decide(R_LOSE);
    int l = L();
    if (!w2_cnt_men_in_progress[l] && !w2_cnt_bldgs_in_progress[l] && !w2_cnt_total_men[l]) {
        if (!w2_cnt_factories[l] || w2_gold[l] < WORKER_COST) return decide(R_LOSE);
    } else if (w2_vic_condition & WIN_GENOCIDE) {
        return genocide_won() ? decide(R_WIN) : GO_ON;
    }
    if (w2_vic_condition & (WIN_RESCUE | WIN_EXIT)) {
        if (rescue_done()) return decide(R_WIN);
        if (!rescue_possible()) return decide(R_LOSE);
    }
    return GO_ON;
}

static int genocide_check(void) {
    uint16_t keep = w2_vic_condition;
    w2_vic_condition = WIN_GENOCIDE;
    int r = standard();
    w2_vic_condition = keep;
    return r;
}

/* ---- scanning by type ---- */

typedef struct {
    int count, lost;
    w2_unit *found[4];
} scan;

static int one_of(int type, const uint8_t *types, int n) {
    for (int i = 0; i < n; i++)
        if (types[i] == type) return 1;
    return 0;
}

/* walk slots 0..599 for up to `most` units of the types; stop at the first lost one */
static scan scan_types(const uint8_t *types, int n, int most) {
    scan s = {0, 0, {NULL}};
    for (int i = 0; i < W2_UNIT_SLOTS && s.count < most; i++) {
        w2_unit *u = &w2_units[i];
        if (!one_of(u->type, types, n)) continue;
        if (near_dead(u)) {
            s.lost = 1;
            return s;
        }
        s.found[s.count++] = u;
    }
    return s;
}

/* the common "lost → LOSE; stop. Fewer → LOSE; stop" (1 if the routine must stop) */
static int heroes_missing(const uint8_t *types, int n, int most, scan *out) {
    scan s = scan_types(types, n, most);
    if (out) *out = s;
    if (s.lost || s.count < most) {
        pending = R_LOSE;
        return 1;
    }
    return 0;
}

static void enter_rescue(w2_unit *u) {
    if (u->uflags & UFB_RESCUE) return;
    w2_rescued[u->owner]--;
    u->uflags |= UFB_RESCUE;
    w2_count_rescue(u, 1);
}

/* ---- routines ---- */

static void build(void) {
    standard();
    if (w2_cnt_barracks[L()] && w2_cnt_farms[L()] >= 4) pending = R_WIN;
}

static void platforms(void) {
    standard();
    if (w2_cnt_platforms[L()] >= 4) pending = R_WIN;
}

static void h7(void) {
    standard();
    if (!others_have(w2_cnt_refineries, -1)) pending = R_WIN;
}

static void h8(void) {
    if (genocide_check() == WON) pending = (w2_cnt_castles[L()] || (w2_cheats & CH_WIN)) ? R_WIN : R_H8;
}

static void h11(void) {
    standard();
    if (w2_captured[L()]) {
        w2_vic_condition = WIN_GENOCIDE;
        pending = R_STANDARD;
    }
}

static void h12(void) {
    standard();
    if (!others_have(w2_cnt_transports, -1) && !others_have(w2_cnt_platforms, -1) && !others_have(w2_cnt_shipyards, -1))
        pending = R_WIN;
}

static void h14(void) {
    standard();
    if (!w2_cnt_portals[NEUTRAL]) pending = R_WIN;
}

static void o8(void) {
    int stone = 0, castle = 0;
    standard();
    for (int p = 0; p < NET_PLAYERS; p++) {
        if (w2_cnt_runestones[p]) stone = 1;
        if (p != L() && w2_cnt_castles[p]) castle = 1;
    }
    if (!stone) pending = R_LOSE;
    else if (!castle && w2_cnt_runestones[L()]) pending = R_WIN;
}

static void o9(void) {
    int yard = 0, fortress = 0;
    standard();
    if (!w2_cnt_castles[L()] || !w2_cnt_shipyards[L()]) return;
    for (const w2_unit *u = w2_unit_list[L()]; u; u = u->next) {
        if (!(u->sflags & SFB_COMPLETED)) continue;
        if (u->type == 73 && w2_on_region(u, w2_vic_region)) yard = 1;
        if (u->type == 91 && w2_on_region(u, w2_vic_region)) fortress = 1;
    }
    if (yard && fortress) pending = R_WIN;
}

static void xh1(void) {
    static const uint8_t heroes[] = {46, 44, 20};
    standard();
    scan s = scan_types(heroes, 3, 3);
    if (s.lost) {
        pending = R_LOSE;
        return;
    }
    if (s.count < 3) pending = R_LOSE;
    if (rescue_done()) pending = R_WIN;
    else if (!rescue_possible()) pending = R_LOSE;
}

static void xh2(void) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++)
        if (w2_units[i].type == 46) {
            if (near_dead(&w2_units[i])) pending = R_LOSE;
            goto found;
        }
    pending = R_LOSE;
found:
    genocide_check();
}

static void xh3(void) {
    static const uint8_t turalyon[] = {44};
    scan s;
    standard();
    if (heroes_missing(turalyon, 1, 1, &s)) return;
    for (int p = 0; p < NET_PLAYERS; p++)
        if (p != L() && p != 4 && (w2_cnt_keeps[p] || w2_cnt_castles[p])) return;
    enter_rescue(s.found[0]);
    w2_vic_condition |= WIN_RESCUE;
    pending = R_STANDARD;
}

static void xh4(void) {
    standard();
    for (int p = 0; p < NET_PLAYERS; p++)
        if (p != L() && p != 7 && alive(p)) return;
    pending = w2_cnt_castles[L()] ? R_WIN : R_XH4;
}

static void xh5(void) {
    standard();
    if (w2_cnt_shipyards[L()] < 3 || others_have(w2_cnt_shipyards, -1)) return;
    pending = R_WIN;
}

static void xh6(void) {
    static const uint8_t heroes[] = {44, 46};
    scan s;
    standard();
    if (heroes_missing(heroes, 2, 2, &s) || alive(4)) return;
    for (int i = s.count - 1; i >= 0; i--) enter_rescue(s.found[i]);
    w2_vic_condition |= WIN_RESCUE;
    pending = R_STANDARD;
}

static void xh7(void) {
    int count = 0, deathwing = 0;
    standard();
    for (int i = 0; i < W2_UNIT_SLOTS && (count < 3 || !deathwing); i++) {
        const w2_unit *u = &w2_units[i];
        if (u->type == 35 && !near_dead(u)) deathwing = 1;
        if (u->type != 20 && u->type != 24 && u->type != 22) continue;
        if (near_dead(u)) {
            pending = R_LOSE;
            return;
        }
        count++;
    }
    if (count < 3) {
        pending = R_LOSE;
        return;
    }
    if (deathwing || others_have(w2_cnt_aviaries, -1)) return;
    pending = R_WIN;
}

static void xh9(void) {
    standard();
    if (w2_cnt_castles[5] || w2_cnt_runestones[4]) return;
    pending = R_WIN;
}

static void xh10(void) {
    static const uint8_t heroes[] = {46, 24, 44, 20};
    standard();
    if (heroes_missing(heroes, 4, 4, NULL)) return;
    genocide_check();
    for (int p = 0; p < NET_PLAYERS; p++)
        if (p != L() && w2_gold[p] >= WORKER_COST) return;
    pending = R_WIN;
}

static void xh11(void) {
    static const uint8_t heroes[] = {24, 44, 20};
    if (heroes_missing(heroes, 3, 3, NULL)) return;
    genocide_check();
}

static void xh12(void) {
    static const uint8_t khadgar[] = {24};
    standard();
    if (heroes_missing(khadgar, 1, 1, NULL) || w2_cnt_portals[NEUTRAL]) return;
    pending = R_WIN;
}

static void xo1(void) {
    standard();
    int i = 0;
    while (i < W2_UNIT_SLOTS && w2_units[i].type != 25) i++;
    if (i < W2_UNIT_SLOTS && near_dead(&w2_units[i])) {
        pending = R_LOSE;
        return;
    }
    if (i == W2_UNIT_SLOTS) pending = R_LOSE;
    if (w2_cnt_casters[6] || w2_cnt_total_bldgs[6]) return;
    pending = R_WIN;
}

static void xo2(void) {
    static const uint8_t heroes[] = {47, 23};
    genocide_check();
    scan s = scan_types(heroes, 2, 2);
    if (s.lost || s.count < 2) pending = R_LOSE;
}

static void xo4(void) {
    static const uint8_t teron[] = {21};
    genocide_check();
    scan s = scan_types(teron, 1, 1);
    if (s.lost || s.count < 1) pending = R_LOSE;
}

static void xo5(void) {
    standard();
    if (!w2_cnt_aviaries[2] && !w2_cnt_aviaries[L()]) {
        pending = R_LOSE;
        return;
    }
    if (!w2_cnt_aviaries[L()] || w2_cnt_dragons[2]) return;
    pending = R_WIN;
}

static void xo7(void) {
    standard();
    if (w2_cnt_shipyards[L()] < 5) return;
    const uint16_t *fleet[] = {w2_cnt_shipyards, w2_cnt_tankers, w2_cnt_destroyers, w2_cnt_battleships, w2_cnt_submarines};
    for (int p = 0; p < NET_PLAYERS; p++) {
        if (p == L()) continue;
        for (int k = 0; k < 5; k++)
            if (fleet[k][p]) return;
    }
    pending = R_WIN;
}

static void xo9(void) {
    standard();
    for (const w2_unit *u = w2_unit_list[1]; u; u = u->next)
        if (u->type == 56) {
            if (near_dead(u)) pending = R_WIN;
            return;
        }
    pending = R_WIN;
}

static void xo10(void) {
    if (standard() == LOST) return;
    const w2_unit *mage = NULL;
    for (int i = 0; i < W2_UNIT_SLOTS && !mage; i++) {
        const w2_unit *u = &w2_units[i];
        if (u->type == 10 && (u->owner == 4 || u->owner == L())) mage = u;
    }
    if (!mage || near_dead(mage)) {
        pending = R_LOSE;
        return;
    }
    if (!alive(6) && !alive(0) && !alive(2) && !(mage->uflags & UFB_RESCUE)) pending = R_WIN;
}

static void xo11(void) {
    standard();
    int men = w2_cnt_total_men[3] - (w2_cnt_tankers[3] + w2_cnt_transports[3] + w2_cnt_flyers[3]);
    if (w2_cnt_total_bldgs[3] || men > 0) return;
    pending = R_WIN;
}

static void xo12(void) {
    if (standard() != GO_ON) return;
    if (!w2_cnt_portals[NEUTRAL] && !w2_cnt_portals[L()]) {
        pending = R_LOSE;
        return;
    }
    if (genocide_check() == WON) pending = w2_cnt_portals[L()] ? R_WIN : R_XO12;
}

/* ---- set-ups ---- */

static void each_in_list(int slot, int type, void (*fn)(w2_unit *)) {
    for (w2_unit *u = w2_unit_list[slot]; u; u = u->next)
        if (u->type == type && !near_dead(u)) fn(u);
}

static void drop_rescue(w2_unit *u) {
    w2_count_remove(u);
    u->uflags &= (uint16_t)~UFB_RESCUE;
    w2_count_add(u);
}

static void add_rescue(w2_unit *u) {
    w2_count_remove(u);
    u->uflags |= UFB_RESCUE;
    w2_count_add(u);
}

static void runestone_hp(void) {
    for (int p = 0; p < NET_PLAYERS; p++)
        for (w2_unit *u = w2_unit_list[p]; u; u = u->next)
            if (u->type == 102) u->hp = 400;
}

static routine set_up(routine r) {
    int l = L();
    switch (r) {
    case R_H8:
        w2_convert(4, 2, 16, 0);
        w2_enemy[l][4] = w2_enemy[4][l] = 1;
        w2_selection_colors();
        break;
    case R_H10:
        w2_convert(4, 2, 16, 1);
        w2_vic_condition = WIN_RESCUE;
        return R_STANDARD;
    case R_H13:
        each_in_list(3, 50, drop_rescue);
        w2_vic_condition = WIN_GENOCIDE;
        return R_STANDARD;
    case R_XO2: w2_spells_known[l] |= SPL_EYE | SPL_BLOODLUST; break;
    case R_XO9:
        w2_spells_known[1] |= SPL_EXORCISM | SPL_HEAL | SPL_CLERICS;
        w2_convert(1, 6, 12, 1);
        break;
    case R_XO12:
        each_in_list(NEUTRAL, 101, add_rescue);
        w2_spells_known[l] |= SPL_EYE | SPL_BLOODLUST | SPL_RUNES | S_RAISE_DEAD | S_DEATH_COIL | SPL_WHIRLWIND | SPL_HASTE |
                              SPL_ARMOUR | SPL_ROT;
        break;
    case R_XH1: w2_spells_known[l] |= SPL_HEAL | SPL_EXORCISM; break;
    case R_XH3:
    case R_XH6: w2_spells_known[l] |= SPL_VISION | SPL_HEAL | SPL_EXORCISM; break;
    case R_XH7:
        w2_spells_known[l] |= SPL_HEAL | SPL_EXORCISM | S_FLAME_SHIELD | SPL_FIREBALL | SPL_SLOW | SPL_INVISIBLE | SPL_BLIZZARD | SPL_CLERICS;
        w2_convert(l, 6, 12, 1);
        w2_convert(3, 6, 12, 1);
        break;
    case R_XH9: runestone_hp(); break;
    case R_XH10: w2_spells_known[l] |= HUMAN_NINE; break;
    case R_XH11:
        w2_spells_known[l] |= HUMAN_NINE;
        w2_convert(1, 6, 12, 1);
        w2_convert(0, 6, 12, 1);
        break;
    case R_XH12: w2_spells_known[l] |= HUMAN_NINE | S_AREA_HEAL; break;
    default: break;
    }
    return r;
}

typedef struct {
    uint8_t routine;
    uint16_t c, target;
} mission;

#define STD(c, t) {R_STANDARD, c, t}
#define GEN STD(WIN_GENOCIDE, 0)
#define NAMED(r) {r, 0, 0}
#define NAMED_T(r, t) {r, 0, t}
static const mission missions[52] = {
    /* Tides of Darkness, human / orc, missions 1..14 */
    NAMED(R_BUILD), NAMED(R_BUILD), STD(WIN_RESCUE, 1), STD(WIN_RESCUE, 0x1001), NAMED(R_PLATFORMS), NAMED(R_PLATFORMS),
    GEN, GEN, GEN, GEN, GEN, STD(WIN_RESCUE, 0x1001), NAMED(R_H7), GEN, NAMED(R_H8), NAMED(R_O8),
    STD(WIN_RESCUE, 0x1001), NAMED(R_O9), NAMED_T(R_H10, 4), GEN, NAMED(R_H11), GEN, NAMED(R_H12), GEN,
    NAMED(R_H13), GEN, NAMED(R_H14), GEN,
    /* Beyond the Dark Portal, missions 1..12 */
    NAMED_T(R_XH1, 3), NAMED(R_XO1), NAMED(R_XH2), NAMED(R_XO2), NAMED_T(R_XH3, 1), GEN, NAMED(R_XH4), NAMED(R_XO4),
    NAMED(R_XH5), NAMED(R_XO5), NAMED_T(R_XH6, 2), NAMED(R_XO4), NAMED(R_XH7), NAMED(R_XO7), GEN, GEN,
    NAMED(R_XH9), NAMED(R_XO9), NAMED(R_XH10), NAMED(R_XO10), NAMED(R_XH11), NAMED(R_XO11), NAMED(R_XH12),
    NAMED(R_XO12),
};

void w2_victory_choose(int index) {
    if (index < 0 || index >= 52) {
        w2_vic_condition = WIN_GENOCIDE;
        chosen = R_STANDARD;
        return;
    }
    w2_vic_condition = missions[index].c;
    w2_vic_target = missions[index].target;
    chosen = (routine)missions[index].routine;
}

int w2_victory_wants_region(void) { return chosen == R_O9; }

void w2_victory_setup(void) {
    timer = 1;
    if (w2_demo_mode()) {
        timer = DEMO_LENGTH;
        pending = R_DEMO;
    } else if (w2_multiplayer) {
        pending = R_MULTI;
    } else {
        pending = set_up(chosen);
    }
}

static void run(routine r) {
    static void (*const routines[])(void) = {
        [R_BUILD] = build, [R_PLATFORMS] = platforms, [R_H7] = h7, [R_H8] = h8, [R_H11] = h11, [R_H12] = h12,
        [R_H14] = h14, [R_O8] = o8, [R_O9] = o9, [R_XH1] = xh1, [R_XH2] = xh2, [R_XH3] = xh3, [R_XH4] = xh4,
        [R_XH5] = xh5, [R_XH6] = xh6, [R_XH7] = xh7, [R_XH9] = xh9, [R_XH10] = xh10, [R_XH11] = xh11,
        [R_XH12] = xh12, [R_XO1] = xo1, [R_XO2] = xo2, [R_XO4] = xo4, [R_XO5] = xo5, [R_XO7] = xo7,
        [R_XO9] = xo9, [R_XO10] = xo10, [R_XO11] = xo11, [R_XO12] = xo12,
    };
    switch (r) {
    case R_STANDARD: standard(); break;
    case R_WIN: w2_game_won(); break;
    case R_LOSE: w2_game_lost(); break;
    case R_DEMO: w2_demo_over(); break;
    case R_MULTI: w2_victory_multiplayer(); break;
    default:
        if ((size_t)r < sizeof routines / sizeof *routines && routines[r]) routines[r]();
        break;
    }
}

void w2_victory_step(void) {
    if (!w2_multiplayer && !w2_demo_mode() && (w2_cheats & CH_NO_VICTORY)) return;
    if (timer--) return;
    timer = CHECK_PERIOD;
    run(pending);
}
