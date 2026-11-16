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

/* frank-war2 engine front end: the screens around a game. */
#ifndef W2_FLOW_H
#define W2_FLOW_H

#include "ui.h"

#include <stddef.h>
#include <stdint.h>

/* one video frame: input in, the picture in w2_screen out; 0 when the player quits */
int w2_flow_frame(const w2_ui_input *in);
/* the song asked for; the serial changes with every new song */
void w2_flow_song(int *serial, int *when, int *race);
/* the view origin while a game runs (for the sound placement) */
void w2_flow_view(int *vx, int *vy);
/* a clock in microseconds (the platform's, optional) and the last game frame's simulation,
 * map and interface times */
extern uint32_t (*w2_clock_us)(void);
extern uint32_t w2_flow_us[3];
/* the running game into a file, and back (then the game runs); 0 or -1 */
int w2_flow_save(const char *path, const char *title);
int w2_flow_load(const char *path);
size_t w2_flow_save_size(void);      /* the bytes a save would take now */
int w2_flow_check(const char *path); /* 0: a game this build can load */

#endif
