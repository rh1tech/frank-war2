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

/* frank-war2 engine: who can hit whom, target searches and the reactions to
 * an attack (RNG site 0x10 for fleeing). */
#include "targeting.h"
#include "footprint.h"
#include "hooks.h"
#include "aitactics.h"
#include "aiworkers.h"
#include "dispatch.h"
#include "ids.h"
#include "map.h"
#include "missiles.h"
#include "orders.h"
#include "orderstate.h"
#include "players.h"
#include "prilist.h"
#include "rng.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

/* type flags used here */
#define TF_MOBILE (0x01u | TFB_FLYER | 0x04u | TFB_SHIP | 0x10u)
#define TF_SUB 0x00000040u
#define TF_WORKER 0x00000100u
#define TF_TANKER 0x00000200u
#define TF_TRANSPORT 0x00000400u
#define TF_CAN_ATTACK 0x00080000u
#define TF_TOWER 0x00100000u
#define TF_CASTER 0x04000000u
#define TF_SAPPER 0x02000000u
#define TF_NON_AGGRESSIVE (TF_WORKER | TF_CASTER | TF_SAPPER | TF_TANKER)
/* the "can target" field */
enum { CAN_LAND = 1, CAN_SEA = 2, CAN_AIR = 4 };
enum { OD_GUARD = 2, OD_MOVE = 3, OD_FOLLOW_GUARD = 7, OD_ATTACK = 8, OD_DEFEND = 12,
       OD_HARVEST = 23, OD_REPAIR = 27 };
#define UF_TRAPS 0xF000
#define AIM_PASSIVE 0x02
#define HELP_NEAR 4

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int gone(const w2_unit *u) { return (u->sflags & (SFB_NEAR_DEAD | SFB_HIDDEN)) != 0; }
static int enemies(const w2_unit *a, const w2_unit *b) { return w2_enemy[a->owner][b->owner] != 0; }
static int unseen_by(const w2_unit *t, int player) { return !(t->seen_by & (1u << player)); }
static int is_peon(const w2_unit *u) { return u->type == 2 || u->type == 3; }

int w2_attack_range(const w2_unit *u) {
    int r = w2_range[u->type];
    if ((u->type == 18 || u->type == 19) && w2_lvl_longbow[u->owner]) r++;
    return r;
}


int w2_can_hit(const w2_unit *a, const w2_unit *t) {
    unsigned can = w2_targets[a->type];
    if (t->uflags & UFB_AIR_MAP) return (can & CAN_AIR) != 0;
    if (tf(a) & TF_SUB) return (tf(t) & (TFB_SHIP | TFB_SHORE_BUILDING | TFB_OIL_PLATFORM)) != 0;
    if ((tf(t) & TF_TRANSPORT) && w2_cell_has(t->at.x, t->at.y, SQB_SHORE)) return (can & (CAN_LAND | CAN_SEA)) != 0;
    if (t->uflags & UFB_IN_WATER) return (can & CAN_SEA) != 0;
    return (can & CAN_LAND) != 0;
}

/* the attacker pointer, cleared if it no longer counts */
int w2_valid_attacker(w2_unit *u) {
    if (!u->attacker) return 0;
    if (!gone(u->attacker)) return 1;
    u->attacker = NULL;
    return 0;
}

/* ---- the search ---- */

typedef struct {
    const w2_unit *a;
    int range, min_range;
} hunter;

static long score(const hunter *h, const w2_unit *t) {
    const w2_unit *a = h->a;
    if (!enemies(a, t) || gone(t) || (t->masked & (1u << a->owner)) || unseen_by(t, a->owner) || !w2_can_hit(a, t))
        return 0;
    int t_attacks = (tf(t) & TF_CAN_ATTACK) != 0;
    if ((tf(a) & TFB_FLYER) && (tf(t) & TFB_FLYER) && !t_attacks) return 0;
    int d = (uint8_t)w2_unit_dist(a->at, t);
    if (d < h->min_range) return 0;
    long base = !t_attacks ? 0 : d > h->range ? 0x10000 : (tf(t) & (TFB_FLYER | TF_SUB)) ? 0x30000 : 0x20000;
    long s = base + w2_kill_pri[t->type] - (long)d * d / 4;
    return s <= 0 ? 1 : s;
}

