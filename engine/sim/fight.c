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

/* frank-war2 engine: the attack cycle and the move-type handlers
 * (RNG sites 0x20-0x22). */
#include "fight.h"
#include "actions.h"
#include "anim.h"
#include "casting.h"
#include "damage.h"
#include "facing.h"
#include "fog.h"
#include "footprint.h"
#include "hooks.h"
#include "dispatch.h"
#include "ids.h"
#include "lifecycle.h"
#include "map.h"
#include "movestep.h"
#include "missiles.h"
#include "orders.h"
#include "orderstate.h"
#include "rng.h"
#include "tables.h"
#include "targeting.h"
#include "terrain.h"
#include "world.h"

#include <stddef.h>

enum { OD_GUARD = 2, OD_MOVE = 3, OD_PATROL = 5, OD_FOLLOW = 6, OD_FOLLOW_GUARD = 7, OD_DEFEND = 12,
       OD_STAND = 13, OD_DEFEND_GROUND = 15, OD_DEFEND_STOPPED = 16, OD_ATTACK_GROUND = 17,
       OD_GROUND_ONLY_ACTION = 17, OD_ATTACK_WALL = 11 };
#define TF_CATAPULT 0x00000004u
#define TF_SUB 0x00000040u
#define TF_GROUND_ATTACK 0x00004000u
#define SF_NO_RETARGET 0x0200
#define SF_RETARGETED 0x4000
#define SPELL_FIRST 38
#define SPELL_LAST 56
#define NO_MISSILE 29
#define CRITTER 57
#define DEMOLITION_DAMAGE 200

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int wall_at(w2_point c) {
    return (w2_squares[c.y * w2_map_size + c.x] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL)) != 0;
}


void w2_fidget(w2_unit *u) {
    if ((tf(u) & TFB_SHIP) || (u->uflags & UFB_AIR_MAP)) {
        if (u->anim.bob_timer) {
            u->anim.bob_timer--;
        } else {
            u->anim.bob_timer = (uint8_t)(8 + (w2_rng(0x20) & 7));
            u->anim.bob ^= 1;
            u->anim.draw |= DRAWB_REDRAW;
        }
        return;
    }
    unsigned r = w2_rng(0x21) & 0xFF;
    if (r == 0) {
        u->anim.face = (uint8_t)((u->anim.face + 7) & 7);
        u->anim.draw |= DRAWB_REDRAW;
    } else if (r <= 3) {
        u->anim.face = (uint8_t)((u->anim.face + 1) & 7);
        u->anim.draw |= DRAWB_REDRAW;
    } else if (r <= 50 && u->type == CRITTER) {
        int f = (int)(w2_rng(0x22) & 7), last = w2_map_size - 1;
        int x = u->at.x + w2_face_dx[f], y = u->at.y + w2_face_dy[f];
        x = x < 0 ? 0 : x > last ? last : x;
        y = y < 0 ? 0 : y > last ? last : y;
        if (x != u->at.x || y != u->at.y) w2_give_target(u, x, y, NULL, w2_order_action(OD_MOVE));
    }
}

/* 1 if the unit must not fire */
static int own_units_near_target(w2_unit *u) {
    w2_point c = u->task.target.goal_unit ? u->task.target.goal_unit->at : u->task.target.goal;
    int limit = w2_owner_type[u->owner] == OWNER_HUMAN ? 1 : 3, found = 0, last = w2_map_size - 1;
    for (int y = c.y - 1; y <= c.y + 1; y++)
        for (int x = c.x - 1; x <= c.x + 1; x++) {
            if (x < 0 || y < 0 || x > last || y > last) continue;
            const w2_unit *o = w2_ground_units[y * w2_map_size + x];
            if (!o || gone(o) || o->owner != u->owner) continue;
            if (++found == limit) {
                w2_set_next(u, OD_GUARD);
                return 1;
            }
        }
    return 0;
}

