/*
 * FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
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

/* frank-war2 PC interface: the menus' parts (menus.c) and the front end's screens (flow.c). */
#ifndef W2_PCMENU_H
#define W2_PCMENU_H

#include "pc.h"

enum { PCM_SMALL, PCM_MENU, PCM_MEDIUM, PCM_WIDE, PCM_LARGE, PCM_SIZES }; /* 80, 128, 106, 164, 224 wide */
enum { PCM_DLG_TALL, PCM_DLG_SQUARE, PCM_DLG_WIDE, PCM_DLG_LOW, PCM_DLG_BIG }; /* 256x288, 288x256, 384x256, 288x128, 352x352 */

int pcm_load(void);
void pcm_style(int race); /* the buttons' race */
int pcm_cursor_race(void); /* the gauntlet (0) or the claw (1) */
/* one frame of a screen: the id of the part used this frame, or -1; then pcm_draw draws it when it
 * changed (into a back buffer, then copied to the screen) */
int pcm_frame(const pc_input *in, void (*screen)(void));
void pcm_draw(void (*screen)(void));
void pcm_refresh(void);  /* drawn again even if unchanged */
void pcm_forget(void);   /* the kept pictures let go (before a game) */
void pcm_under(void (*draw)(void)); /* what is drawn under the screen (the game under a dialog), NULL: nothing */
int pcm_drawing(void);   /* the draw pass (draw only then) */
void pcm_note(uint32_t v); /* a value the picture depends on */

int pcm_button(int id, int x, int y, int size, const char *label, int enabled); /* 1 when used */
int pcm_check(int id, int x, int y, const char *label, int *value);
int pcm_slider(int id, int x, int y, int *value, int max);
int pcm_choice(int id, int x, int y, int w, const char *text, int *value, int n);
void pcm_text(int font, int x, int y, const char *s, int ink, int align); /* align: 0 left, 1 centred, -1 right */
void pcm_label(int font, int x, int y, const char *label, int ink, int light);
int pcm_label_width(int font, const char *label);
int pcm_wrapped(int font, int x, int y, int w, const char *s, int ink, int skip, int max_lines);
void pcm_picture(int file, unsigned k, int pal_file, unsigned pal);
void pcm_fade(int level); /* the last picture's palette at level/256 (0 black, 256 as it is) */
void pcm_dialog(int kind, int cx, int cy);

/* the settings window (settings.c): opened centred on x, drawn by its screen function */
void pc_settings_open(int cx);
void pc_settings_screen(void);
int pc_settings_closed(void);

/* strings of the PC files: table t of STRDAT (or SNDDAT when sdat), string k; "" when absent */
const char *pcm_string(int sdat, unsigned t, int k);

#endif
