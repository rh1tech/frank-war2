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

/* frank-war2 engine: the cost registers and the building-builds order:
 * starting, progress, cancelling and the four kinds of finish
 *. */
#include "training.h"
#include "counts.h"
#include "hooks.h"
#include "ids.h"
#include "lifecycle.h"
#include "orderstate.h"
#include "players.h"
#include "tables.h"
#include "unitpass.h"
#include "world.h"

#include <stddef.h>

#define TFB_TOWER 0x00100000u
#define UFB_BUILDING 0x0010
#define UFB_BUILD_CANCEL 0x0020
#define AUTO_BUILDING 0x02
#define CH_FAST_BUILD 0x02u
#define CANCEL_CARD 117
#define FIRST_BUILDING 58
#define CLERICS_BIT 0x00100000u
#define VISION_BIT 0x001u
#define EYE_BIT 0x400u
#define RANGER_BIT 0x00010000u

/* one shared set for the whole game */
static struct {
    uint16_t steps;
    int32_t gold, lumber, oil;
} reg;

static int stocks_short(int owner) {
    int s = 0;
    if (w2_gold[owner] < reg.gold) s = SHORT_GOLD;
    else if (w2_lumber[owner] < reg.lumber) s = SHORT_LUMBER;
    else if (w2_oil[owner] < reg.oil) s = SHORT_OIL;
    if (s) w2_cost_failed(s);
    return s;
}

int w2_cost_of_type(const w2_unit *u, int type) {
    int o = u->owner;
    if (type < FIRST_BUILDING && w2_cnt_food[o] <= w2_cnt_total_men[o] - w2_cnt_monsters[o]) {
        w2_cost_failed(SHORT_FOOD);
        return SHORT_FOOD;
    }
    reg.steps = (uint16_t)(w2_build_time[type] * 2);
    reg.gold = w2_gold10[type] * 10;
    reg.lumber = w2_lumber10[type] * 10;
    reg.oil = w2_oil10[type] * 10;
    return stocks_short(o);
}

int w2_cost_of_upgrade(const w2_unit *u, int entry) {
    reg.steps = (uint16_t)(w2_up_time[entry] * 2);
    reg.gold = w2_up_gold[entry];
    reg.lumber = w2_up_lumber[entry];
    reg.oil = w2_up_oil[entry];
    return stocks_short(u->owner);
}

static int cost_of_kind(const w2_unit *b, int kind, int parm) {
    return kind == KIND_TRAIN || kind == KIND_UPGRADE ? w2_cost_of_type(b, parm) : w2_cost_of_upgrade(b, parm);
}

void w2_cost_pay(int owner) {
    w2_gold[owner] -= reg.gold;
    w2_lumber[owner] -= reg.lumber;
    w2_oil[owner] -= reg.oil;
}

void w2_cost_refund(int owner) {
    w2_gold[owner] += reg.gold;
    w2_lumber[owner] += reg.lumber;
    w2_oil[owner] += reg.oil;
}

/* ---- starting and stopping ---- */

static void show_future(w2_unit *b, int type) {
    int was = b->type;
    b->type = (uint8_t)type;
    w2_regroup(b);
    b->anim.frame = 1;
    b->anim.draw |= DRAWB_REDRAW;
    b->type = (uint8_t)was;
}

int w2_build_start(w2_unit *b, int parm, int kind) {
    if (!(w2_type_flags[b->type] & TFB_BUILDING) || (b->uflags & UFB_BUILDING)) return 0;
    int short_of = cost_of_kind(b, kind, parm);
    if (short_of) {
        if (b->owner == w2_local_slot) w2_say(b, W2_SAY_COST, short_of);
        return 0;
    }
    w2_cost_pay(b->owner);
    switch (kind) {
    case KIND_TRAIN: w2_cnt_men_in_progress[b->owner]++; break;
    case KIND_RESEARCH: w2_tech_researching[b->owner] |= w2_up_bit[parm]; break;
    case KIND_SPELL: w2_spells_researching[b->owner] |= w2_up_bit[parm]; break;
    case KIND_UPGRADE: show_future(b, parm); break;
    }
    b->card = CANCEL_CARD;
    b->mp = 1;
    b->uflags |= UFB_BUILDING;
    b->role.work.job = (uint8_t)kind;
    b->role.work.job_arg = (uint8_t)parm;
    b->role.work.progress = 0;
    b->role.work.total = reg.steps;
    w2_set_next(b, ORD_BUILDING_BUILDS);
    return 1;
}

void w2_build_stop(w2_unit *b) {
    if (!(b->uflags & UFB_BUILDING)) return;
    b->uflags |= UFB_BUILD_CANCEL;
    if (b->role.work.job == KIND_TRAIN && (b->role.work.auto_bits & AUTO_BUILDING)) {
        b->role.work.auto_bits = 0;
        b->role.work.paused = 0;
    }
}

