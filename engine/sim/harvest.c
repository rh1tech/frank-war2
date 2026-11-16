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

/* frank-war2 engine: gold, lumber and oil. */
#include "harvest.h"
#include "anim.h"
#include "counts.h"
#include "facing.h"
#include "fog.h"
#include "footprint.h"
#include "hooks.h"
#include "dropoff.h"
#include "targeting.h"
#include "aiworkers.h"
#include "dispatch.h"
#include "formation.h"
#include "ids.h"
#include "lifecycle.h"
#include "movestep.h"
#include "orderstate.h"
#include "players.h"
#include "tables.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

/* man flags */
enum { M_GOLD = 0x80, M_LUMBER = 0x40, M_LOADED = 0x20, M_ENTERED = 0x10, M_SAVED = 0x08, M_IN_HALL = 0x04,
       M_CHOPPING = 0x02 };
enum { OD_GUARD = 2, OD_HARVEST = 23, OD_RETURN = 24, OD_ENTER = 25, OD_LEAVE = 26 };
enum { MINE_TYPE = 92 };
#define TF_WORKER 0x00000100u
#define TF_TANKER 0x00000200u
#define TF_ACCEPTS_GOLD 0x00001000u
#define TF_ACCEPTS_LUMBER 0x00040000u
#define TIME_INSIDE 150
#define CH_LUMBER 0x800u
#define EXIT_DELAY 25
#define CHOP_COUNT 50
#define LOAD 100
#define ANIM_ATTACK 4

static int has(const w2_unit *u, uint32_t f) { return (w2_type_flags[u->type] & f) != 0; }
static uint8_t *flags(w2_unit *u) { return &u->role.man.flags; }
static w2_unit *ref_unit(w2_ref r) { return r ? &w2_units[r - 1] : NULL; }
static w2_ref unit_ref(const w2_unit *u) { return u ? (w2_ref)(u - w2_units + 1) : 0; }
static int is_mine_or_platform(const w2_unit *b) { return b->type == MINE_TYPE || has(b, TFB_OIL_PLATFORM); }

/* the owner has a complete unit of one of these types */
static int owns(int owner, const uint16_t *counter) { return counter[owner] != 0; }

/* starting to enter */
void w2_start_entering(w2_unit *u) {
    w2_deselect(u);
    w2_set_next(u, OD_ENTER);
    *flags(u) &= (uint8_t)~M_ENTERED;
}

static void return_to_dropoff(w2_unit *u, int with_cell) {
    w2_unit *drop = w2_dropoff(u);
    if (!drop)
        w2_set_next(u, OD_GUARD);
    else if (with_cell)
        w2_give_target(u, drop->at.x, drop->at.y, drop, w2_order_action(OD_RETURN));
    else
        w2_give_target(u, 0, 0, drop, w2_order_action(OD_RETURN));
}

/* gold, and tankers */
static void harvest_building(w2_unit *u) {
    w2_unit *b = u->task.target.goal_unit;
    if (w2_react_to_attacker(u)) return;
    if (!b || (b->sflags & SFB_NEAR_DEAD)) {
        w2_set_next(u, OD_GUARD);
    } else if (!w2_in_range(u)) {
        w2_give_target(u, 0, 0, b, w2_order_action(OD_HARVEST));
    } else if (!(b->sflags & SFB_COMPLETED)) {
        w2_set_next(u, OD_GUARD);
    } else {
        w2_start_entering(u);
    }
}


static void next_tree(w2_unit *u) {
    w2_point at = u->at;
    if (w2_find_tree(&at, 15))
        w2_give_target(u, at.x, at.y, NULL, w2_order_action(OD_HARVEST));
    else
        w2_set_next(u, OD_GUARD);
}


