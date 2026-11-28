/*
 * FRANK War2 — Warcraft II for the FRANK boards (RP2350)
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

/* frank-war2 PC interface: the in-game interface's state, shared by game.c
 * (input and commands) and hud.c (the panels, minimap and messages). */
#ifndef W2_PCGAME_H
#define W2_PCGAME_H

#include "pc.h"
#include "cards.h"
#include "footprint.h"
#include "state.h"

#define PC_SELECT_MAX 9

/* the screen's places */
#define PC_MENU_X 24
#define PC_MENU_Y 2
#define PC_MENU_W 128
#define PC_MENU_H 20
#define PC_MINI_X 24
#define PC_MINI_Y 26
#define PC_MINI 128
#define PC_INFO_Y 160
#define PC_BUTTONS_Y 336
#define PC_ICON_W 46
#define PC_ICON_H 38
#define PC_BUTTON_X(k) (9 + 56 * ((k) % 3))
#define PC_BUTTON_Y(k) (340 + 47 * ((k) / 3))

enum { PC_MODE_NONE, PC_MODE_TARGET, PC_MODE_PLACE };

typedef struct pc_ui {
    w2_unit *sel[PC_SELECT_MAX];
    int nsel;
    int vx, vy;              /* the view's top left, simulation pixels */
    int mode, mode_order, mode_type, special;
    int place_x, place_y, place_code; /* the placement box's cell and check */
    uint8_t place_cells[W2_BLDG_MAX][W2_BLDG_MAX];
    int drag, drag_x, drag_y; /* a drag on the map from simulation pixel (drag_x, drag_y) */
    int mini_drag;            /* the left button held on the minimap */
    int mx, my;               /* the mouse */
    int hover;                /* the button under the mouse, or -1 */
    int pressed;              /* the button held down, or -1 */
    int scroll_dx, scroll_dy; /* this frame's edge scroll */
    const w2_button *shown[W2_CARD_LOCATIONS];
    int race;                 /* the local player's: 0 human, 1 orc */
    int dirty;                /* the panels need drawing */
} pc_ui;

extern pc_ui pc_g;

/* strings: DOS STRDAT 1 index k, or the PlayStation's index (the same up to 390, then 3 more) */
const char *pc_str(int k);
const char *pc_str_psx(int k);
int pc_strings_load(void);

/* hud.c */
int pc_hud_load(int race, int era);
void pc_hud_draw(void); /* the parts above the view and below it; the side panel is drawn with the view's bands */
void pc_say(const char *text); /* a message over the map */
void pc_hud_messages_clear(void);
void pc_minimap_reset(void); /* the minimap's terrain made whole (a new game) */
int pc_minimap_cell(int x, int y, int *cx, int *cy); /* the cell under screen point (x, y); 0 or -1 */
int pc_cursor_shape(void);
int pc_unit_icon(int type);
const char *pc_unit_name(int type);
/* an icon in a button frame at (x, y); pressed: drawn one pixel down and right */
void pc_icon(int icon, int x, int y, int pressed);
/* a button label without its hotkey and codes */
void pc_button_text(int psx_string, char *out, int size);

/* game.c */
int pc_mine(const w2_unit *u);
int pc_seen(const w2_unit *u);

#endif
