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

/* frank-war2 engine: group orders and the formation. */
#include "formation.h"
#include "hooks.h"
#include "ids.h"
#include "map.h"
#include "dispatch.h"
#include "orders.h"
#include "orderstate.h"
#include "terrain.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

#define FORMATION_SPAN 3 /* a group keeps its shape on an axis it spans at most this much */
#define TF_GROUND_ATTACK 0x00004000u
#define TF_CAN_ATTACK 0x00080000u
#define MAN_LOADED 0x20
enum { OD_ATTACK_GROUND = 17, OD_ATTACK_GROUND_MOVE = 18, OD_HARVEST = 23, OD_RETURN = 24 };

/* per axis (0 = x, 1 = y): whether the formation offset applies, and the offset */
static int form_on[2], form_delta[2];

static int coord(w2_point p, int axis) { return axis ? p.y : p.x; }

void w2_formation_start(int x, int y) {
    const int click[2] = {x, y};
    form_on[0] = form_on[1] = 0;
    if (w2_squares[y * w2_map_size + x] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL)) return;

    w2_unit *const *sel = w2_selected[w2_active_slot];
    unsigned count = 0, total[2] = {0, 0};
    int lo[2] = {0x7FFF, 0x7FFF}, hi[2] = {0, 0};
    for (int i = 0; i < W2_SELECT_MAX; i++) {
        if (!sel[i]) continue;
        count++;
        for (int a = 0; a < 2; a++) {
            int c = coord(sel[i]->at, a);
            total[a] += (unsigned)c;
            lo[a] = c < lo[a] ? c : lo[a];
            hi[a] = c > hi[a] ? c : hi[a];
        }
    }
    if (count == 0) return;
    int inside = 1;
    for (int a = 0; a < 2; a++) inside &= click[a] >= lo[a] && click[a] <= hi[a];
    if (inside) return; /* clicked within the group: all go to the cell */
    for (int a = 0; a < 2; a++)
        if (hi[a] - lo[a] <= FORMATION_SPAN) {
            form_on[a] = 1;
            form_delta[a] = click[a] - (int)(total[a] / count);
        }
}

static int16_t clamp_cell(int v) { return (int16_t)(v < 0 ? 0 : v >= w2_map_size ? w2_map_size - 1 : v); }

void w2_formation_cell(const w2_unit *u, int16_t *x, int16_t *y) {
    if (form_on[0]) *x = clamp_cell(u->at.x + form_delta[0]);
    if (form_on[1]) *y = clamp_cell(u->at.y + form_delta[1]);
}

/* the player's give-a-target with the order's action routine */
static void player_give_target(w2_unit *u, int x, int y, w2_unit *target, int order) {
    w2_player_target(u, x, y, target, w2_order_action(order));
}

/* whether the order filters this unit out */
static int filtered(const w2_unit *u, int order) {
    int loaded = (u->role.man.flags & MAN_LOADED) != 0;
    uint32_t tf = w2_type_flags[u->type];
    switch (order) {
    case OD_HARVEST: return loaded;
    case OD_RETURN: return !loaded;
    case OD_ATTACK_GROUND:
    case OD_ATTACK_GROUND_MOVE: return !(tf & TF_GROUND_ATTACK);
    default: return (w2_orders[order].flags & OF_ATTACKS) && !(tf & TF_CAN_ATTACK);
    }
}

void w2_group_order(int x, int y, w2_unit *target, int order) {
    w2_formation_start(x, y);
    w2_unit *const *sel = w2_selected[w2_active_slot];
    for (int i = 0; i < W2_SELECT_MAX; i++) {
        w2_unit *u = sel[i];
        if (!u || u->owner != w2_active_slot || u == target || filtered(u, order)) continue;
        int16_t cx = (int16_t)x, cy = (int16_t)y;
        w2_formation_cell(u, &cx, &cy);
        player_give_target(u, cx, cy, target, order);
        u->attacker = NULL;
    }
}

/* ---- the right-click ---- */

