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

/* frank-war2 engine: the tick's unit work: the unit pass, the missile pass,
 * the buildings pass (construction, fire pictures), the spells pass (timers,
 * mana, decay), capture, reveals and unit conversion ("burning"). */
#include "unitpass.h"
#include "anim.h"
#include "casting.h"
#include "counts.h"
#include "fog.h"
#include "footprint.h"
#include "harvest.h"
#include "hooks.h"
#include "dispatch.h"
#include "ids.h"
#include "training.h"
#include "lifecycle.h"
#include "map.h"
#include "missiles.h"
#include "movestep.h"
#include "orders.h"
#include "orderstate.h"
#include "players.h"
#include "prilist.h"
#include "slots.h"
#include "tables.h"
#include "terrain.h"
#include "victory.h"
#include "world.h"

#include <stddef.h>

enum { KIND_STOP = 2, KIND_MOVE = 3 };
#define TFB_MOBILE 0x0000001Fu
#define TFB_CASTER 0x00020000u
#define SFB_NO_RETARGET 0x0200
#define SFB_PAUSE_ASKED 0x0800
#define SFB_PAUSED 0x1000
#define UFB_TRAINING 0x0010
#define UFB_TRAIN_CANCEL 0x0020
#define MISSILE_FREE 0x01
#define CH_FAST_BUILD 0x02u
#define ROUND 12
#define LIGHT_FIRE_REF 1 /* missile slot 0 */
#define HEAVY_FIRE_REF 2 /* missile slot 1 */
#define MINE_TYPE 92
#define WALL_HUMAN 103
#define WALL_ORC 104

static uint32_t tf(const w2_unit *u) { return w2_type_flags[u->type]; }
static int near_dead(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) != 0; }
static int mobile(const w2_unit *u) { return (tf(u) & TFB_MOBILE) != 0; }
static int human_owned(const w2_unit *u) { return w2_owner_type[u->owner] == OWNER_HUMAN; }

void w2_force_anim(w2_unit *u, int kind) {
    w2_anim_set_unit(u, kind);
    if (tf(u) & TFB_WORKER) w2_regroup(u);
    w2_anim_step(&u->anim);
}

/* ---- reveals ---- */

static int shape_of(const w2_unit *u) {
    if ((tf(u) & TFB_BUILDING) && !(u->sflags & SFB_COMPLETED)) return 7;
    if ((u->type == 18 || u->type == 19) && w2_lvl_scouts[u->owner]) return 19;
    unsigned s = w2_sight[u->type];
    return s ? (int)(2 * s + 1) : 3;
}

static void reveal_around(const w2_unit *at, int player) {
    w2_reveal(at->at.x + w2_size[at->type].x / 2, at->at.y + w2_size[at->type].y / 2, shape_of(at), player);
}

void w2_reveal_step(w2_unit *u) {
    if (human_owned(u)) reveal_around(u, u->owner);
}

static void periodic_reveal(w2_unit *u) {
    if (!(u->sflags & SFB_HIDDEN)) {
        w2_reveal_step(u);
        return;
    }
    const w2_unit *mine = u->task.target.goal_unit;
    if (human_owned(u) && mobile(u) && mine && mine->type == MINE_TYPE) reveal_around(mine, u->owner);
}

/* ---- capture ---- */

static void cancel_training(w2_unit *b) {
    b->role.work.progress = 0;
    b->uflags |= UFB_TRAIN_CANCEL;
    w2_training_handler(b);
}

static void capture(w2_unit *u, int owner, int with_sound) {
    if (tf(u) & TFB_BUILDING) {
        if (u->uflags & UFB_TRAINING) {
            cancel_training(u);
        } else if (!(u->sflags & SFB_COMPLETED)) {
            w2_cnt_bldgs_in_progress[u->owner]--;
            w2_cnt_bldgs_in_progress[owner]++;
        }
    }
    w2_captured[owner]++;
    w2_count_remove(u);
    w2_change_owner(u, owner);
    w2_count_add(u);
    if (with_sound) w2_sound_capture(u);
    w2_capture_shown(u);
}

static void capture_check(w2_unit *u) {
    int r = (u->uflags & UFB_EVEN) ? 2 : 1;
    int x0 = u->at.x - r, y0 = u->at.y - r;
    int x1 = u->at.x + w2_size[u->type].x + 1, y1 = u->at.y + w2_size[u->type].y + 1;
    x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > w2_map_size ? w2_map_size : x1, y1 = y1 > w2_map_size ? w2_map_size : y1;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            const w2_unit *m = w2_ground_units[y * w2_map_size + x];
            if (!m || m == u || !mobile(m) || near_dead(m) || !human_owned(m)) continue;
            int old = u->owner, taker = m->owner;
            capture(u, taker, 1);
            if (tf(u) & TFB_TOWN_HALL) {
                w2_unit *next;
                for (w2_unit *p = w2_unit_list[old]; p; p = next) {
                    next = p->next;
                    if (!near_dead(p)) capture(p, taker, 0);
                }
            }
            return;
        }
}

