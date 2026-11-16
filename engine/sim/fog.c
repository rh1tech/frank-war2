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

/* frank-war2 engine: revealing and re-fogging the mask maps. */
#include "fog.h"
#include "map.h"
#include "world.h"

#include <string.h>

uint8_t w2_fog_enabled;

/* a mask value is a set of hidden quarters; a = 1, b = 2, c = 4, d = 8 */
enum { QA = 1, QB = 2, QC = 4, QD = 8 };
enum { V_NONE = 0, V_TL, V_TM, V_TR, V_ML, V_MM, V_MR, V_BL, V_BM, V_BR, V_TLC, V_TRC, V_BLC, V_BRC, V_TLBRC, V_TRBLC,
       V_ALL };
static const uint8_t hidden_of[17] = {
    [V_NONE] = 0,
    [V_TL] = QA | QB | QC,
    [V_TM] = QA | QB,
    [V_TR] = QA | QB | QD,
    [V_ML] = QA | QC,
    [V_MM] = 0,
    [V_MR] = QB | QD,
    [V_BL] = QA | QC | QD,
    [V_BM] = QC | QD,
    [V_BR] = QB | QC | QD,
    [V_TLC] = QA,
    [V_TRC] = QB,
    [V_BLC] = QC,
    [V_BRC] = QD,
    [V_TLBRC] = QA | QD,
    [V_TRBLC] = QB | QC,
    [V_ALL] = QA | QB | QC | QD,
};
static uint8_t value_of[16]; /* the inverse, value 5 excluded */

static uint8_t combine(uint8_t v, uint8_t piece) {
    if (!value_of[QA | QB | QC | QD])
        for (int k = 0; k <= V_ALL; k++)
            if (k != V_MM) value_of[hidden_of[k]] = (uint8_t)k;
    return value_of[hidden_of[v] & hidden_of[piece]];
}

/* the piece at row r, column c of the n × n shape */
static uint8_t piece(int n, int r, int c) {
    int m = n - 1;
    int top = r < n / 2, left = c < n / 2;
    int rr = top ? r : m - r, cc = left ? c : m - c; /* folded into the top-left corner */
    /* corner, diagonal-adjacent and inner-corner pieces for this corner */
    uint8_t tl = top ? (left ? V_TL : V_TR) : (left ? V_BL : V_BR);
    uint8_t tlc = top ? (left ? V_TLC : V_TRC) : (left ? V_BLC : V_BRC);
    if (n == 3) {
        if (rr == 0 && cc == 0) return tl;
    } else if (n <= 9) {
        if (rr == 0 && cc == 0) return V_ALL;
        if (rr + cc == 1) return tl;
        if (rr == 1 && cc == 1) return tlc;
    } else {
        if (rr + cc <= 1) return V_ALL;
        if (rr + cc == 2) return tl;
        if (rr + cc == 3 && rr >= 1 && cc >= 1) return tlc;
    }
    if (r == 0) return V_TM;
    if (r == m) return V_BM;
    if (c == 0) return V_ML;
    if (c == m) return V_MR;
    return V_NONE;
}

void w2_reveal(int cx, int cy, int n, int p) {
    int x0 = cx - n / 2, y0 = cy - n / 2, size = w2_map_size;
    uint8_t bit = (uint8_t)(1u << p);
    for (int r = 0; r < n; r++) {
        int y = y0 + r;
        if (y < 0 || y >= size) continue;
        for (int c = 0; c < n; c++) {
            int x = x0 + c;
            if (x < 0 || x >= size) continue;
            int k = y * size + x;
            uint8_t pc = piece(n, r, c);
            if (p == w2_local_slot) {
                if (w2_fog_grey[k]) w2_fog_grey[k] = combine(w2_fog_grey[k], pc);
                if (!w2_fog_local[k]) continue;
                w2_fog_local[k] = combine(w2_fog_local[k], pc);
            }
            if (pc != V_ALL) w2_fog_all[k] &= (uint8_t)~bit;
        }
    }
}

void w2_fog_reset(void) {
    if (!w2_fog_enabled) return;
    memset(w2_fog_local, V_ALL, W2_MAP_CAP * W2_MAP_CAP);
    memset(w2_fog_all, 0xFF, W2_MAP_CAP * W2_MAP_CAP);
}

void w2_fog_disable(void) {
    memcpy(w2_fog_local, w2_fog_grey, W2_MAP_CAP * W2_MAP_CAP);
    for (int k = 0, cells = w2_map_size * w2_map_size; k < cells; k++)
        w2_fog_all[k] = w2_fog_local[k] != V_ALL ? 0 : (uint8_t)(1u << w2_local_slot);
}
