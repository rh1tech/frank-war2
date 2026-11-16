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

/* frank-war2 engine: the animation sequencer. */
#include "anim.h"
#include "archive.h"
#include "facing.h"
#include "fight.h"
#include "hooks.h"
#include "slots.h"
#include "tables.h"
#include "world.h"

#define SCRIPT_ID 1115
#define SCRIPT_MAX 6000
#define UNIT_TYPES 110
#define ANIM_MOVE 3
#define ANIM_ATTACK 4
#define MOV_EVEN_LAND 0 /* movement class 0 is the only one not even-aligned */

int8_t w2_anim_haste;
uint8_t w2_anim_loaded;
w2_unit *w2_cur_unit;
uint8_t w2_move_speed[W2_MOBILE], w2_attack_speed[W2_MOBILE], w2_attack_delay[W2_MOBILE];

static _Alignas(4) uint8_t code[SCRIPT_MAX];
static size_t code_len;

enum {
    OP_END, OP_SLEEP, OP_DEAD, OP_BRANCH, OP_FRAME, OP_MOVE, OP_MOVE_FRAME, OP_SLEEP_HD, OP_SLEEP_H, OP_SLEEP_D,
    OP_SOUND, OP_ATTACK, OP_SLEEP_PEON, OP_WATER_MOVE, OP_WATER_MOVE_FRAME, OP_NEUTRAL,
};

static unsigned u16_at(size_t at) { return code[at] | code[at + 1] << 8; }
/* a branch's target: its operand is aligned to an even offset */
static unsigned branch_target(size_t at) { return u16_at(at + (at & 1)); }

/* the start of script `action` of entry `slot` (unit type, or 110 + missile type) */
static unsigned script_start(int slot, int action) {
    unsigned table = u16_at(2 * (size_t)slot);
    return u16_at(table + 2 * (unsigned)action);
}

/* the length of a script */
static unsigned script_length(unsigned at) {
    unsigned ticks = 0;
    int ends = 2;
    while (ends) {
        switch (code[at++]) {
        case OP_END: ticks++, ends--; break;
        case OP_SLEEP: case OP_SLEEP_HD: case OP_SLEEP_H: case OP_SLEEP_D: case OP_SLEEP_PEON: ticks += code[at++]; break;
        case OP_DEAD: ticks += code[at++]; break;
        case OP_BRANCH: at = branch_target(at); break;
        case OP_FRAME: case OP_MOVE: case OP_WATER_MOVE: at++; break;
        case OP_MOVE_FRAME: case OP_WATER_MOVE_FRAME: at += 2; break;
        default: break; /* SOUND, ATTACK, NEUTRAL */
        }
    }
    return ticks;
}

static void speed_table(int action, uint8_t *speed, uint8_t *delay, int halve_even) {
    for (int t = 0; t < W2_MOBILE; t++) speed[t] = (uint8_t)script_length(script_start(t, action));
    unsigned base = speed[0];
    for (int t = 0; t < W2_MOBILE; t++) {
        if (halve_even && w2_move_class[t] != MOV_EVEN_LAND) speed[t] /= 2;
        if (delay) delay[t] = speed[t];
        if (speed[t]) speed[t] = (uint8_t)(base * 10 / speed[t]);
    }
}

int w2_anim_load(void) {
    int32_t n = w2_arc_size(SCRIPT_ID);
    if (n < 0 || n > SCRIPT_MAX || w2_arc_read(SCRIPT_ID, 0, code, (size_t)n) != (size_t)n) return -1;
    code_len = (size_t)n;
    if (!w2_move_speed[0]) {
        speed_table(ANIM_MOVE, w2_move_speed, NULL, 1);
        speed_table(ANIM_ATTACK, w2_attack_speed, w2_attack_delay, 0);
    }
    return 0;
}

void w2_anim_set_unit(w2_unit *u, int action) {
    u->anim.script = (uint16_t)script_start(u->type, action);
    u->anim.timer = 1;
    u->anim.action = (uint8_t)action;
}

void w2_anim_set_missile(w2_missile *m, int action) {
    m->anim.script = (uint16_t)script_start(UNIT_TYPES + m->type, action);
    m->anim.timer = 1;
    m->anim.action = (uint8_t)action;
}


static uint8_t halved(uint8_t n) { return n >> 1 ? (uint8_t)(n >> 1) : 1; }
static uint8_t sleep_for(int op, uint8_t n) {
    switch (op) {
    case OP_SLEEP_PEON:
        if (w2_anim_loaded) n++;
        /* fall through */
    case OP_SLEEP_HD:
        return w2_anim_haste > 0 ? halved(n) : w2_anim_haste < 0 ? (uint8_t)(2 * n) : n;
    case OP_SLEEP_H: return w2_anim_haste > 0 ? halved(n) : n;
    case OP_SLEEP_D: return w2_anim_haste < 0 ? (uint8_t)(2 * n) : n;
    default: return n;
    }
}

#define REDRAW 0x20 /* the draw flags' redraw mark */

static void move(w2_anim *a, int k, int scale) {
    a->pix.x = (int16_t)(a->pix.x + k * scale * w2_face_dx[a->face & 7]);
    a->pix.y = (int16_t)(a->pix.y + k * scale * w2_face_dy[a->face & 7]);
    a->draw |= REDRAW;
}

static void show_frame(w2_anim *a, uint8_t frame) {
    if (frame == a->frame) return;
    a->frame = frame;
    a->draw |= REDRAW;
}

int w2_anim_step(w2_anim *a) {
    if (--a->timer != 0) return 0;
    size_t at = a->script;
    int ended = 0;
    for (;;) {
        int op = code[at++];
        if (op == OP_END) {
            a->timer++;
            ended = 1;
            break;
        }
        if (op == OP_DEAD) {
            a->timer = 0;
            break;
        }
        if (op == OP_SLEEP || op == OP_SLEEP_HD || op == OP_SLEEP_H || op == OP_SLEEP_D || op == OP_SLEEP_PEON) {
            a->timer = sleep_for(op, code[at++]);
            break;
        }
        switch (op) {
        case OP_BRANCH: at = branch_target(at); break;
        case OP_FRAME: show_frame(a, code[at++]); break;
        case OP_MOVE: move(a, code[at++], 1); break;
        case OP_MOVE_FRAME: move(a, code[at], 1), show_frame(a, code[at + 1]), at += 2; break;
        case OP_WATER_MOVE: move(a, code[at++], 2); break;
        case OP_WATER_MOVE_FRAME: move(a, code[at], 2), show_frame(a, code[at + 1]), at += 2; break;
        case OP_SOUND:
            w2_anim_sound(a->sound, w2_cur_unit);
            a->sound = 0;
            break;
        case OP_ATTACK: w2_anim_attack(w2_cur_unit); break;
        case OP_NEUTRAL: w2_change_owner(w2_cur_unit, W2_NEUTRAL_SLOT); break;
        default: break;
        }
    }
    a->script = (uint16_t)at;
    return ended;
}
