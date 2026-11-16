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

/* frank-war2 engine front end: the map view. */
#ifndef W2_VIEW_H
#define W2_VIEW_H

#define W2_VIEW_CELLS_X 20
#define W2_VIEW_CELLS_Y 15

extern int w2_view_all; /* draw everything, fog ignored (display only) */

/* the era's art (VRAM image and sprite groups); 0 or -1 */
int w2_view_load(int era);
/* the map at view origin (vx, vy), in PSX pixels on the 16-pixel grid */
void w2_view_draw(int vx, int vy);

/* the placement ghost at screen (sx, sy) */
void w2_view_ghost(int type, int sx, int sy);

#endif
