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

/* frank-war2 engine: one simulation tick. */
#ifndef W2_TICK_H
#define W2_TICK_H

#include <stdint.h>

extern int w2_mask_counter;
extern uint16_t w2_minimap_timer;

/* (the caller skips it while paused) */
void w2_tick(void);
/* the timer at set-up, and a forced redraw */
void w2_minimap_reset(void);
void w2_minimap_force(void);
/* each tick: 1 if the minimap is redrawn now (`scrolled`: the view moved) */
int w2_minimap_due(int scrolled);
/* after a redraw: the flags of the drawn units are cleared on a timed redraw */
void w2_minimap_drawn(void);

#endif
