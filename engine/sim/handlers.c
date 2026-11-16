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

/* frank-war2 engine: death, the circle of power, boarding and unloading,
 * construction and repair. */
#include "handlers.h"
#include "actions.h"
#include "aibuild.h"
#include "aistate.h"
#include "anim.h"
#include "corners.h"
#include "counts.h"
#include "facing.h"
#include "footprint.h"
#include "harvest.h"
#include "hooks.h"
#include "targeting.h"
#include "aitactics.h"
#include "formation.h"
#include "ids.h"
#include "training.h"
#include "lifecycle.h"
#include "map.h"
#include "movestep.h"
#include "orderstate.h"
#include "players.h"
#include "rng.h"
#include "slots.h"
#include "tables.h"
#include "victory.h"
#include "world.h"

#include <stddef.h>

#define TFB_REMAINS 0x00002000u /* corpse or rubble */
#define TFB_HERO 0x00800000u
#define CORPSE 105
#define NEUTRAL 15
#define CIRCLE_PAUSE 50
#define BOARD_REACH 2
#define NO_RIDER 0xFFFFu
#define AIB_WANTS_SHIP 0x01
#define HERO_RESCUE 0x1000
#define FIRST_BUILDING 58

enum { KIND_NONE, KIND_HUMAN, KIND_ORC, KIND_WRECK, KIND_RUBBLE, KIND_WATER_RUBBLE };

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int computer(const w2_unit *u) { return w2_owner_type[u->owner] == OWNER_COMPUTER; }
static int local(const w2_unit *u) { return u->owner == w2_local_slot; }
static int on_shore(w2_point c) { return w2_cell_has(c.x, c.y, SQB_SHORE) != 0; }
static uint16_t region(w2_point c) { return w2_regions[c.y * w2_map_size + c.x]; }
static void redraw(w2_unit *u) {
    u->anim.draw |= DRAWB_REDRAW;
    w2_redraw(u);
}

/* ---- death ---- */

int w2_dead_handler(w2_unit *u) {
    w2_free_unit(u);
    return 0;
}

static void become_dead(w2_unit *u) {
    u->sflags &= (uint16_t)~(SFB_DYING | SFB_DEAD);
    w2_set_current(u, ORD_DEAD);
    u->sflags |= SFB_DEAD;
}

void w2_make_dead(w2_unit *u) {
    become_dead(u);
    if (u->owner != NEUTRAL) w2_change_owner(u, NEUTRAL);
}

static int corpse_kind(int type) {
    switch (type) {
    case 0: case 2: case 6: case 8: case 12: case 16: case 18:
        return KIND_HUMAN;
    case 1: case 3: case 7: case 9: case 13: case 17: case 19:
        return KIND_ORC;
    case 38: case 39:
        return KIND_WRECK;
    default:
        return type >= 26 && type <= 33 ? KIND_WRECK : KIND_NONE;
    }
}

/* the ogre falls forward: N, NE, E → SW; SE, S → NW; SW → NE; W, NW → SE */
static uint8_t ogre_face(uint8_t f) {
    static const uint8_t fall[8] = {5, 5, 5, 7, 7, 1, 3, 3};
    return fall[f & 7];
}

static void man_dies(w2_unit *u) {
    redraw(u);
    int kind = corpse_kind(u->type);
    if (kind == KIND_NONE) {
        w2_make_dead(u);
        return;
    }
    if ((tf(u) & TFB_TRANSPORT) && on_shore(u->at)) {
        u->sflags |= SFB_HIDDEN;
        w2_make_dead(u);
        return;
    }
    if (u->type == 7 || u->type == 13) u->anim.face = ogre_face(u->anim.face);
    u->type = CORPSE;
    w2_regroup(u);
    u->sflags |= SFB_DYING;
    w2_anim_set_unit(u, kind);
    w2_anim_step(&u->anim);
}

static void building_dies(w2_unit *u) {
    w2_take_building(u);
    u->task.bldg.fire = 0;
    if (u->sflags & SFB_HIDDEN) {
        w2_make_dead(u);
        return;
    }
    int kind = (u->cls == MOV_WATER || (tf(u) & TFB_SHORE_BUILDING)) ? KIND_WATER_RUBBLE : KIND_RUBBLE;
    int w = w2_size[u->type].x;
    u->type = (uint8_t)(w <= 1 ? 106 : 105 + w);
    u->sflags |= SFB_COMPLETED;
    u->anim.frame = 0;
    w2_regroup(u);
    u->sflags |= SFB_DYING;
    w2_anim_set_unit(u, kind);
}

