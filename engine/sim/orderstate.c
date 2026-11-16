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

/* frank-war2 engine: a unit's order state. */
#include "orderstate.h"
#include "anim.h"
#include "footprint.h"
#include "dispatch.h"
#include "hooks.h"
#include "dropoff.h"
#include "ids.h"
#include "movestep.h"
#include "unitpass.h"
#include "orders.h"
#include "tables.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

enum { OD_GUARD = 2, OD_RETURN = 24, OD_ENTER = 25 };
#define TF_MOBILE (0x01u | TFB_FLYER | 0x04u | TFB_SHIP | 0x10u)
#define TF_WORKER 0x00000100u
#define TF_TRANSPORT 0x00000400u
#define MAN_SAVED 0x08
#define MAN_CHOPPING 0x02
#define UNLOAD_ALL_FLAG 0x0040
#define UF_TRAPS 0xF000
#define SF_RETARGETED 0x4000
#define MOV_WATER 2

static int has(const w2_unit *u, uint32_t f) { return (w2_type_flags[u->type] & f) != 0; }
static int near_dead(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) != 0; }

void w2_release_tree(w2_unit *u) {
    if (!has(u, TF_WORKER) || !(u->role.man.flags & MAN_CHOPPING)) return;
    w2_chop_unmark(u->role.man.saved_at.x, u->role.man.saved_at.y);
    u->role.man.flags &= (uint8_t)~(MAN_CHOPPING | MAN_SAVED);
}

/* what becoming a guard does to the target */
static void guard_entered(w2_unit *u) {
    if (has(u, TF_MOBILE)) u->task.target.goal_unit = NULL;
    if (has(u, TF_TRANSPORT)) w2_transport_guard_check(u);
}

static void start_animation(w2_unit *u) {
    w2_anim_set_unit(u, w2_orders[u->order].anim);
    u->sflags &= (uint16_t)~SF_RETARGETED;
    if (has(u, TF_WORKER)) w2_regroup(u);
}

void w2_set_current(w2_unit *u, int order) {
    w2_release_tree(u);
    if (near_dead(u)) return;
    u->next_order = OD_NONE;
    u->order = (uint8_t)order;
    if (order == OD_GUARD) guard_entered(u);
    start_animation(u);
}

void w2_set_next(w2_unit *u, int order) {
    if (near_dead(u) || u->order == OD_ENTER) return;
    u->next_order = (uint8_t)order;
}

int w2_take_next(w2_unit *u) {
    if (near_dead(u)) return 0;
    if (u->next_order == OD_NONE) {
        if (has(u, TF_TRANSPORT)) w2_transport_guard_check(u);
        return 0;
    }
    if (u->next_order == OD_RETURN && !u->task.target.goal_unit) {
        w2_unit *drop = w2_dropoff(u);
        if (drop)
            w2_give_target(u, 0, 0, drop, w2_order_action(OD_RETURN));
        else
            u->next_order = OD_GUARD;
    }
    u->order = u->next_order;
    u->next_order = OD_NONE;
    if (u->order == OD_GUARD) guard_entered(u);
    w2_release_tree(u);
    start_animation(u);
    if (u->order == ORD_BUILDING_BUILDS) w2_panel_refresh(); /* interface */
    u->anim.timer = 3;
    return 1;
}

void w2_give_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action) {
    if (w2_orders[u->order].flags & OF_FIXED) return;
    u->task.target.goal_unit = target;
    if (target) u->task.target.goal = target->at;
    else u->task.target.goal.x = (int16_t)x, u->task.target.goal.y = (int16_t)y;
    if (has(u, TF_TRANSPORT)) {
        w2_point c = u->task.target.goal;
        u->role.cargo.saved_at = c;
        if (w2_cell_has(c.x, c.y, SQB_LAND) ||
            (w2_cell_has(c.x, c.y, SQB_SHORE) && w2_cell_has(c.x, c.y, w2_blocks(MOV_WATER)))) {
            u->task.target.goal_unit = NULL;
            w2_shore_search(u);
            u->role.cargo.saved_at = u->task.target.goal;
        }
    }
    action(u);
    w2_path_init_target(u);
    u->anim.sound = 0;
    u->sflags |= SF_RETARGETED;
}

void w2_player_target(w2_unit *u, int x, int y, w2_unit *target, w2_action action) {
    if (w2_orders[u->order].flags & OF_FIXED) return;
    if (has(u, TF_TRANSPORT)) u->uflags &= (uint16_t)~UNLOAD_ALL_FLAG;
    w2_give_target(u, x, y, target, action);
}