enum { RC_NONE, RC_ATTACKER, RC_MOVER, RC_WORKER, RC_TANKER, RC_SAPPER, RC_TRANSPORT };
enum { OD_MOVE = 3, OD_ATTACK = 8, OD_ATTACK_WALL = 11, OD_DEMOLISH = 19, OD_REPAIR = 27 };
#define TF_ACCEPTS_GOLD 0x00001000u
#define TF_ACCEPTS_LUMBER 0x00040000u
#define TF_ACCEPTS_OIL 0x01000000u
#define MAN_LUMBER 0x40

static int hostile(const w2_unit *u, const w2_unit *t) { return t && w2_enemy[u->owner][t->owner]; }
static uint32_t flags_of(const w2_unit *u) { return w2_type_flags[u->type]; }

static int worker_click(const w2_unit *u, int x, int y, w2_unit **t) {
    int loaded = (u->role.man.flags & MAN_LOADED) != 0;
    const w2_unit *b = *t;
    if (!b) {
        int r = w2_region_at(x, y);
        if ((r == TER_TREE || r == TER_CHOPPING) && !loaded) {
            *t = NULL;
            return OD_HARVEST;
        }
        return OD_MOVE;
    }
    if (hostile(u, b)) return OD_ATTACK;
    if (b->owner != u->owner) return OD_MOVE;
    if (!loaded) {
        if (b->type == TYPE_GOLD_MINE) return OD_HARVEST;
    } else if (flags_of(b) & TF_ACCEPTS_LUMBER) {
        if (u->role.man.flags & MAN_LUMBER) return OD_RETURN;
    } else if (flags_of(b) & TF_ACCEPTS_GOLD) {
        return OD_RETURN;
    }
    if ((flags_of(b) & TFB_BUILDING) && b->hp < w2_hp[b->type]) return OD_REPAIR;
    return OD_MOVE;
}

static int tanker_click(const w2_unit *u, const w2_unit *t) {
    if (!t || t->owner != u->owner) return OD_MOVE;
    if (u->role.man.flags & MAN_LOADED) return (flags_of(t) & TF_ACCEPTS_OIL) ? OD_RETURN : OD_MOVE;
    return (flags_of(t) & TFB_OIL_PLATFORM) ? OD_HARVEST : OD_MOVE;
}

static int click_order(const w2_unit *u, int x, int y, w2_unit **t) {
    switch (w2_rclick[u->type]) {
    case RC_ATTACKER:
        if (!(flags_of(u) & TF_CAN_ATTACK)) return OD_MOVE;
        if (hostile(u, *t)) return OD_ATTACK;
        return (w2_squares[y * w2_map_size + x] & (SQB_PLAYER_WALL | SQB_COMPUTER_WALL)) ? OD_ATTACK_WALL : OD_MOVE;
    case RC_WORKER: return worker_click(u, x, y, t);
    case RC_TANKER: return tanker_click(u, *t);
    case RC_SAPPER: return hostile(u, *t) ? OD_DEMOLISH : OD_MOVE;
    case RC_MOVER:
    case RC_TRANSPORT: return OD_MOVE;
    default: return OD_NONE;
    }
}

void w2_right_click(int x, int y, w2_unit *target) {
    w2_formation_start(x, y);
    w2_unit *const *sel = w2_selected[w2_active_slot];
    for (int i = 0; i < W2_SELECT_MAX; i++) {
        w2_unit *u = sel[i];
        if (!u || u->owner != w2_active_slot || !(flags_of(u) & 0x1Fu) || u == target) continue;
        w2_unit *t = target;
        int order = click_order(u, x, y, &t);
        if (order == OD_NONE) continue;
        int16_t cx = (int16_t)x, cy = (int16_t)y;
        w2_formation_cell(u, &cx, &cy);
        player_give_target(u, cx, cy, t, order);
    }
}

/* ---- leaving every selection (and the local selected flag) ---- */

void w2_deselect(w2_unit *u) {
    w2_unit_unlisted(u);
    for (int p = 0; p < W2_SELECT_PLAYERS; p++)
        for (int i = 0; i < W2_SELECT_MAX; i++)
            if (w2_selected[p][i] == u) w2_selected[p][i] = NULL;
    if (!(u->sflags & SFB_SELECTED)) return;
    u->sflags &= (uint16_t)~SFB_SELECTED;
    w2_local_unselected(u);
}