int w2_die_handler(w2_unit *u) {
    if (tf(u) & TFB_REMAINS) {
        redraw(u);
        if (tf(u) & TFB_BUILDING) w2_rubble_shown(u);
        become_dead(u);
    } else if (u->type < FIRST_BUILDING) {
        man_dies(u);
    } else {
        building_dies(u);
    }
    return 0;
}

/* ---- the circle of power ---- */

int w2_circle_handler(w2_unit *u) {
    w2_point s = w2_size[u->type];
    for (int dy = 0; dy < s.y; dy++)
        for (int dx = 0; dx < s.x; dx++) {
            w2_unit *r = w2_ground_units[(u->at.y + dy) * w2_map_size + u->at.x + dx];
            if (!r || !(r->uflags & UFB_RESCUE) || w2_owner_type[r->owner] != OWNER_HUMAN) continue;
            w2_sound_rescue(u);
            if ((tf(r) & TFB_HERO) && (w2_vic_target & HERO_RESCUE)) w2_rescued[r->owner] += HERO_RESCUE;
            w2_rescued[r->owner]++;
            w2_count_rescue(r, -1);
            r->uflags &= (uint16_t)~UFB_RESCUE;
        }
    u->anim.timer = CIRCLE_PAUSE;
    return 0;
}

/* ---- waiting ---- */

int w2_idle_handler(w2_unit *u) {
    (void)u;
    return 0;
}

int w2_building_wait_handler(w2_unit *u) {
    w2_react_to_attacker(u);
    if (!(tf(u) & TFB_BUILDING) || !computer(u) || !(u->sflags & SFB_COMPLETED)) return 0;
    unsigned wait = w2_ai_build_wait(u->owner, u->type);
    if (wait == 0xFFFF) return 0;
    if (u->role.work.progress <= wait) {
        u->role.work.progress++;
        return 0;
    }
    u->role.work.progress = 0;
    w2_ai_building_choice(u);
    return 0;
}

/* ---- transports ---- */

w2_point w2_random_near(w2_point c) {
    int last = w2_map_size - 1;
    int x = c.x + (int)(w2_rng(0x80) % 12) - 6;
    int y = c.y + (int)(w2_rng(0x80) % 12) - 6;
    w2_point p = {(int16_t)(x < 0 ? 0 : x > last ? last : x), (int16_t)(y < 0 ? 0 : y > last ? last : y)};
    return p;
}

int w2_near_transport(const w2_unit *u, const w2_unit *t) {
    int dx = t->at.x - u->at.x, dy = t->at.y - u->at.y;
    return dx >= -BOARD_REACH && dx <= BOARD_REACH && dy >= -BOARD_REACH && dy <= BOARD_REACH;
}

/* a free rider slot of a waiting transport takes u; 1 if it did */
static int take_seat(w2_unit *t, const w2_unit *u) {
    if (t->order != ORD_WAIT) return 0;
    for (int i = 0; i < W2_PASSENGERS; i++)
        if (t->role.cargo.riders[i] == NO_RIDER) {
            t->role.cargo.riders[i] = (uint16_t)(u - w2_units);
            return 1;
        }
    return 0;
}

static void ride(w2_unit *u, w2_unit *t) {
    w2_take_man(u);
    u->role.man.flags |= MANB_ENTERED;
    u->sflags |= SFB_HIDDEN;
    redraw(u);
    w2_deselect(u);
    u->at = t->at;
    u->anim.pix = t->anim.pix;
    w2_ai_boarded(u);
    u->attacker = NULL;
    u->role.man.saved_unit = (w2_ref)(t - w2_units + 1);
    u->role.man.flags &= (uint8_t)~MANB_SAVED;
    w2_set_current(u, ORD_TRAVELING);
}

/* 1 if the unit was given something else to do */
static int board(w2_unit *u) {
    w2_unit *t = u->task.target.goal_unit;
    u->role.man.flags &= (uint8_t)~MANB_ENTERED;
    if (w2_near_transport(u, t) && take_seat(t, u)) {
        ride(u, t);
        return 0;
    }
    if (computer(u) && t->order == ORD_DOCK && region(t->at) == region(u->at)) {
        w2_point p = w2_random_near(u->at);
        w2_give_target(u, p.x, p.y, NULL, w2_act_move);
        return 1;
    }
    if (region(t->role.cargo.saved_at) == region(u->at)) return 0;
    w2_set_next(u, ORD_GUARD);
    return 1;
}

