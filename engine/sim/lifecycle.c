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

/* frank-war2 engine: a unit's life from slot to slot: creation, death,
 * freeing, cancelling a construction, and men put back on the map
 *. */
#include "lifecycle.h"
#include "aiplan.h"
#include "counts.h"
#include "facing.h"
#include "footprint.h"
#include "hooks.h"
#include "formation.h"
#include "ids.h"
#include "training.h"
#include "map.h"
#include "missiles.h"
#include "newgame.h"
#include "orderstate.h"
#include "players.h"
#include "prilist.h"
#include "rng.h"
#include "slots.h"
#include "tables.h"
#include "world.h"

#include <stddef.h>
#include <string.h>

#define TFB_MOBILE 0x0000001Fu
#define TFB_CRITTER 0x00000010u
#define TFB_CATAPULT 0x00000004u
#define TFB_TOWER 0x00100000u
#define TFB_CASTER 0x00020000u
#define SFB_PAUSES (0x1000 | 0x0800)
#define UFB_TRAINING 0x0010
#define UFB_TRAIN_CANCEL 0x0020
#define ORD_VICTORY_CIRCLE 59
#define ZEPPELIN 41
#define OIL_PATCH 93
#define CIRCLE 100
#define WALL_HUMAN 103
#define WALL_ORC 104
#define CORPSE 105
#define LAST_BUILDING 104
#define CANCEL_CARD 117
#define SPARKLE 22
#define NO_RIDER 0xFFFFu
#define NEAR 12       /* placement range */
#define UNLOAD_NEAR 6 /* from a transport */

int w2_create_error;

static uint32_t tf_of(int type) { return w2_type_flags[type]; }
static uint32_t tf(const w2_unit *u) { return tf_of(u->type); }
static int near_dead(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) != 0; }
static int hidden_rider_of(const w2_unit *m, const w2_unit *host) {
    return !near_dead(m) && (m->sflags & SFB_HIDDEN) && (tf(m) & TFB_MOBILE) && m->task.target.goal_unit == host;
}
static int slot_of(const w2_unit *u) { return (int)(u - w2_units); }

/* ---- placing near a box ---- */

typedef struct {
    int cls, region_rule;
    uint16_t region;
} spot_rule;

static unsigned class_uflags(int cls) {
    static const uint16_t by_class[4] = {0x0000, 0x0006, 0x000A, 0x000A};
    return by_class[cls & 3];
}

static int spot_ok(void *ctx, w2_point p) {
    const spot_rule *r = ctx;
    unsigned cf = class_uflags(r->cls);
    if ((cf & UFB_EVEN) && ((p.x | p.y) & 1)) return 0;
    if (r->region_rule && w2_regions[p.y * w2_map_size + p.x] != r->region) return 0;
    if ((cf & UFB_IN_WATER) && !w2_cell_has(p.x, p.y, SQB_WATER)) return 0;
    return !w2_cell_has(p.x, p.y, w2_blocks(r->cls));
}

static int find_place(w2_point *at, int cls, w2_point size, w2_point aim, int range, int region_rule) {
    spot_rule r = {cls, region_rule, 0};
    if (region_rule) r.region = w2_regions[aim.y * w2_map_size + aim.x];
    return w2_find_spot(at, size, aim, range, spot_ok, &r);
}

static void stand_at(w2_unit *u, w2_point p) {
    u->sflags &= (uint16_t)~SFB_HIDDEN;
    u->at = p;
    u->anim.pix.x = (int16_t)(p.x * 32), u->anim.pix.y = (int16_t)(p.y * 32);
    w2_put_man(u);
    u->anim.draw |= DRAWB_REDRAW;
}

int w2_put_outside(w2_unit *u, w2_point size) {
    w2_point p = u->at;
    if (!find_place(&p, u->cls, size, u->task.target.goal, NEAR, 0)) {
        w2_kill(u);
        return 0;
    }
    stand_at(u, p);
    u->anim.face = (uint8_t)w2_face_target(u);
    return 1;
}

int w2_unload_rider(w2_unit *t, w2_unit *u) {
    if (t->order != ORD_WAIT && t->order != ORD_UNLOAD_ALL) return 0;
    int seat = 0;
    while (seat < W2_PASSENGERS && t->role.cargo.riders[seat] != slot_of(u)) seat++;
    if (seat == W2_PASSENGERS) return 0;
    w2_point p = t->at, one = {1, 1};
    if (!find_place(&p, u->cls, one, t->at, UNLOAD_NEAR, 1)) return 0;
    stand_at(u, p);
    w2_set_current(u, ORD_GUARD);
    t->role.cargo.riders[seat] = NO_RIDER;
    if (u->owner == w2_local_slot) w2_panel_refresh();
    return 1;
}

