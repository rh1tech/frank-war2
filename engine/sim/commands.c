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

/* frank-war2 engine: the players' command packets. */
#include "commands.h"
#include "actions.h"
#include "cheats.h"
#include "corners.h"
#include "dispatch.h"
#include "footprint.h"
#include "lifecycle.h"
#include "map.h"
#include "orderstate.h"
#include "formation.h"
#include "hooks.h"
#include "ids.h"
#include "training.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>

enum {
    MSG_ABORT = 4, MSG_PLAYER_LEFT = 16,
    PK_SELECT = 27, PK_STOP_PEONS, PK_START_PEONS, PK_PLACEBOX, PK_ACTION, PK_ORDER_KILL, PK_ORDER_BUILD,
    PK_STOP_BUILD, PK_STRING, PK_CHEAT, PK_UNLOAD_TRANSPORT, PK_SET_ALLIES, PK_SET_SPEED, PK_RIGHT_CLICK,
    PK_PAUSE_ON, PK_PAUSE_OFF,
};
#define TF_WORKER 0x00000100u
#define TF_TANKER 0x00000200u
#define TF_TRANSPORT 0x00000400u
#define SF_PAUSE_REQUEST 0x0800
#define SF_PAUSED 0x1000

static int16_t s16(const uint8_t *p) { return (int16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
/* a slot field: the unit in that slot, unchecked; -1 = none */
static w2_unit *slot_unit(const uint8_t *p) {
    int s = s16(p);
    return s < 0 ? NULL : &w2_units[s];
}

static w2_unit *first_selected(void) {
    for (int i = 0; i < W2_SELECT_MAX; i++)
        if (w2_selected[w2_active_slot][i]) return w2_selected[w2_active_slot][i];
    return NULL;
}

static int is(const w2_unit *u, uint32_t f) { return (w2_type_flags[u->type] & f) != 0; }

/* PK_STOP_PEONS / PK_START_PEONS: the selected live workers' pause flags */
static void peons(int pause) {
    for (int i = 0; i < W2_SELECT_MAX; i++) {
        w2_unit *u = w2_selected[w2_active_slot][i];
        if (!u || !is(u, TF_WORKER) || (u->sflags & SFB_NEAR_DEAD)) continue;
        if (pause)
            u->sflags = (uint16_t)((u->sflags & SF_PAUSED) ? u->sflags & ~SF_PAUSE_REQUEST : u->sflags | SF_PAUSE_REQUEST);
        else
            u->sflags = (uint16_t)((u->sflags & SF_PAUSED) ? u->sflags | SF_PAUSE_REQUEST
                                                           : u->sflags & ~(SF_PAUSED | SF_PAUSE_REQUEST));
    }
}

/* "place": U builds type B at cell L */
static void place(w2_unit *u, w2_point at, int type) {
    size_t cell = (size_t)u->at.y * w2_map_size + u->at.x;
    w2_squares[cell] &= (uint16_t)~SQB_MAN; /* the worker's own cell may be built on */
    int code = w2_build_check(u, at.x, at.y, type, NULL);
    if (!(w2_squares[cell] & SQB_BUILDING)) w2_squares[cell] |= SQB_MAN;
    if (code) {
        if (u->owner == w2_local_slot) w2_say(u, W2_SAY_CANT_PLACE, code);
        return;
    }
    int short_of = w2_cost_of_type(u, type);
    if (short_of) {
        if (u->owner == w2_local_slot) w2_say(u, W2_SAY_COST, short_of);
        return;
    }
    w2_point corner = at;
    if (!w2_entry_corner(u, &corner, type)) return;
    u->task.target.build_type = (uint8_t)type;
    u->task.target.build_at = at;
    w2_give_target(u, corner.x, corner.y, NULL, w2_act_create_building);
    w2_sound_ack(u);
}

void w2_command(int from, int type, const uint8_t *d, int len) {
    w2_unit *u;
    switch (type) {
    case MSG_ABORT:
    case MSG_PLAYER_LEFT:
        w2_cmd_left(from, type);
        w2_owner_type[from] = OWNER_NONE;
        break;
    case PK_SET_SPEED: w2_cmd_speed(d[0]); break;
    case PK_SELECT:
        for (int i = 0; i < W2_SELECT_MAX; i++) w2_selected[w2_active_slot][i] = i < d[0] ? slot_unit(d + 2 + 2 * i) : NULL;
        break;
    case PK_PLACEBOX:
        peons(0);
        u = first_selected();
        if (u && is(u, TF_WORKER | TF_TANKER) && u->owner == w2_active_slot) {
            w2_point at = {s16(d), s16(d + 2)};
            place(u, at, d[4]);
        }
        break;
    case PK_STOP_PEONS: peons(1); break;
    case PK_START_PEONS: peons(0); break;
    case PK_ACTION:
        peons(0);
        w2_action_type = d[6];
        if (w2_order_action(w2_action_type)) w2_group_order(s16(d), s16(d + 2), slot_unit(d + 4), w2_action_type);
        w2_action_type = 0;
        break;
    case PK_RIGHT_CLICK: w2_right_click((uint16_t)s16(d), (uint16_t)s16(d + 2), slot_unit(d + 4)); break;
    case PK_ORDER_KILL:
        u = first_selected();
        if (u && u->owner == w2_active_slot) w2_cancel_building(u, 1);
        break;
    case PK_ORDER_BUILD:
        u = slot_unit(d + 2);
        if (u && is(u, TFB_BUILDING) && u->owner == w2_active_slot) w2_build_start(u, d[1], d[0]);
        break;
    case PK_STOP_BUILD:
        u = first_selected();
        if (u && is(u, TFB_BUILDING) && u->owner == w2_active_slot) w2_build_stop(u);
        break;
    case PK_STRING: w2_cmd_chat(d, len); break;
    case PK_UNLOAD_TRANSPORT:
        u = first_selected();
        if (u && is(u, TF_TRANSPORT) && u->owner == w2_active_slot && slot_unit(d)) w2_unload_rider(u, slot_unit(d));
        break;
    case PK_CHEAT: w2_apply_cheats(u32(d), from); break;
    case PK_PAUSE_ON: w2_cmd_pause(1); break;
    case PK_PAUSE_OFF: w2_cmd_pause(0); break;
    default: break; /* null, chat, scenario, ready, alliances, save traffic */
    }
}