int w2_enter_transport_handler(w2_unit *u) {
    if (!w2_target_valid(u)) {
        w2_set_next(u, ORD_GUARD);
    } else if (!w2_in_range(u)) {
        w2_give_target(u, 0, 0, u->task.target.goal_unit, computer(u) ? w2_act_patrol_move : w2_act_move);
    } else if (!board(u) && w2_react_to_attacker(u)) {
        u->ai.flags &= (uint8_t)~AIB_WANTS_SHIP;
        u->ai.ship = NULL;
    }
    return 1;
}

int w2_unload_all_handler(w2_unit *u) {
    if (on_shore(u->at))
        for (int i = W2_PASSENGERS - 1; i >= 0; i--) {
            uint16_t r = u->role.cargo.riders[i];
            if (r != NO_RIDER) w2_unload_rider(u, &w2_units[r]);
        }
    w2_set_next(u, ORD_WAIT);
    return 1;
}

/* ---- construction ---- */

int w2_builder_handler(w2_unit *u) {
    u->attacker = NULL;
    u->anim.timer = 0xFF;
    return 0;
}

/* the new building, or NULL */
static w2_unit *found_building(w2_unit *u) {
    int type = u->task.target.build_type;
    w2_point site = u->task.target.build_at;
    int short_of = w2_cost_of_type(u, type);
    size_t cell = (size_t)u->at.y * w2_map_size + u->at.x;
    int worker = (tf(u) & (TFB_WORKER | TFB_TANKER)) != 0;

    if (worker) w2_squares[cell] &= (uint16_t)~SQB_MAN;
    int code = w2_build_check(u, site.x, site.y, type, NULL);
    if (worker && !(w2_squares[cell] & SQB_BUILDING)) w2_squares[cell] |= SQB_MAN;
    if (code) {
        if (local(u)) w2_say(u, W2_SAY_CANT_PLACE, code);
        return NULL;
    }
    if (!computer(u) && short_of) {
        if (local(u)) w2_say(u, W2_SAY_COST, short_of);
        return NULL;
    }
    w2_squares[cell] &= (uint16_t)~SQB_MAN;
    w2_unit *b = w2_create_unit(site.x * 32, site.y * 32, type, u->owner);
    if (!(w2_squares[cell] & SQB_BUILDING)) w2_squares[cell] |= SQB_MAN;
    if (!b && local(u)) w2_say(u, W2_SAY_CANT_CREATE, 0);
    return b;
}

int w2_create_building_handler(w2_unit *u) {
    w2_point at = u->task.target.build_at;
    w2_entry_corner(u, &at, u->task.target.build_type);
    u->task.target.goal = at;
    if (!w2_in_range(u)) {
        w2_give_target(u, at.x, at.y, NULL, w2_act_create_building);
        return 1;
    }
    w2_unit *b = found_building(u);
    if (!b) {
        if (computer(u)) w2_cost_refund(u->owner);
        w2_set_next(u, ORD_GUARD);
        return 1;
    }
    if (!computer(u)) w2_cost_pay(u->owner);
    u->task.target.goal_unit = b;
    u->task.target.goal = b->at;
    w2_go_inside(u, ORD_PEON_BUILD);
    return 0;
}

/* ---- repair ---- */

#define REPAIR_HP 4
#define REPAIR_STEPS 2

int w2_repair_handler(w2_unit *u) {
    w2_target_valid(u);
    if (w2_react_to_attacker(u)) return 1;
    w2_unit *t = u->task.target.goal_unit;
    int o = u->owner;
    if (!t) {
        w2_set_next(u, ORD_GUARD);
    } else if (!w2_in_range(u)) {
        w2_give_target(u, 0, 0, t, w2_act_repair);
    } else if (t->hp == w2_hp[t->type]) {
        w2_set_next(u, ORD_GUARD);
    } else if (w2_lumber[o] >= 1 && w2_gold[o] >= 1) {
        u->anim.face = (uint8_t)w2_face_target(u);
        u->anim.draw |= DRAWB_REDRAW;
        unsigned hp = t->hp + REPAIR_HP;
        t->hp = (uint16_t)(hp > w2_hp[t->type] ? w2_hp[t->type] : hp);
        if (++t->task.bldg.built >= REPAIR_STEPS) {
            t->task.bldg.built -= REPAIR_STEPS;
            w2_lumber[o]--, w2_gold[o]--;
        }
    } else {
        if (local(u)) w2_say(u, w2_lumber[o] < 1 ? W2_SAY_NO_LUMBER : W2_SAY_NO_GOLD, 0);
        w2_set_next(u, ORD_GUARD);
    }
    return 1;
}