w2_unit *w2_find_target(w2_unit *a, int in_range_only) {
    int retarget = (w2_orders[a->order].flags & OF_RETARGET) != 0;
    if (tf(a) & TF_MOBILE) {
        if (!w2_valid_attacker(a) && !retarget) return NULL;
    } else if (!retarget) {
        return NULL;
    }
    hunter h = {a, w2_attack_range(a), 0};
    int kind = w2_missile_kind[a->type];
    if (kind < W2_MISSILE_TYPES && w2_missile_min_range(kind)) h.min_range = w2_missile_min_range(kind) - 1;

    int reach = h.range;
    if (!in_range_only) {
        uint32_t of = w2_orders[a->order].flags;
        if (w2_owner_type[a->owner] == OWNER_COMPUTER) reach = w2_ai_react[a->type];
        else if ((of & OF_MOVE) && !(of & OF_NO_VISUAL)) reach = w2_react[a->type];
    }
    int extra = (tf(a) & TF_TOWER) ? 1 : 0;
    int x0 = a->at.x - reach, y0 = a->at.y - reach, x1 = a->at.x + reach + extra, y1 = a->at.y + reach + extra;
    int last = w2_map_size - 1;
    x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0, x1 = x1 > last ? last : x1, y1 = y1 > last ? last : y1;

    int first, final;
    if (!w2_pri_window(y0, y1, &first, &final)) return NULL;
    w2_unit *best = NULL;
    long best_score = 0;
    if (a->attacker && !in_range_only) {
        best_score = score(&h, a->attacker);
        if (best_score) best = a->attacker;
    }
    for (int i = first; i <= final; i++) {
        w2_unit *t = w2_pri[i];
        int w = w2_size[t->type].x, ht = w2_size[t->type].y;
        if (t->at.x + w - 1 < x0 || t->at.x > x1 || t->at.y + ht - 1 < y0 || t->at.y > y1) continue;
        long s = score(&h, t);
        if (s > best_score) best_score = s, best = t;
    }
    return best;
}

/* ---- reactions ---- */

static int flee(w2_unit *u) {
    if (!w2_valid_attacker(u)) return 0;
    w2_unit *atk = u->attacker;
    if (is_peon(u) && is_peon(atk)) {
        w2_give_target(u, 0, 0, atk, w2_order_action(OD_ATTACK));
        return 1;
    }
    if (w2_owner_type[u->owner] == OWNER_COMPUTER && u->order != OD_GUARD) return 0;
    if (u->order == OD_HARVEST) {
        if (u->task.target.goal_unit) return 0;
    } else if (u->order != OD_REPAIR && u->order != OD_GUARD && u->order != OD_FOLLOW_GUARD) {
        return 0;
    }
    int f = atk->anim.face & 7, k = (u->uflags & UFB_EVEN) ? 2 : 1;
    static const int8_t dx[8] = {0, 1, 1, 1, 0, -1, -1, -1}, dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    int x = u->at.x + 4 * k * dx[f] + (int)(w2_rng(0x10) & 7) - 2;
    int y = u->at.y + 4 * k * dy[f] + (int)(w2_rng(0x10) & 7) - 2;
    int last = w2_map_size - 1;
    x = x < 0 ? 0 : x > last ? last : x;
    y = y < 0 ? 0 : y > last ? last : y;
    if (u->uflags & (UFB_AIR_MAP | UFB_IN_WATER)) x &= ~1, y &= ~1;
    w2_give_target(u, x, y, NULL, w2_order_action(OD_MOVE));
    u->attacker = NULL;
    return 1;
}

