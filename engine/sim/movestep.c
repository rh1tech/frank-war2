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

/* frank-war2 engine: the path step and what it needs: target validity, the
 * range test, target adjustment, waiting at a blocked cell, the transports'
 * shore search, docking and undocking. */
#include "movestep.h"
#include "actions.h"
#include "anim.h"
#include "corners.h"
#include "facing.h"
#include "footprint.h"
#include "hooks.h"
#include "dispatch.h"
#include "ids.h"
#include "map.h"
#include "orders.h"
#include "orderstate.h"
#include "search.h"
#include "tables.h"
#include "targeting.h"
#include "unitpass.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

enum { KIND_MOVE = 3, KIND_ATTACK = 4, KIND_SHORE = 6 };
#define TFB_MOBILE 0x0000001Fu
#define UFB_UNLOAD 0x0040
#define UFB_TRAP 0xF000
#define TRAP_ONE 0x1000
#define TRAP_REPATH 0x8000 /* k = 8 */
#define SFB_PAUSED 0x1000
#define SFB_NO_RETARGET 0x0200
#define BLOCKED_WAIT 15
#define SHORE_RANGE 8
#define EVEN_WATER_RANGE 10

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int unseen(const w2_unit *t, int player) { return !(t->seen_by & (1u << player)); }
static int odd(w2_point c) { return (c.x | c.y) & 1; }
static int has_bits(w2_point c, unsigned bits) { return w2_cell_has(c.x, c.y, bits) != 0; }
static uint16_t region(w2_point c) { return w2_regions[c.y * w2_map_size + c.x]; }
static int same_cell(w2_point a, w2_point b) { return a.x == b.x && a.y == b.y; }
static int cheb(w2_point a, w2_point b) {
    int dx = a.x - b.x, dy = a.y - b.y;
    dx = dx < 0 ? -dx : dx, dy = dy < 0 ? -dy : dy;
    return dx > dy ? dx : dy;
}

/* ---- targets ---- */

int w2_target_valid(w2_unit *u) {
    if (!(tf(u) & TFB_MOBILE)) return 0;
    w2_unit *a = u->attacker;
    if (a && (gone(a) || unseen(a, u->owner))) u->attacker = NULL;
    w2_unit *t = u->task.target.goal_unit;
    if (!t) return 1;
    if (!gone(t) && !unseen(t, u->owner)) return 1;
    u->task.target.goal_unit = NULL;
    return 0;
}

/* follow the target unit */
static void refresh_goal(w2_unit *u) {
    w2_unit *t = u->task.target.goal_unit;
    if (!t) return;
    u->task.target.goal = t->at;
    if (!(tf(t) & TFB_TRANSPORT)) {
        w2_corner_target(u);
    } else if (u->order == ORD_ENTER_TRANSPORT) {
        u->task.target.goal = region(t->at) == region(u->at) ? t->at : t->role.cargo.saved_at;
    }
}

static int reach_for(const w2_unit *u, int order) {
    int r = w2_orders[order].range;
    if (r == RANGE_UNIT) return w2_attack_range(u);
    int docking_order = u->order == ORD_CREATE_BUILDING || u->order == ORD_DOCK || u->order == ORD_UNDOCK;
    if ((u->uflags & UFB_EVEN) || (tf(u) & TFB_SHIP)) {
        if (!docking_order) r++;
    } else if (order == ORD_CREATE_BUILDING && (w2_type_flags[u->task.target.build_type] & TFB_SHORE_BUILDING)) {
        r++;
    }
    return r;
}

int w2_in_range_for(w2_unit *u, int order) {
    if (w2_orders[order].range == RANGE_NONE) return 1;
    if (order == ORD_ATTACK_GROUND_MOVE && cheb(u->role.man.saved_at, u->at) <= w2_range[u->type]) {
        w2_path_reset(u);
        return 1;
    }
    int reach = reach_for(u, order);
    refresh_goal(u);
    if (cheb(u->task.target.goal, u->at) > reach) return 0;
    w2_path_reset(u);
    return 1;
}

int w2_in_range(w2_unit *u) { return w2_in_range_for(u, u->order); }


static void adjust_goal(w2_unit *u, int always_back_out) {
    w2_point q = u->task.target.goal;
    if (same_cell(q, u->at)) return;
    int any_region = (tf(u) & TFB_FLYER) != 0;
    uint16_t home = region(u->at);
    unsigned blocks = w2_blocks(u->cls) & ~(unsigned)SQB_MAN;
    w2_line line;
    int16_t sx = 0, sy = 0;
    w2_line_start(&line, u->at, q);
    for (;;) {
        if (same_cell(q, u->at)) {
            if (!always_back_out) return;
            break;
        }
        if ((any_region || region(q) == home) && !has_bits(q, blocks)) break;
        w2_line_step(&line, &sx, &sy);
        q.x = (int16_t)(q.x - sx), q.y = (int16_t)(q.y - sy);
    }
    u->task.target.goal.x = (int16_t)(q.x + sx);
    u->task.target.goal.y = (int16_t)(q.y + sy);
}