static void harvest_tree(w2_unit *u) {
    w2_point tree = u->task.target.goal;
    if (w2_react_to_attacker(u)) return;
    if (!w2_in_range(u)) {
        w2_give_target(u, tree.x, tree.y, u->task.target.goal_unit, w2_order_action(OD_HARVEST));
        return;
    }
    if (*flags(u) & M_CHOPPING) {
        if (w2_region_at(tree.x, tree.y) != TER_CHOPPING) {
            w2_release_tree(u);
            next_tree(u);
        } else if (u->role.man.counter < CHOP_COUNT) {
            u->role.man.counter++;
            if (w2_cheats & CH_LUMBER) u->role.man.counter = CHOP_COUNT;
            w2_sound_harvest(u);
        } else {
            w2_anim_set_unit(u, ANIM_ATTACK);
            *flags(u) &= (uint8_t)~M_CHOPPING;
            w2_fell_tree(tree.x, tree.y, w2_region_at(u->at.x, u->at.y));
            *flags(u) |= M_LOADED;
            w2_regroup(u);
            if (u->anim.frame) {
                u->anim.frame = 0;
                u->anim.draw |= DRAWB_REDRAW;
            }
            return_to_dropoff(u, 0);
        }
        return;
    }
    if (w2_region_at(tree.x, tree.y) == TER_TREE) {
        u->role.man.counter = 0;
        u->anim.face = (uint8_t)w2_face_toward(u->at, tree);
        u->anim.draw |= DRAWB_REDRAW;
        w2_chop_mark(tree.x, tree.y);
        u->role.man.saved_at = tree;
        u->role.man.saved_unit = 0;
        *flags(u) |= M_CHOPPING | M_SAVED;
        w2_sound_harvest(u);
        return;
    }
    next_tree(u);
}

int w2_harvest_handler(w2_unit *u) {
    if (has(u, TF_WORKER) && !(*flags(u) & M_GOLD) && (*flags(u) & M_LUMBER))
        harvest_tree(u);
    else
        harvest_building(u);
    return 1;
}


int w2_return_handler(w2_unit *u) {
    w2_unit *b = u->task.target.goal_unit;
    if (w2_react_to_attacker(u)) return 1;
    if (!b || (b->sflags & SFB_NEAR_DEAD))
        return_to_dropoff(u, 0);
    else if (!(b->sflags & SFB_COMPLETED))
        w2_set_next(u, OD_GUARD);
    else
        w2_start_entering(u);
    return 1;
}

/* 1 if the building took the cargo */
int w2_deliver(w2_unit *u) {
    w2_unit *b = u->task.target.goal_unit;
    int o = u->owner;
    if (has(u, TF_TANKER) && !(b && has(b, TFB_OIL_PLATFORM))) {
        int amount = LOAD + (owns(o, w2_cnt_refineries) ? 25 : 0);
        w2_oil[o] += amount, w2_gathered_oil[o] += amount;
        *flags(u) &= (uint8_t)~M_LOADED;
        w2_regroup(u);
        return 1;
    }
    if (!b || !(has(b, TF_ACCEPTS_GOLD) || has(b, TF_ACCEPTS_LUMBER))) return 0;
    if (has(b, TF_ACCEPTS_GOLD)) *flags(u) |= M_IN_HALL;
    if (has(b, TF_ACCEPTS_GOLD) && (*flags(u) & M_GOLD)) {
        int amount = LOAD + (owns(o, w2_cnt_castles) ? 20 : owns(o, w2_cnt_keeps) ? 10 : 0);
        w2_gold[o] += amount, w2_gathered_gold[o] += amount;
    } else if (*flags(u) & M_LUMBER) {
        int amount = LOAD + (owns(o, w2_cnt_mills) ? 25 : 0);
        w2_lumber[o] += amount, w2_gathered_lumber[o] += amount;
    }
    *flags(u) &= (uint8_t)~M_LOADED;
    w2_regroup(u);
    return 1;
}

