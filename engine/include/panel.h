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

/* frank-war2 engine front end: the command buttons and the PSX command pop-up,
 * target and placement modes. */
#ifndef W2_PANEL_H
#define W2_PANEL_H

#include "state.h"
#include "ui.h"

/* the era's icons; 0 or -1 */
int w2_panel_load(unsigned grh_base);
/* the selection changed: special card, modes and pop-up off */
void w2_panel_reset(void);
/* a new game: everything off, nothing sent */
void w2_panel_clear(void);
/* Square: the pop-up for u */
void w2_panel_popup(w2_unit *u);
int w2_panel_popup_open(void);
int w2_panel_targeting(void);
int w2_panel_placing(void);
/* one frame of input for the pop-up and the modes; 1 if it took the input */
int w2_panel_frame(const w2_ui_input *in, w2_unit *const *sel, int n, int vx, int vy);
void w2_panel_tick(void); /* once a video frame: the highlight's growth */
void w2_panel_draw(w2_unit *const *sel, int n, int vx, int vy, int mx, int my);
void w2_panel_draw_map(w2_unit *const *sel, int n, int vx, int vy); /* the placement box */

#endif