/* ---- creation ---- */

static int touches(const w2_unit *a, const w2_unit *b) {
    int ax0 = a->at.x, ay0 = a->at.y, ax1 = ax0 + w2_size[a->type].x, ay1 = ay0 + w2_size[a->type].y;
    int bx0 = b->at.x, by0 = b->at.y, bx1 = bx0 + w2_size[b->type].x, by1 = by0 + w2_size[b->type].y;
    if (b->type == CORPSE) bx0--, by0--, bx1++, by1++;
    return ax1 >= bx0 && bx1 >= ax0 && ay1 >= by0 && by1 >= ay0;
}

/* dying units under a new foundation are hidden */
static void hide_dying_under(w2_unit *b) {
    w2_foundation_shown(b);
    for (int i = w2_pri_count - 1; i >= 0; i--) {
        w2_unit *d = w2_pri[i];
        if ((d->sflags & (SFB_DEAD | SFB_FREE | SFB_HIDDEN)) || !(d->sflags & SFB_DYING) || !touches(b, d)) continue;
        d->sflags |= SFB_HIDDEN;
        if (d->type != CORPSE) w2_rubble_erased(d);
    }
}

static void take_over_patch(w2_unit *platform) {
    w2_unit *patch = w2_oil_patch_at(platform->at.x, platform->at.y);
    platform->task.bldg.gold = patch->task.bldg.gold;
    patch->sflags |= SFB_HIDDEN;
    w2_rubble_shown(patch);
    w2_kill(patch);
}

static void start_foundation(w2_unit *u) {
    w2_cnt_bldgs_in_progress[u->owner]++;
    u->sflags |= SFB_FOUNDATION;
    u->card = CANCEL_CARD;
    hide_dying_under(u);
    unsigned full = w2_hp[u->type], hp = full / 10;
    u->hp = (uint16_t)(hp > 40 ? 40 : hp);
    u->task.bldg.hp_step = (int16_t)(full - u->hp);
    u->task.bldg.hp_err = w2_build_time[u->type];
}

static void building_born(w2_unit *u, int setup) {
    u->task.bldg.fog_frame = 0xFF;
    u->task.bldg.fog_group = 0xFF;
    u->task.bldg.fire_frame = (uint8_t)(w2_rng(0x37) % 6);
    if (u->type == OIL_PATCH || u->type == CIRCLE) u->sflags |= SFB_COMPLETED;
    else if (!setup) start_foundation(u);
    if (u->type != OIL_PATCH) w2_put_building(u);
    int next = ORD_BUILDING_WAIT;
    if (tf(u) & TFB_TOWER) next = ORD_STAND_ATTACK;
    else if (u->type == CIRCLE) next = ORD_VICTORY_CIRCLE;
    w2_set_next(u, next);
}

static void man_born(w2_unit *u) {
    if (tf(u) & TFB_CASTER) {
        u->role.man.counter = 40;
        u->mp = 0xFF / 3;
    }
    u->role.man.saved_at = u->at;
    w2_put_man(u);
    u->sflags |= SFB_COMPLETED;
    if (tf(u) & TFB_TRANSPORT)
        for (int i = 0; i < W2_PASSENGERS; i++) u->role.cargo.riders[i] = NO_RIDER;
}

w2_unit *w2_create_unit(int px, int py, int type, int owner) {
    int setup = w2_in_setup();
    w2_unit *u = w2_slot_alloc(owner);
    if (!u) {
        w2_create_error = CREATE_NO_SLOT;
        return NULL;
    }
    w2_unit *keep_next = u->next;
    memset(u, 0, sizeof *u);
    u->owner = u->creator = (uint8_t)owner;
    u->next = keep_next;

    int cls = w2_move_class[type];
    px &= ~31, py &= ~31;
    u->anim.pix.x = (int16_t)px, u->anim.pix.y = (int16_t)py;
    u->at.x = (int16_t)(px >> 5), u->at.y = (int16_t)(py >> 5);
    if (!w2_can_stand(cls, u->at.x, u->at.y, type)) {
        w2_create_error = CREATE_BLOCKED;
        w2_slot_free(u);
        return NULL;
    }

    u->type = u->card = (uint8_t)type;
    u->cls = (uint8_t)cls;
    u->sflags = setup ? SFB_PREPLACED : 0;
    u->uflags = (uint16_t)class_uflags(cls);
    u->hp = w2_hp[type];
    u->mp = w2_has_mana[type];
    u->masked = 0xFF;
    w2_pri_insert(u);

    if (!setup && (tf(u) & TFB_OIL_PLATFORM)) take_over_patch(u);
    if (w2_decay[type] && !setup) {
        u->role.man.counter = w2_decay[type];
        u->mp = 0xFF;
    } else if (tf(u) & TFB_MOBILE) {
        u->anim.face = (uint8_t)(w2_rng(0x34) & 7);
    }
    w2_set_current(u, ORD_GUARD);
    if (setup) u->sflags |= SFB_COMPLETED;

    if (type >= 58 && type <= LAST_BUILDING) building_born(u, setup);
    else man_born(u);

    w2_regroup(u);
    w2_count_add(u);
    w2_ai_unit_created(u);
    u->anim.draw |= DRAWB_REDRAW;
    u->anim.timer = (uint8_t)(u->anim.timer + (w2_rng(0x35) & 7));
    w2_create_error = CREATE_OK;
    return u;
}