/* ---- the unit pass ---- */

/* and 6: 1 if the unit goes on to act */
static int sequencer(w2_unit *u) {
    if (u->sflags & SFB_PAUSED) {
        if (!(u->sflags & SFB_PAUSE_ASKED)) return 0;
        u->sflags &= (uint16_t)~(SFB_PAUSED | SFB_PAUSE_ASKED);
        return 1;
    }
    w2_anim_haste = (int8_t)(u->haste_time < 0 ? -1 : u->haste_time > 0 ? 1 : 0);
    w2_anim_loaded = u->role.man.flags & MANB_LOADED;
    if (!w2_anim_step(&u->anim)) return 0;
    if (u->sflags & SFB_PAUSE_ASKED) {
        u->sflags = (uint16_t)((u->sflags & ~SFB_PAUSE_ASKED) | SFB_PAUSED);
        return 0;
    }
    return 1;
}

static void act(w2_unit *u) {
    uint16_t inhibit = u->sflags & SFB_NO_RETARGET;
    int step = STEP_DISPATCH;
    if ((w2_orders[u->order].flags & OF_MOVE) && !w2_in_range(u)) step = w2_path_step(u);
    if (step != STEP_DISPATCH) {
        if (step == STEP_MOVE && u->anim.action != KIND_MOVE) w2_force_anim(u, KIND_MOVE);
        return;
    }
    if (u->anim.action == KIND_MOVE) w2_force_anim(u, w2_orders[u->order].anim);
    if (w2_order_handler(u)) w2_take_next(u);
    u->sflags &= (uint16_t)~inhibit;
}

static void unit_turn(w2_unit *u, int reveal) {
    if (u->sflags & SFB_FREE) return;
    if (reveal) periodic_reveal(u);
    if (u->flash_count) u->flash_count--;
    if (mobile(u) && !(tf(u) & TFB_TRANSPORT) && u->role.man.attack_timer) u->role.man.attack_timer--;
    if (!sequencer(u)) return;
    if ((u->uflags & UFB_RESCUE) && !human_owned(u)) capture_check(u);
    if (w2_take_next(u)) return;
    act(u);
}

/* ---- construction ---- */

static void show_progress(w2_unit *b) {
    uint8_t was = b->anim.frame;
    if (b->mp < 64) {
        b->anim.frame = 0;
    } else if (b->mp < 128) {
        b->anim.frame = 1;
    } else if (b->sflags & SFB_FOUNDATION) {
        b->sflags &= (uint16_t)~SFB_FOUNDATION;
        w2_regroup(b);
        b->anim.frame = 1;
    }
    if (was != b->anim.frame) b->anim.draw |= DRAWB_REDRAW;
}

static void builder_done(w2_unit *b, w2_unit *p) {
    w2_sound_build_done(p);
    w2_deliver(p);
    if (tf(p) & TFB_TANKER) {
        b->role.man.flags |= MANB_ENTERED; /* sic: the building's byte */
        w2_set_current(p, ORD_ENTER);
        return;
    }
    p->task.target.goal = b->at;
    if (w2_put_outside(p, w2_size[b->type])) w2_set_current(p, ORD_GUARD);
}

static void complete(w2_unit *b) {
    b->anim.frame = 0;
    b->anim.draw |= DRAWB_REDRAW;
    w2_anim_set_unit(b, KIND_STOP);
    b->mp++;
    w2_count_remove(b);
    b->sflags |= SFB_COMPLETED;
    w2_count_add(b);
    w2_cnt_bldgs_in_progress[b->owner]--;
    b->card = b->type;
    if (b->owner == w2_local_slot) w2_panel_refresh();
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_unit *p = &w2_units[i];
        if ((p->sflags & SFB_HIDDEN) && !near_dead(p) && mobile(p) && p->task.target.goal_unit == b) builder_done(b, p);
    }
    if (b->type == WALL_HUMAN || b->type == WALL_ORC) {
        w2_kill(b);
        b->sflags |= SFB_HIDDEN;
        w2_wall_build(b->at.x, b->at.y, b->owner);
    }
}

static void grow(w2_unit *b) {
    if (w2_cheats & CH_FAST_BUILD) b->task.bldg.built += ROUND;
    else if (++b->task.bldg.built % ROUND) return;
    w2_sound_build(b);
    int s = w2_build_time[b->type], full = w2_hp[b->type], rounds = (s + 1) * ROUND;
    if (b->task.bldg.built < rounds) {
        b->task.bldg.hp_err -= b->task.bldg.hp_step;
        while (b->task.bldg.hp_err <= 0) {
            b->hp++;
            b->task.bldg.hp_err += s;
        }
        int by_time = 255 * b->task.bldg.built / rounds, by_hp = 255 * b->hp / full;
        b->mp = (uint8_t)(by_time > by_hp ? by_time : by_hp);
        if (b->hp >= full) {
            b->hp = (uint16_t)full;
            b->task.bldg.built = (int16_t)rounds;
        }
        show_progress(b);
        return;
    }
    b->mp = 0xFF;
    if (b->task.bldg.built != rounds) complete(b);
}