void w2_path_init_target(w2_unit *u) {
    w2_path_reset(u);
    u->uflags &= (uint16_t)~UFB_TRAP;
    if (w2_orders[u->next_order].flags & OF_ADJUST) adjust_goal(u, 0);
    if (!w2_target_valid(u)) w2_set_next(u, ORD_GUARD);
}

/* ---- waiting ---- */

static int on_the_move(const w2_unit *m) {
    if (m->sflags & SFB_NEAR_DEAD) return (tf(m) & TFB_MOBILE) != 0;
    return m->anim.action == KIND_MOVE && !(m->uflags & UFB_TRAP) && !(m->sflags & SFB_PAUSED);
}

static int soon_vacant(const w2_unit *u, w2_point n) {
    int air = (u->uflags & UFB_AIR_MAP) != 0;
    if (!has_bits(n, air ? SQB_AIR_UNIT : SQB_MAN)) return 0;
    const w2_unit *m = (air ? w2_air_units : w2_ground_units)[n.y * w2_map_size + n.x];
    if (m->sflags & SFB_NEAR_DEAD) return 1;
    if (w2_enemy[u->owner][m->owner] || !on_the_move(m)) return 0;
    if (u->anim.action != KIND_MOVE) return 0;
    w2_point next;
    return w2_path_next(m, &next) && !same_cell(next, u->at);
}

static int close_to_goal(const w2_unit *u) {
    int near = (u->uflags & (UFB_AIR_MAP | UFB_IN_WATER)) ? 2 : 1;
    return cheb(u->task.target.goal, u->at) <= near;
}

static int another_tree(w2_unit *u);

static void wait_blocked(w2_unit *u, w2_point n) {
    w2_anim_set_unit(u, w2_orders[u->order].anim == KIND_SHORE ? KIND_SHORE : KIND_MOVE);
    u->anim.timer = BLOCKED_WAIT;
    u->uflags = (uint16_t)(u->uflags + TRAP_ONE);
    unsigned k = u->uflags & UFB_TRAP;
    if (w2_owner_type[u->owner] == OWNER_COMPUTER && has_bits(n, SQB_PLAYER_WALL)) {
        if (u->invis_time || u->attacker) w2_path_reset(u);
        else w2_give_target(u, n.x, n.y, NULL, w2_act_attack_wall);
        u->anim.timer = 1;
    } else if (k == UFB_TRAP) {
        u->uflags &= (uint16_t)~UFB_TRAP;
        w2_set_next(u, ORD_GUARD);
    } else if (k >= TRAP_REPATH) {
        w2_path_reset(u);
    } else if (!soon_vacant(u, n)) {
        if (u->attacker && close_to_goal(u)) w2_set_next(u, ORD_GUARD);
        else w2_path_reset(u);
        u->anim.timer = 1;
    } else if (!k) {
        another_tree(u); /* k wrapped past 15 in the wall case */
    }
}

/* ---- the path step ---- */

static void step_to(w2_unit *u, w2_point n) {
    w2_take_man(u);
    u->at = n;
    w2_put_man(u);
    w2_reveal_step(u);
}

/* 1 if a new tree target was applied */
static int another_tree(w2_unit *u) {
    if (!(tf(u) & TFB_WORKER) || u->order != ORD_HARVEST) return 0;
    w2_point at = u->at;
    if (!w2_find_tree(&at, 15)) {
        w2_set_next(u, ORD_GUARD);
        return 0;
    }
    w2_give_target(u, at.x, at.y, NULL, w2_act_harvest);
    return w2_take_next(u);
}

static int fight_instead(w2_unit *u) {
    const w2_order_info *o = &w2_orders[u->order];
    if (!(o->flags & OF_RETARGET) || o->anim != KIND_ATTACK) return 0;
    if (!(tf(u) & TFB_CAN_ATTACK) || (tf(u) & TFB_NON_AGGRESSIVE)) return 0;
    w2_unit *t = w2_find_target(u, 1);
    if (!t) return 0;
    w2_give_target(u, 0, 0, t, w2_order_action(u->order));
    u->sflags |= SFB_NO_RETARGET;
    return 1;
}

static void no_path(w2_unit *u) {
    if (another_tree(u) || u->order == ORD_DOCK) return;
    if (w2_in_range(u)) {
        w2_take_next(u);
    } else if (u->order == ORD_ENTER_TRANSPORT) {
        const w2_unit *t = u->task.target.goal_unit;
        w2_set_current(u, region(t->role.cargo.saved_at) == region(u->at) ? ORD_ENTER_TRANSPORT : ORD_GUARD);
    } else if (fight_instead(u)) {
        w2_take_next(u);
        u->anim.timer = 1;
        w2_anim_step(&u->anim);
    } else {
        w2_set_current(u, ORD_GUARD);
    }
}

