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

/* frank-war2 engine: the action routines, run when a target is given
 *. */
#include "actions.h"
#include "corners.h"
#include "dropoff.h"
#include "footprint.h"
#include "harvest.h"
#include "hooks.h"
#include "ids.h"
#include "training.h"
#include "map.h"
#include "movestep.h"
#include "orders.h"
#include "orderstate.h"
#include "tables.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int on_shore(w2_point c) { return w2_cell_has(c.x, c.y, SQB_SHORE) != 0; }
static uint16_t region(w2_point c) { return w2_regions[c.y * w2_map_size + c.x]; }
static w2_unit *target_of(const w2_unit *u) { return u->task.target.goal_unit; }
static w2_point cell_of(const w2_unit *u) { return u->task.target.goal; }

/* an own unit that is not a building: something to follow */
static int followable_target(const w2_unit *u) {
    const w2_unit *t = target_of(u);
    return t && !(tf(t) & TFB_BUILDING) && t->owner == u->owner;
}

/* "choosing the pending order" */
static int transport_next(w2_unit *u) {
    w2_point s = u->role.cargo.saved_at;
    int shore_here = on_shore(u->at);
    if (shore_here && region(u->at) == region(s) && !w2_across_water(u)) {
        if (s.x == u->at.x && s.y == u->at.y) return ORD_DOCK;
        u->task.target.goal = u->at;
        return ORD_WAIT;
    }
    int landing = u->order == ORD_DOCK || u->order == ORD_WAIT || u->order == ORD_UNDOCK;
    if (landing || shore_here) return ORD_UNDOCK;
    if (on_shore(s)) return ORD_DOCK;
    return followable_target(u) ? ORD_FOLLOW : ORD_MOVE;
}

/* the harvest check: the target (or the unit at the target cell) can be harvested */
static int harvestable(w2_unit *u) {
    w2_point c = cell_of(u);
    w2_unit *m = target_of(u) ? target_of(u) : w2_ground_units[c.y * w2_map_size + c.x];
    if (!m || (u->role.man.flags & MANB_LOADED)) return 0;
    int ok = 0;
    if (tf(u) & TFB_WORKER) ok = m->type == TYPE_GOLD_MINE;
    else if (tf(u) & TFB_TANKER) ok = (tf(m) & TFB_OIL_PLATFORM) && m->owner == u->owner;
    if (ok) u->task.target.goal_unit = m;
    return ok;
}

static w2_unit *oil_patch_under(const w2_unit *u) {
    w2_point c = cell_of(u);
    w2_unit *p = w2_oil_patch_at(c.x - 1, c.y - 1);
    return p && (tf(p) & TFB_OIL_PATCH) ? p : NULL;
}

/* ---- the move action: the first step that applies decides ---- */

static int step_transport(w2_unit *u) {
    if (!(tf(u) & TFB_TRANSPORT)) return 0;
    w2_set_next(u, transport_next(u));
    return 1;
}

static int step_board(w2_unit *u) { /* "loading" */
    w2_unit *t = target_of(u);
    if (u->cls != 0 || !t || !(tf(t) & TFB_TRANSPORT) || t->owner != u->owner) return 0;
    if (t->order != ORD_DOCK && t->next_order != ORD_DOCK) w2_give_target(t, 0, 0, u, w2_act_move);
    w2_set_next(u, ORD_ENTER_TRANSPORT);
    return 1;
}

static int step_deliver(w2_unit *u) {
    w2_unit *t = target_of(u);
    if (!(tf(u) & TFB_WORKER) || !(u->role.man.flags & MANB_LOADED) || !t || !w2_accepts_cargo(t, u)) return 0;
    w2_set_next(u, ORD_RETURN);
    return 1;
}

static int step_harvest(w2_unit *u) {
    if (!harvestable(u)) return 0;
    w2_act_harvest(u);
    return 1;
}

static int step_follow(w2_unit *u) {
    if (!followable_target(u)) return 0;
    w2_set_next(u, ORD_FOLLOW);
    return 1;
}

static int step_platform(w2_unit *u) {
    w2_unit *patch;
    if (w2_active_slot != w2_local_slot || !(tf(u) & TFB_TANKER) || !(patch = oil_patch_under(u))) return 0;
    int platform = 86 + (u->type & 1);
    if (!w2_cost_of_type(u, platform)) {
        u->task.target.build_type = (uint8_t)platform;
        u->task.target.build_at = patch->at;
        w2_give_target(u, patch->at.x, patch->at.y, NULL, w2_act_create_building);
        u->ai_flags |= 0x0010; /* building a building */
        w2_set_next(u, ORD_CREATE_BUILDING);
    } else {
        w2_set_next(u, ORD_MOVE);
    }
    return 1;
}

void w2_act_move(w2_unit *u) {
    static int (*const steps[])(w2_unit *) = {step_transport, step_board,  step_deliver,
                                              step_harvest,   step_follow, step_platform};
    unsigned clip = w2_owner_type[u->owner] == OWNER_COMPUTER ? 40 : 10;
    if (u->anim.timer > clip) u->anim.timer = (uint8_t)clip;
    for (size_t i = 0; i < sizeof steps / sizeof *steps; i++)
        if (steps[i](u)) return;
    w2_set_next(u, ORD_MOVE);
}

/* ---- the others ---- */