/* ---- the finishes ---- */

static void trained(w2_unit *b, int complete) {
    int o = b->owner, type = b->role.work.job_arg;
    if (!complete) {
        w2_cost_refund(o);
    } else if (!w2_create_near(b->at.x, b->at.y, type, o, w2_size[b->type])) {
        if (o == w2_local_slot) w2_say(b, W2_SAY_NO_EXIT, w2_create_error);
        w2_cost_refund(o);
    } else if (o == w2_local_slot) {
        w2_sound_trained(type);
        if (b->role.work.auto_bits & AUTO_BUILDING) w2_auto_train_done(b);
    }
    w2_cnt_men_in_progress[o]--;
}

static void upgrade_marked(w2_unit *b) {
    w2_mark_upgrade_done(b, b->role.work.job_arg);
    if (b->task.bldg.auto_upgrade) w2_auto_upgrade_done(b);
}

static void spell_learned(w2_unit *b, int complete) {
    int o = b->owner;
    uint32_t bit = w2_up_bit[b->role.work.job_arg];
    if (!(w2_spells_researching[o] & bit)) return;
    w2_spells_researching[o] ^= bit;
    if (!complete) {
        w2_cost_refund(o);
        return;
    }
    upgrade_marked(b);
    w2_spells_known[o] |= bit;
    if (bit != CLERICS_BIT) return;
    if (w2_spells_allowed[o] & VISION_BIT) w2_spells_known[o] |= VISION_BIT;
    w2_convert(o, 6, 12, 1);
    if (w2_spells_allowed[o] & EYE_BIT) w2_spells_known[o] |= EYE_BIT;
    w2_convert(o, 7, 13, 1);
}

static uint8_t *level_line(int line) {
    uint8_t *const lines[] = {w2_lvl_arrows,    w2_lvl_swords,  w2_lvl_shields, w2_lvl_boat_attack,
                              w2_lvl_boat_armor, w2_lvl_boat_speed, w2_lvl_catapult, w2_lvl_ranger,
                              w2_lvl_longbow,   w2_lvl_scouts,  w2_lvl_marks};
    return lines[line];
}

static void researched(w2_unit *b, int complete) {
    int o = b->owner, entry = b->role.work.job_arg;
    uint32_t bit = w2_up_bit[entry];
    if (!(w2_tech_researching[o] & bit)) return;
    w2_tech_researching[o] ^= bit;
    if (!complete) {
        w2_cost_refund(o);
        return;
    }
    level_line(w2_up_line[entry])[o]++;
    if (bit == RANGER_BIT) {
        w2_convert(o, 8, 18, 1);
        w2_convert(o, 9, 19, 1);
    }
    upgrade_marked(b);
}

static void upgraded(w2_unit *b, int complete) {
    int type = b->role.work.job_arg;
    if (b->sflags & SFB_NEAR_DEAD) return;
    if (!complete) {
        w2_cost_refund(b->owner);
        w2_regroup(b);
    } else {
        b->hp = (uint16_t)(b->hp + w2_hp[type] - w2_hp[b->type]);
        w2_count_remove(b);
        b->type = (uint8_t)type;
        w2_count_add(b);
        if (w2_type_flags[b->type] & TFB_TOWER) w2_set_next(b, ORD_STAND_ATTACK);
        upgrade_marked(b);
    }
    b->anim.frame = 0;
    b->anim.draw |= DRAWB_REDRAW;
}

/* ---- progress ---- */

int w2_training_handler(w2_unit *b) {
    static void (*const finish[4])(w2_unit *, int) = {trained, spell_learned, researched, upgraded};
    w2_work *w = &b->role.work;
    int complete = 1;
    if (b->uflags & UFB_BUILD_CANCEL) {
        complete = 0;
    } else if (w->progress < w->total) {
        int held = w->job == KIND_TRAIN && (w->auto_bits & AUTO_BUILDING) && w->paused;
        if (!held) {
            unsigned left = (unsigned)(w->total - w->progress);
            w->progress = (uint16_t)(w->progress + ((w2_cheats & CH_FAST_BUILD) ? (left > 10 ? 10 : left) : 1));
        }
        b->mp = (uint8_t)(255 * w->progress / w->total);
        return 0;
    }
    b->card = b->type;
    b->uflags &= (uint16_t)~(UFB_BUILDING | UFB_BUILD_CANCEL);
    w2_set_next(b, ORD_BUILDING_WAIT);
    b->mp = 0;
    w->progress = 0;
    cost_of_kind(b, w->job, w->job_arg);
    finish[w->job & 3](b, complete);
    w2_panel_refresh();
    return 1;
}