int w2_path_step(w2_unit *u) {
    int transport = (tf(u) & TFB_TRANSPORT) != 0;
    if (transport && u->cls == MOV_DOCKING) return STEP_DISPATCH;
    uint32_t of = w2_orders[u->order].flags;
    if (of & OF_RETARGET) w2_retarget(u, w2_act_defend);
    else if (of & OF_RESPOND) w2_react_to_attacker(u);
    else w2_valid_attacker(u);
    if (!w2_target_valid(u) || w2_in_range(u)) return STEP_DISPATCH;
    if (!w2_path_compute(u)) {
        no_path(u);
        return STEP_DISPATCH;
    }
    w2_point n;
    if (!w2_path_take(u, &n)) {
        wait_blocked(u, n);
        return STEP_NEITHER;
    }
    step_to(u, n);
    if (transport && has_bits(u->at, SQB_SHORE)) w2_sound_dock(u);
    return STEP_MOVE;
}

/* ---- transports ---- */

void w2_shore_search(w2_unit *u) {
    w2_point aim = u->task.target.goal;
    if (!has_bits(u->at, SQB_WATER)) return;
    uint16_t keep_flags = u->uflags;
    uint8_t keep_cls = u->cls;
    u->uflags &= (uint16_t)~UFB_EVEN;
    u->cls = MOV_WATER;
    adjust_goal(u, 1);
    u->uflags = keep_flags;
    u->cls = keep_cls;
    w2_point p = u->task.target.goal;
    int usable = has_bits(p, SQB_SHORE) && !has_bits(p, w2_blocks(MOV_DOCKING)) && region(p) == region(aim);
    if (!usable && w2_find_cell_with(&p, aim, MOV_DOCKING, SQB_SHORE, SHORE_RANGE, 1)) u->task.target.goal = p;
}

int w2_across_water(w2_unit *u) {
    w2_point s = u->task.target.goal, p = u->at;
    if (same_cell(p, s)) return 0;
    uint16_t home = region(s);
    w2_line line;
    int16_t sx = 0, sy = 0;
    w2_line_start(&line, s, p);
    for (;;) {
        if (same_cell(p, s)) return 0;
        if (has_bits(p, SQB_LAND) && region(p) == home) return 0;
        if (has_bits(p, SQB_WATER)) return 1;
        w2_line_step(&line, &sx, &sy);
        p.x = (int16_t)(p.x - sx), p.y = (int16_t)(p.y - sy);
    }
}

static int even_water(void *ctx, w2_point p) {
    (void)ctx;
    return !odd(p) && !has_bits(p, w2_blocks(MOV_WATER));
}

static int head_for_even_water(w2_unit *u) {
    w2_point p = u->at, one = {1, 1};
    if (!w2_find_spot(&p, one, u->task.target.goal, EVEN_WATER_RANGE, even_water, NULL)) return 0;
    u->task.target.goal = p;
    w2_path_init_target(u);
    return 1;
}

static void landed(w2_unit *u) {
    w2_set_current(u, (u->uflags & UFB_UNLOAD) ? ORD_UNLOAD_ALL : ORD_WAIT);
}

int w2_dock_handler(w2_unit *u) {
    u->cls = MOV_DOCKING;
    if (odd(u->task.target.goal) || odd(u->at)) {
        u->uflags &= (uint16_t)~UFB_EVEN;
    } else {
        u->uflags |= UFB_EVEN;
        w2_force_anim(u, KIND_MOVE);
    }
    w2_valid_attacker(u);
    int done = 1;
    w2_point n;
    if (w2_in_range_for(u, ORD_WAIT)) {
        if (!w2_take_next(u)) landed(u);
    } else if (!w2_path_compute(u)) {
        if (has_bits(u->at, SQB_SHORE)) {
            landed(u);
        } else if (odd(u->at)) {
            w2_set_current(u, ORD_WAIT);
        } else {
            u->cls = MOV_WATER;
            u->uflags |= UFB_EVEN;
            w2_set_current(u, ORD_GUARD);
        }
    } else if (!w2_path_take(u, &n)) {
        wait_blocked(u, n);
        return 1;
    } else {
        step_to(u, n);
        if (has_bits(u->at, SQB_SHORE)) w2_sound_dock(u);
        return 0;
    }
    u->uflags &= (uint16_t)~UFB_UNLOAD;
    return done;
}

int w2_undock_handler(w2_unit *u) {
    if (odd(u->at)) {
        if (!head_for_even_water(u)) {
            w2_set_next(u, ORD_WAIT);
            return 1;
        }
    } else if (has_bits(u->at, SQB_WATER)) {
        u->uflags |= UFB_EVEN;
        u->cls = MOV_WATER;
        w2_set_current(u, ORD_GUARD);
        w2_give_target(u, u->role.cargo.saved_at.x, u->role.cargo.saved_at.y, u->task.target.goal_unit, w2_act_move);
        return 1;
    } else if (!head_for_even_water(u)) {
        w2_set_next(u, ORD_WAIT);
        return 1;
    } else {
        u->uflags |= UFB_EVEN;
        w2_force_anim(u, KIND_MOVE);
    }
    w2_valid_attacker(u);
    if (!w2_path_compute(u)) {
        w2_set_current(u, ORD_WAIT);
        return 1;
    }
    w2_point n;
    if (!w2_path_take(u, &n)) {
        wait_blocked(u, n);
        return 1;
    }
    if (has_bits(u->at, SQB_SHORE)) w2_sound_dock(u);
    step_to(u, n);
    return 0;
}
