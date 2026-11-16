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

/* frank-war2 engine front end: the PSX status bar, info box and map messages
 *. */
#ifndef W2_HUD_H
#define W2_HUD_H

#include "state.h"

int w2_hud_load(void);        /* the status strings; 0 or -1 */
void w2_hud_reload(void);     /* after a language change */
void w2_hud_reset(void);      /* a new game */
const char *w2_hud_string(int k); /* STRAMER 4001 string k ("" if none) */
const char *w2_hud_table_string(unsigned id, int k);
const char *w2_hud_type_name(int type); /* a unit type's name */
void w2_hud_say(int k);       /* a message (status string k), -1 clears */
void w2_hud_say_select_target(void);
void w2_hud_info_toggle(void); /* Triangle */
void w2_hud_info_off(void);
void w2_hud_draw(w2_unit *const *sel, int n, int vx, int vy);
void w2_panel_icon(int icon, int x, int y, int w, int h); /* panel.c: a portrait icon, scaled */

#endif