void w2_act_guard(w2_unit *u) { w2_set_next(u, (tf(u) & TFB_TRANSPORT) && on_shore(u->at) ? ORD_WAIT : ORD_GUARD); }

void w2_act_patrol_move(w2_unit *u) {
    if (tf(u) & TFB_NON_AGGRESSIVE) w2_act_move(u);
    w2_set_next(u, ORD_PATROL_MOVE);
}

void w2_act_patrol(w2_unit *u) {
    u->task.target.goal_unit = NULL;
    u->role.man.saved_unit = 0;
    u->role.man.saved_at = u->at;
    w2_set_next(u, ORD_PATROL);
}

static int wall_target(const w2_unit *u) {
    w2_point c = cell_of(u);
    return w2_cell_has(c.x, c.y, SQB_PLAYER_WALL | SQB_COMPUTER_WALL) != 0;
}

void w2_act_follow(w2_unit *u) { w2_set_next(u, ORD_FOLLOW); }
void w2_act_attack_area(w2_unit *u) { w2_set_next(u, ORD_ATTACK_AREA); }
void w2_act_defend(w2_unit *u) { w2_set_next(u, ORD_DEFEND); }
void w2_act_stand_ground(w2_unit *u) { w2_set_next(u, ORD_STAND); }
void w2_act_stand_attack(w2_unit *u) { w2_set_next(u, ORD_STAND_ATTACK); }
void w2_act_defend_ground(w2_unit *u) { w2_set_next(u, ORD_DEFEND_GROUND); }
void w2_act_defend_stopped(w2_unit *u) { w2_set_next(u, ORD_DEFEND_STOPPED); }
void w2_act_attack_ground_only(w2_unit *u) { w2_set_next(u, ORD_ATTACK_GROUND); }

void w2_act_attack(w2_unit *u) {
    int next = ORD_ATTACK_AREA;
    if (target_of(u)) next = ORD_ATTACK_TARGET;
    else if (wall_target(u)) next = ORD_ATTACK_WALL;
    w2_set_next(u, next);
}

void w2_act_attack_target(w2_unit *u) { w2_set_next(u, target_of(u) ? ORD_ATTACK_TARGET : ORD_GUARD); }
void w2_act_attack_wall(w2_unit *u) { w2_set_next(u, wall_target(u) ? ORD_ATTACK_WALL : ORD_GUARD); }

void w2_act_computer_defend(w2_unit *u) {
    const w2_unit *t = target_of(u);
    int fights = t && (tf(t) & (TFB_BUILDING | TFB_CAN_ATTACK));
    w2_set_next(u, fights ? ORD_DEFEND : ORD_DEFEND_STOPPED);
}

void w2_act_attack_ground(w2_unit *u) {
    w2_point aim = cell_of(u);
    u->role.man.saved_unit = 0;
    u->task.target.goal_unit = NULL;
    int walk = region(aim) != region(u->at) && !w2_in_range_for(u, ORD_ATTACK_GROUND);
    if (walk) u->role.man.saved_at = aim;
    w2_set_next(u, walk ? ORD_ATTACK_GROUND_MOVE : ORD_ATTACK_GROUND);
}

void w2_act_demolish(w2_unit *u) {
    uint16_t r = region(cell_of(u));
    int near = target_of(u) || r == TER_TREE || r == TER_CHOPPING || r == TER_WALL || r == TER_ROCK;
    w2_set_next(u, near ? ORD_DEMOLISH_NEAR : ORD_DEMOLISH_AT);
}

void w2_act_harvest(w2_unit *u) {
    u->role.man.counter = 0;
    uint32_t f = tf(u);
    if (!(f & (TFB_WORKER | TFB_TANKER))) {
        w2_fatal_action(u);
    } else if (f & TFB_WORKER) {
        int gold = harvestable(u);
        u->role.man.flags = (uint8_t)((u->role.man.flags & ~(MANB_GOLD | MANB_LUMBER)) | (gold ? MANB_GOLD : MANB_LUMBER));
        if (!gold) u->task.target.goal_unit = NULL;
    } else if (!harvestable(u)) {
        u->task.target.goal_unit = NULL;
    }
    w2_set_next(u, ORD_HARVEST);
}

void w2_act_return(w2_unit *u) {
    if (!target_of(u)) {
        w2_unit *drop = w2_dropoff(u);
        if (!drop) {
            w2_set_next(u, ORD_GUARD);
            return;
        }
        u->task.target.goal_unit = drop;
        u->task.target.goal = drop->at;
    }
    w2_set_next(u, ORD_RETURN);
}

void w2_act_repair(w2_unit *u) {
    const w2_unit *t = target_of(u);
    w2_set_next(u, t && (tf(t) & (TFB_BUILDING | TFB_TRANSPORT)) ? ORD_REPAIR : ORD_MOVE);
}

void w2_act_create_building(w2_unit *u) {
    w2_point site = u->task.target.build_at;
    u->task.target.goal_unit = NULL;
    w2_entry_corner(u, &site, u->task.target.build_type);
    u->task.target.goal = site;
    w2_set_next(u, ORD_CREATE_BUILDING);
}

void w2_act_unload_all(w2_unit *u) {
    if (on_shore(u->role.cargo.saved_at)) u->uflags |= 0x0040; /* unload all */
    w2_set_next(u, transport_next(u));
}
