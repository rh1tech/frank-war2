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

/* frank-war2 engine front end: the minimap. */
#ifndef W2_MINIMAP_H
#define W2_MINIMAP_H

extern int w2_minimap_shown;
extern int w2_minimap_held; /* a dialog is open: not drawn */

/* the era's palette, border and tile colours; 0 or -1 */
int w2_minimap_load(int era);
void w2_minimap_draw(int vx, int vy);
/* the map cell at screen (mx, my), 1 if it is on the minimap's area */
int w2_minimap_cell(int mx, int my, int *cx, int *cy);

#endif