/* (and the follow handler): 1 when the dispatch is over */
static int target_check(w2_unit *u, w2_action action, int can_move) {
    w2_unit *t = u->task.target.goal_unit;
    if (!t || gone(t) || !(t->seen_by & (1u << u->owner))) {
        if (!w2_take_next(u)) {
            if (u->order == OD_DEFEND_GROUND) {
                u->task.target.goal_unit = NULL;
                w2_set_next(u, OD_STAND);
            } else {
                w2_set_next(u, OD_GUARD);
            }
        }
        return 1;
    }
    if ((u->next_order == OD_FOLLOW || u->order == OD_FOLLOW_GUARD) && !(w2_orders[t->order].flags & OF_FOLLOWABLE)) {
        w2_give_target(u, u->at.x, u->at.y, NULL, w2_order_action(OD_MOVE));
        return 1;
    }
    if (can_move && !w2_in_range(u)) {
        if (action) w2_give_target(u, 0, 0, t, action);
        else w2_set_next(u, OD_GUARD);
        return 1;
    }
    if (u->order == OD_DEFEND_GROUND && !w2_in_range(u)) {
        u->task.target.goal_unit = NULL;
        w2_set_next(u, OD_STAND);
        return 1;
    }
    return 0;
}

static void retarget_step(w2_unit *u, uint32_t of) {
    if (u->sflags & SF_NO_RETARGET) {
        w2_valid_attacker(u);
    } else if (of & OF_RETARGET) {
        if (of & OF_GUARD_MOVE) {
            if (u->attacker) w2_retarget(u, w2_act_defend);
            else if (w2_owner_type[u->owner] == OWNER_COMPUTER) w2_retarget(u, w2_act_computer_defend);
            else w2_retarget(u, w2_act_defend_stopped);
        } else {
            w2_retarget(u, (of & OF_MOVE) ? w2_act_defend : w2_act_defend_ground);
        }
    } else if (of & OF_RESPOND) {
        w2_react_to_attacker(u);
    } else {
        w2_valid_attacker(u);
    }
}


int w2_attack_handler(w2_unit *u) {
    uint32_t of = w2_orders[u->order].flags;
    if ((of & OF_FIDGET) && !(tf(u) & TF_CATAPULT)) w2_fidget(u);
    retarget_step(u, of);
    if (!(of & OF_ATTACK)) return 1;
    if (!(tf(u) & TFB_FLYER) && u->anim.timer < u->role.man.attack_timer) {
        w2_set_current(u, u->order);
        u->anim.timer = (uint8_t)u->role.man.attack_timer;
        return 1;
    }
    if (u->task.target.goal_unit && !w2_can_hit(u, u->task.target.goal_unit)) {
        w2_set_next(u, OD_GUARD);
        return 1;
    }
    if (u->order == OD_ATTACK_WALL && !wall_at(u->task.target.goal)) {
        w2_set_next(u, OD_GUARD);
        return 1;
    }
    if ((of & OF_SPLASH) && (tf(u) & TF_GROUND_ATTACK) && own_units_near_target(u)) return 1;
    if (u->order != OD_ATTACK_GROUND && u->order != OD_ATTACK_WALL &&
        target_check(u, w2_order_action(u->order), (of & OF_MOVE) != 0))
        return 1;
    if (!w2_in_range(u)) {
        w2_set_next(u, OD_GUARD);
        return 1;
    }
    int face = w2_face_target(u);
    if ((tf(u) & TFB_SHIP) && !(tf(u) & TF_SUB)) face = w2_face_broadside(face, u->anim.face);
    u->anim.face = (uint8_t)face;
    w2_sound_attack(u);
    u->anim.draw |= DRAWB_REDRAW;
    u->role.man.attack_timer = w2_attack_delay[u->type];
    return 1;
}


int w2_tower_handler(w2_unit *u) {
    u->attacker = NULL;
    w2_unit *t = w2_find_target(u, 1);
    if (!t) return 1;
    w2_sound_tower(u);
    w2_fire_tower(u, t);
    return 0;
}