/* "burning": the shared fire pictures */
static void burn(w2_unit *b) {
    w2_ref was = b->task.bldg.fire, now = 0;
    w2_auto_upgrade(b);
    unsigned full = w2_hp[b->type];
    if (b->hp < full / 2) now = HEAVY_FIRE_REF;
    else if (b->hp < full * 3 / 4) now = LIGHT_FIRE_REF;
    if (now) {
        b->task.bldg.fire = now;
        if (w2_missiles[now - 1].anim.draw & 0x7F) b->anim.draw |= DRAWB_INVALIDATE;
    } else if (b->task.bldg.fire) {
        b->task.bldg.fire = 0;
        b->anim.draw |= DRAWB_INVALIDATE;
    }
    if (was != b->task.bldg.fire) b->anim.draw |= DRAWB_INVALIDATE;
}

static void buildings_pass(void) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_unit *b = &w2_units[i];
        if (near_dead(b) || !(tf(b) & TFB_BUILDING)) continue;
        if (b->sflags & SFB_COMPLETED) burn(b);
        else grow(b);
    }
}

/* ---- the spells pass ---- */

static void spell_turn(w2_unit *u) {
    if (u->type == 19 && w2_lvl_marks[u->owner] && ++u->mp >= 240) {
        u->mp = 0;
        if (u->hp < w2_hp[u->type]) u->hp++;
    }
    if ((u->type == 14 || u->type == 15) && (u->invis_time || u->armor_time)) w2_kill(u);
    if (u->invis_time) u->invis_time--;
    if (u->armor_time) u->armor_time--;
    if (u->rage_time) u->rage_time--;
    if (u->reload) u->reload--;
    if (u->haste_time) u->haste_time = (int16_t)(u->haste_time + (u->haste_time > 0 ? -1 : 1));
    u->spells = 0;
    if (tf(u) & TFB_CASTER) {
        if (u->mp != 0xFF && !--u->role.man.counter) {
            u->role.man.counter = 40;
            u->mp++;
        }
    } else if (w2_decay[u->type] && !(u->sflags & SFB_PREPLACED) && !--u->role.man.counter) {
        if (u->mp) u->mp--;
        else if (u->hp < 5) w2_kill(u);
        else u->hp -= 5;
        u->role.man.counter = w2_decay[u->type];
    }
}

static void spells_pass(void) {
    w2_runes_pass();
    for (int i = 0; i < W2_UNIT_SLOTS; i++)
        if (!near_dead(&w2_units[i])) spell_turn(&w2_units[i]);
}

void w2_run_units(int reveal) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        w2_cur_unit = &w2_units[i];
        unit_turn(w2_cur_unit, reveal);
    }
    w2_cur_unit = NULL;
    for (int i = 0; i < W2_MISSILE_SLOTS; i++) {
        w2_missile *m = &w2_missiles[i];
        if (!(m->flags & MISSILE_FREE) && w2_anim_step(&m->anim)) w2_missile_dispatch(m);
    }
    buildings_pass();
    spells_pass();
    w2_pri_sort();
}

/* ---- the rest ---- */

void w2_transport_guard_check(w2_unit *u) {
    if (u->order != ORD_GUARD) return;
    if (w2_cell_has(u->at.x, u->at.y, SQB_SHORE) || ((u->at.x | u->at.y) & 1)) {
        u->order = ORD_WAIT;
    } else {
        u->cls = MOV_WATER;
        u->uflags |= UFB_EVEN;
    }
}

static void become(w2_unit *u, int type) {
    u->hp = (uint16_t)(u->hp + w2_hp[type] - w2_hp[u->type]);
    u->type = u->card = (uint8_t)type;
    u->cls = w2_move_class[type];
    u->mp = w2_has_mana[type];
    if (tf(u) & TFB_CASTER) {
        u->role.man.counter = 40;
        u->mp = 0xFF / 3;
    }
    u->role.man.saved_at = u->at;
    w2_regroup(u);
}

void w2_convert(int owner, int from, int into, int allow_rescue) {
    for (w2_unit *u = w2_unit_list[owner]; u; u = u->next) {
        if (near_dead(u)) continue;
        if (u->type == 60 || u->type == 61) {
            if (u->owner == w2_local_slot && u->role.work.auto_bits) w2_auto_train_convert(u, from, into);
            if ((u->uflags & UFB_TRAINING) && u->role.work.job_arg == from) {
                u->role.work.job_arg = (uint8_t)into;
                continue;
            }
        }
        if (u->type != from) continue;
        w2_count_remove(u);
        become(u, into);
        if (!allow_rescue && (into == 16 || into == 17)) u->uflags &= (uint16_t)~UFB_RESCUE;
        w2_count_add(u);
        u->anim.draw |= DRAWB_REDRAW;
    }
    w2_panel_refresh();
}