w2_unit *w2_create_near(int x, int y, int type, int owner, w2_point size) {
    w2_point p = {(int16_t)x, (int16_t)y};
    w2_create_error = CREATE_OK;
    if (!find_place(&p, w2_move_class[type], size, p, NEAR, 0)) {
        w2_create_error = CREATE_BLOCKED;
        return NULL;
    }
    w2_unit *u = w2_create_unit(p.x * 32, p.y * 32, type, owner);
    if (u && (tf(u) & TFB_CRITTER)) w2_effect_at(p.x * 32 + 16, p.y * 32 + 16, SPARKLE);
    return u;
}

/* ---- death ---- */

static void kill_riders(const w2_unit *host) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++)
        if (hidden_rider_of(&w2_units[i], host)) w2_kill(&w2_units[i]);
}

static void man_killed(w2_unit *u) {
    w2_release_tree(u);
    w2_take_man(u);
    if (!w2_in_setup()) w2_sound_man_killed(u);
    if (tf(u) & TFB_WORKER) {
        u->role.man.flags &= (uint8_t)~MANB_LOADED;
        w2_regroup(u);
    }
    if ((tf(u) & TFB_CATAPULT) || u->type == ZEPPELIN) w2_effect_explosion(u);
    else if (tf(u) & TFB_TRANSPORT) kill_riders(u);
}

/* an oil platform with oil left gives it back as a patch, and hides */
static void platform_killed(w2_unit *u) {
    if (!u->task.bldg.gold) return;
    w2_unit *patch = w2_create_unit(u->at.x * 32, u->at.y * 32, OIL_PATCH, 15);
    if (patch) {
        patch->task.bldg.gold = u->task.bldg.gold;
        patch->anim.draw |= DRAWB_REDRAW;
    }
    u->sflags |= SFB_HIDDEN;
    u->anim.draw |= DRAWB_REDRAW;
    w2_rubble_shown(u);
}

static void building_killed(w2_unit *u) {
    if (!(u->sflags & SFB_HIDDEN) && u->type != WALL_HUMAN && u->type != WALL_ORC) {
        w2_sound_building_killed(u);
        w2_effect_explosion(u);
    }
    if (tf(u) & TFB_OIL_PLATFORM) platform_killed(u);
    w2_panel_refresh();
    if (u->uflags & UFB_TRAINING) {
        u->role.work.progress = 0;
        u->uflags |= UFB_TRAIN_CANCEL;
        w2_training_handler(u);
    } else if (!(u->sflags & SFB_COMPLETED)) {
        w2_cnt_bldgs_in_progress[u->owner]--;
    }
    kill_riders(u);
}

void w2_kill(w2_unit *u) {
    if (near_dead(u)) return;
    if (tf(u) & TFB_MOBILE) man_killed(u);
    else building_killed(u);
    w2_deselect(u);
    w2_ai_unit_killed(u);
    w2_set_current(u, ORD_DIE);
    u->sflags |= SFB_DYING;
    u->sflags &= (uint16_t)~SFB_PAUSES;
    w2_count_remove(u);
    u->uflags &= (uint16_t)~UFB_RESCUE;
}

void w2_free_unit(w2_unit *u) {
    w2_pri_remove(u);
    w2_slot_free(u);
}

/* ---- the cancel path ---- */

void w2_cancel_building(w2_unit *b, int if_incomplete) {
    if (near_dead(b) || (if_incomplete && (b->sflags & SFB_COMPLETED))) return;
    w2_gold[b->owner] += w2_gold10[b->type] * 10 * 3 / 4;
    w2_lumber[b->owner] += w2_lumber10[b->type] * 10 * 3 / 4;
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_unit *m = &w2_units[i];
        if (!hidden_rider_of(m, b)) continue;
        m->task.target.goal_unit = NULL;
        m->anim.timer = 1;
        if (m->order == ORD_PEON_BUILD && w2_put_outside(m, w2_size[b->type])) w2_set_next(m, ORD_GUARD);
    }
    w2_kill(b);
}
