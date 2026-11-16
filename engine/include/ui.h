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

/* frank-war2 engine front end: the keyboard-and-mouse interface. */
#ifndef W2_UI_H
#define W2_UI_H

#include <stdint.h>
#include "render.h"

extern w2_group w2_ui_cursor, w2_ui_font, w2_ui_bar, w2_ui_font16; /* loaded with the view (view.c) */

/* the packet sender (the host's queue) */
extern void (*w2_ui_send)(int type, const uint8_t *data, int len);

typedef struct w2_ui_input {
    int mx, my;            /* the mouse, in screen pixels */
    int left_down, left_up, right_down;
    int shift, ctrl;
    int scroll_x, scroll_y; /* arrow keys: −1, 0, +1 */
    int key;                /* a letter key, 27 for Escape, else 0 */
} w2_ui_input;

/* one frame of input; moves the view */
void w2_ui_frame(const w2_ui_input *in, int *vx, int *vy);
/* the interface over the map: selection marks, drag box, status bar, cursor */
void w2_ui_draw(int vx, int vy, int mx, int my);
struct w2_unit;
/* the unit whose selection box holds screen point (x, y), or NULL */
struct w2_unit *w2_ui_unit_at(int x, int y, int vx, int vy);
/* the map target at cell (cx, cy) */
struct w2_unit *w2_ui_map_target(int cx, int cy);
/* flash a unit's box after an order on it */
void w2_ui_flash(struct w2_unit *u);
/* the target marker at a simulation pixel */
void w2_ui_marker(int px, int py);
int w2_text(int x, int y, const char *s, int palette); /* returns the pen's x */
int w2_text_in(const w2_group *g, int x, int y, const char *s, int palette);
int w2_text_width(const w2_group *g, const char *s, int n); /* of the first n characters */
void w2_ui_reset(void);
struct w2_unit *w2_ui_first(void); /* the first selected unit, or NULL */
extern int w2_ui_no_cursor;        /* no cursor drawn (the attract demo) */ /* a new game: no selection, no modes */
#define W2_KEY_ENTER 13
#define W2_KEY_ESC 27
#define W2_KEY_MENU 0x10A /* F10 */
#define W2_KEY_F1 0x101    /* F1..F3: 0x101..0x103 */
#define W2_KEY_HOME 0x120

#endif
