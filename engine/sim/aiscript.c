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

/* frank-war2 engine: the AI records and the AI script engine
 *. */
#include "aiscript.h"
#include "aistate.h"
#include "archive.h"
#include "counts.h"
#include "ids.h"

#include <stddef.h>

#define AI_FILE_ID 1114
#define AI_FILE_MAX 25000
#define NET_PLAYERS 8

enum { OP_STORE, OP_BRANCH, OP_SLEEP, OP_WAIT };

w2_ai_player w2_ai[W2_PLAYER_SLOTS];
uint8_t w2_ai_script[W2_PLAYER_SLOTS];
const uint8_t *w2_ai_file;

static uint8_t file[AI_FILE_MAX];

static unsigned word_at(uint32_t pos) { return (unsigned)(file[pos] | file[pos + 1] << 8); }

const uint8_t *w2_ai_build_list(int slot) { return file + w2_ai[slot].build_list; }

unsigned w2_ai_build_wait(int slot, int type) { return word_at(w2_ai[slot].build_wait + 2u * (unsigned)(type - 58)); }

int w2_ai_load(void) {
    int32_t n = w2_arc_size(AI_FILE_ID);
    if (n < 0 || n > AI_FILE_MAX || w2_arc_read(AI_FILE_ID, 0, file, (size_t)n) != (size_t)n) return -1;
    w2_ai_file = file;
    return 0;
}


static int holds(int p, unsigned cond) {
    const w2_ai_player *a = &w2_ai[p];
    switch (cond) {
    case 0: return w2_cnt_shipyards[p] != 0;
    case 1: return w2_cnt_keeps[p] != 0;
    case 2: return w2_cnt_castles[p] != 0;
    case 3: return w2_cnt_workers[p] >= a->want_workers;
    case 4: return w2_cnt_ai_land[p] >= a->land_size * a->land_count;
    case 5: return w2_cnt_ai_sea[p] >= a->sea_size * a->sea_count;
    case 6: return w2_cnt_ai_air[p] >= a->air_size * a->air_count;
    case 7:
        for (int q = 0; q < NET_PLAYERS; q++)
            if (w2_enemy[p][q] && w2_cnt_workers[q]) return 1;
        return 0;
    default: return 0;
    }
}

/* a word operand: skip a padding byte at an odd position */
static unsigned operand(w2_ai_player *a) {
    a->pos += a->pos & 1;
    return word_at(a->pos);
}

static void step(int p) {
    w2_ai_player *a = &w2_ai[p];
    unsigned op = file[a->pos++];
    switch (op) {
    case OP_STORE: {
        unsigned at = file[a->pos], value = file[a->pos + 1];
        a->pos += 2;
        ((uint8_t *)a)[at] = (uint8_t)value;
        break;
    }
    case OP_BRANCH: a->pos = operand(a); break;
    case OP_SLEEP:
        a->timer = operand(a);
        a->pos += 2;
        break;
    case OP_WAIT:
        if (holds(p, file[a->pos])) a->pos++;
        else a->pos--;
        a->timer = 1;
        break;
    default: break;
    }
}


static void run(int p) {
    w2_ai_player *a = &w2_ai[p];
    if (a->timer) {
        a->timer--;
        return;
    }
    while (!a->timer) step(p);
}

void w2_ai_scripts_start(void) {
    for (int p = 0; p < NET_PLAYERS; p++) {
        w2_ai_player *a = &w2_ai[p];
        unsigned head = word_at(2u * w2_ai_script[p]);
        a->build_list = word_at(head);
        a->build_wait = word_at(head + 2);
        a->pos = head + 4;
        a->timer = 0;
        a->build_limit = 0xFF;
        run(p);
    }
}

void w2_ai_scripts_run(void) {
    for (int p = 0; p < NET_PLAYERS; p++)
        if (w2_owner_type[p] == OWNER_COMPUTER) run(p);
}
