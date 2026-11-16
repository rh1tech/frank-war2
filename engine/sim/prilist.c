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

/* frank-war2 engine: the y-sorted unit list and its window search
 *. */
#include "prilist.h"
#include "ids.h"

#include <stddef.h>
#include <string.h>

w2_unit *w2_pri[W2_UNIT_SLOTS + 1];
int w2_pri_count;

static int key(const w2_unit *u) { return (u->sflags & SFB_NEAR_DEAD) ? -32768 : u->anim.pix.y; }

void w2_pri_clear(void) {
    memset(w2_pri, 0, sizeof w2_pri);
    w2_pri_count = 0;
}

void w2_pri_insert(w2_unit *u) {
    int k = key(u), at = 0;
    while (at < w2_pri_count && key(w2_pri[at]) < k) at++;
    memmove(&w2_pri[at + 1], &w2_pri[at], (size_t)(w2_pri_count - at) * sizeof *w2_pri);
    w2_pri[at] = u;
    w2_pri[++w2_pri_count] = NULL;
}

void w2_pri_remove(const w2_unit *u) {
    for (int i = 0; i < w2_pri_count; i++)
        if (w2_pri[i] == u) {
            memmove(&w2_pri[i], &w2_pri[i + 1], (size_t)(w2_pri_count - i) * sizeof *w2_pri);
            w2_pri_count--;
            return;
        }
}

static void swap(int a, int b) {
    w2_unit *t = w2_pri[a];
    w2_pri[a] = w2_pri[b], w2_pri[b] = t;
}

void w2_pri_sort(void) {
    for (int i = 0; i + 1 < w2_pri_count; i++) {
        if (key(w2_pri[i + 1]) >= key(w2_pri[i])) continue;
        swap(i, i + 1);
        for (int j = i; j > 1 && key(w2_pri[j]) < key(w2_pri[j - 1]); j--) swap(j, j - 1);
    }
}

static int row(int i) { return w2_pri[i]->at.y; }

int w2_pri_window(int y0, int y1, int *first, int *last) {
    int lo_row = y0 - 3 < 0 ? 0 : y0 - 3, start = 0;
    while (start < w2_pri_count && (w2_pri[start]->sflags & SFB_NEAR_DEAD)) start++;
    if (start >= w2_pri_count) return 0;
    int end = w2_pri_count - 1;
    if (lo_row > row(end) || y1 < row(start)) return 0;

    int lo = start, hi = end, mid = (lo + hi) / 2;
    while (!(row(mid) < lo_row && row(mid + 1) >= lo_row) && lo != hi) {
        if (row(mid) < lo_row) lo = (lo + hi + 1) / 2;
        else hi = (lo + hi - 1) / 2;
        mid = (lo + hi) / 2;
    }
    if (row(mid) < lo_row) mid++;
    if (row(mid) > y1) return 0;
    *first = mid;

    lo = mid, hi = end, mid = (lo + hi) / 2;
    while (!(row(mid) > y1 && row(mid - 1) <= y1) && lo != hi) {
        if (row(mid) > y1) hi = (lo + hi - 1) / 2;
        else lo = (lo + hi + 1) / 2;
        mid = (lo + hi) / 2;
    }
    if (row(mid) > y1) mid--;
    *last = mid;
    return 1;
}