int w2_demolish_handler(w2_unit *u) {
    static const int8_t around[8][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {0, 1}, {0, -1}, {1, 0}, {-1, 0}};
    const w2_unit *seen[8] = {NULL};
    int x0 = u->at.x, y0 = u->at.y;
    w2_demolish_terrain(x0, y0);
    for (int i = 0; i < 8; i++) {
        int x = x0 + around[i][0], y = y0 + around[i][1];
        if (x < 0 || y < 0 || x >= w2_map_size || y >= w2_map_size) continue;
        w2_unit *t = w2_ground_units[y * w2_map_size + x];
        if (!t) continue;
        seen[i] = t;
        int repeat = 0;
        for (int k = 0; k < i; k++) repeat |= seen[k] == t;
        if (repeat) continue;
        w2_effect_explosion(t);
        w2_damage_unit(u, t, DEMOLITION_DAMAGE);
        if (w2_ground_units[y * w2_map_size + x]) w2_damage_unit(u, t, DEMOLITION_DAMAGE);
    }
    w2_kill(u);
    w2_sound_explode(x0, y0);
    return 1;
}

/* arrival of move, attack area, patrol move */
int w2_arrival_handler(w2_unit *u) {
    u->attacker = NULL;
    w2_set_next(u, OD_GUARD);
    return 1;
}

/* attack ground move re-aims at its saved location */
int w2_ground_move_handler(w2_unit *u) {
    w2_give_target(u, u->role.man.saved_at.x, u->role.man.saved_at.y, NULL, w2_act_attack_ground_only);
    return 1;
}


int w2_follow_handler(w2_unit *u) {
    w2_react_to_attacker(u);
    if (target_check(u, w2_order_action(OD_FOLLOW), 1)) return 1;
    int leader_ok = (w2_orders[u->task.target.goal_unit->order].flags & OF_FOLLOWABLE) != 0;
    w2_set_next(u, leader_ok ? OD_FOLLOW_GUARD : OD_GUARD);
    return 1;
}

int w2_follow_guard_handler(w2_unit *u) {
    if (target_check(u, w2_order_action(OD_FOLLOW), 1)) return 1;
    if (!(w2_orders[u->task.target.goal_unit->order].flags & OF_FOLLOWABLE)) w2_set_next(u, OD_GUARD);
    return w2_attack_handler(u);
}


int w2_patrol_handler(w2_unit *u) {
    w2_give_target(u, u->role.man.saved_at.x, u->role.man.saved_at.y, NULL, w2_order_action(OD_PATROL));
    return 1;
}

/* the attack script's damage opcode */
static int strikes(int order) {
    switch (order) {
    case ORD_ATTACK_TARGET: case ORD_ATTACK_WALL: case ORD_DEFEND:
    case ORD_DEFEND_GROUND: case ORD_DEFEND_STOPPED: case ORD_ATTACK_GROUND:
        return 1;
    default:
        return 0;
    }
}

static void strike(w2_unit *u) {
    if (w2_missile_kind[u->type] != NO_MISSILE) {
        w2_fire(u);
        return;
    }
    w2_unit *t = u->task.target.goal_unit;
    uint8_t amount = w2_damage_roll(u, t);
    if (t) w2_damage_unit(u, t, amount);
    else w2_damage_wall(u->task.target.goal.x, u->task.target.goal.y, amount);
}

void w2_anim_attack(w2_unit *u) {
    if (u->sflags & SF_RETARGETED) return;
    u->invis_time = 0;
    const w2_unit *t = u->task.target.goal_unit;
    if ((w2_orders[u->order].flags & OF_UNMASK) && t && t->owner != u->owner) w2_reveal(u->at.x, u->at.y, 5, t->owner);
    if (strikes(u->order)) strike(u);
    else if (u->order >= SPELL_FIRST && u->order <= SPELL_LAST) w2_spell_hit(u);
}