int w2_react_to_attacker(w2_unit *u) {
    if (!w2_valid_attacker(u)) return 0;
    if (w2_owner_type[u->owner] == OWNER_NONE || (tf(u) & TFB_BUILDING) || !(tf(u) & TF_CAN_ATTACK)) {
        u->attacker = NULL;
        return 0;
    }
    if (tf(u) & TF_NON_AGGRESSIVE) return flee(u);
    w2_unit *t = w2_find_target(u, 0);
    if (!t || t == u->task.target.goal_unit) return 0;
    w2_give_target(u, 0, 0, t, w2_order_action(OD_DEFEND));
    return 1;
}

void w2_retarget(w2_unit *u, w2_action action) {
    if (u->attacker && !w2_can_hit(u, u->attacker)) {
        flee(u);
        return;
    }
    uint32_t f = tf(u);
    if (f & (TF_WORKER | TF_TANKER)) {
        if (w2_owner_type[u->owner] == OWNER_COMPUTER) w2_worker_strategy(u);
        w2_react_to_attacker(u);
        return;
    }
    if (u->invis_time) return;
    int wizard = u->type == 10 || u->type == 11 || u->type == 21 || u->type == 24;
    if (wizard) {
        w2_unit *t = w2_find_target(u, 0);
        if (t && t != u->task.target.goal_unit && ((tf(t) & TF_NON_AGGRESSIVE) || !(tf(t) & TF_CAN_ATTACK)))
            w2_give_target(u, 0, 0, t, action);
        w2_react_to_attacker(u);
        return;
    }
    if (f & TF_NON_AGGRESSIVE) {
        w2_react_to_attacker(u);
        return;
    }
    if (!(f & TF_CAN_ATTACK)) return;
    w2_unit *t = w2_find_target(u, 0);
    if (t && t != u->task.target.goal_unit) w2_give_target(u, 0, 0, t, action);
}


static void call_for_help(w2_unit *u) {
    w2_unit *atk = u->attacker;
    if (!atk || !enemies(u, atk)) return;
    int computer = w2_owner_type[u->owner] == OWNER_COMPUTER;
    if (computer && (tf(atk) & TF_SUB)) w2_ai_sub_alert(u);
    int s = computer ? 13 : (tf(u) & TFB_SHIP) ? 4 : 2, last = w2_map_size - 1;
    int x0 = u->at.x - s, y0 = u->at.y - s;
    int x1 = u->at.x + s + w2_size[u->type].x - 1, y1 = u->at.y + s + w2_size[u->type].y - 1;
    x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0, x1 = x1 > last ? last : x1, y1 = y1 > last ? last : y1;
    int first, final;
    if (!w2_pri_window(y0, y1, &first, &final)) return;
    for (int i = first; i <= final; i++) {
        w2_unit *c = w2_pri[i];
        if (c->at.x < x0 || c->at.x > x1 || (c->sflags & SFB_NEAR_DEAD) || c->owner != u->owner) continue;
        if ((c->order != OD_GUARD && c->order != OD_FOLLOW_GUARD) || c->next_order != OD_NONE) continue;
        if ((tf(c) & (TF_NON_AGGRESSIVE | TF_TOWER)) || !(tf(c) & TF_CAN_ATTACK) || c->attacker) continue;
        if (!w2_can_hit(c, atk) || c == u) continue;
        if (computer && (c->ai.flags & AIM_PASSIVE)) {
            if (w2_unit_dist(c->at, u) > HELP_NEAR) continue;
            w2_ai_set_attack(c);
        }
        w2_give_target(c, 0, 0, atk, w2_order_action(OD_DEFEND));
    }
}


void w2_note_attacker(w2_unit *u, w2_unit *atk) {
    if (w2_valid_attacker(u)) return;
    if (!enemies(u, atk) || gone(u)) return;
    if (w2_owner_type[u->owner] == OWNER_HUMAN && (tf(atk) & TFB_BUILDING)) return;
    u->attacker = atk;
    call_for_help(u);
}
