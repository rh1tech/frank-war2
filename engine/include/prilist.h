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
#ifndef W2_PRILIST_H
#define W2_PRILIST_H

#include "state.h"

extern w2_unit *w2_pri[W2_UNIT_SLOTS + 1]; /* NULL after the last entry */
extern int w2_pri_count;

void w2_pri_clear(void);
void w2_pri_insert(w2_unit *u);
void w2_pri_remove(const w2_unit *u);
void w2_pri_sort(void);
/* the entries for cell rows y0..y1; 0 if none, else *first..*last (indices) */
int w2_pri_window(int y0, int y1, int *first, int *last);

#endif