/* "finish enter" */
void w2_go_inside(w2_unit *u, int order) {
    u->sflags |= SFB_HIDDEN;
    *flags(u) |= M_ENTERED;
    u->anim.draw |= DRAWB_REDRAW;
    u->attacker = NULL;
    w2_redraw(u);
    w2_deselect(u);
    w2_take_man(u);
    u->at = u->task.target.goal_unit->at;
    u->anim.pix.x = (int16_t)(u->at.x * 32), u->anim.pix.y = (int16_t)(u->at.y * 32);
    int f = u->anim.face & 7;
    if (w2_owner_type[u->owner] == OWNER_HUMAN) w2_reveal(u->at.x + w2_face_dx[f], u->at.y + w2_face_dy[f], 7, u->owner);
    w2_set_current(u, order);
    u->anim.timer = TIME_INSIDE;
}

/* entering a building */
int w2_enter_handler(w2_unit *u) {
    w2_target_valid(u);
    w2_unit *b = u->task.target.goal_unit;
    if (!b) {
        if (*flags(u) & M_ENTERED) w2_kill(u);
        else w2_set_current(u, OD_GUARD);
        return 1;
    }
    if (!(*flags(u) & M_ENTERED)) {
        *flags(u) |= M_ENTERED;
        u->anim.face = (uint8_t)w2_face_target(u);
        u->anim.draw |= DRAWB_REDRAW;
        w2_take_man(u);
        int f = u->anim.face & 7, k = (u->uflags & UFB_EVEN) ? 2 : 1;
        u->at.x = (int16_t)(u->at.x + k * w2_face_dx[f]), u->at.y = (int16_t)(u->at.y + k * w2_face_dy[f]);
        if (has(u, TF_WORKER)) return 0;
    }
    w2_go_inside(u, OD_LEAVE);
    if (w2_deliver(u)) return 0;
    b->task.bldg.workers++;
    if (b->anim.frame == 0) {
        b->anim.frame = b->type == MINE_TYPE ? 1 : 2;
        b->anim.draw |= DRAWB_REDRAW;
    }
    if (b->task.bldg.gold > 0) {
        *flags(u) |= M_LOADED;
        w2_regroup(u);
        if (--b->task.bldg.gold == 0) {
            w2_cancel_building(b, 0);
            *flags(u) &= (uint8_t)~M_SAVED;
        } else {
            u->role.man.saved_at = u->task.target.goal;
            u->role.man.saved_unit = unit_ref(b);
            *flags(u) |= M_SAVED;
        }
    }
    return 0;
}


int w2_leave_handler(w2_unit *u) {
    w2_point size = {3, 3};
    if (*flags(u) & M_IN_HALL) {
        size.x = size.y = 4;
        *flags(u) &= (uint8_t)~M_IN_HALL;
    }
    w2_set_current(u, OD_GUARD);
    w2_unit *saved = ref_unit(u->role.man.saved_unit);
    if ((*flags(u) & M_LOADED) && saved && is_mine_or_platform(saved)) {
        if (saved->task.bldg.workers == 0) saved->task.bldg.workers = 1;
        if (--saved->task.bldg.workers == 0) {
            saved->anim.frame = 0;
            saved->anim.draw |= DRAWB_REDRAW;
        }
    }
    u->task.target.goal = u->at;
    if (!(w2_owner_type[u->owner] == OWNER_COMPUTER && w2_worker_strategy(u))) {
        if (*flags(u) & M_LOADED) {
            return_to_dropoff(u, 1);
        } else if (*flags(u) & M_SAVED) {
            *flags(u) &= (uint8_t)~M_SAVED;
            w2_give_target(u, u->role.man.saved_at.x, u->role.man.saved_at.y, ref_unit(u->role.man.saved_unit),
                           w2_order_action(OD_HARVEST));
        }
    }
    u->anim.timer = EXIT_DELAY;
    w2_put_outside(u, size); /* kills the unit if no cell is found */
    return 0;
}
