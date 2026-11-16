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

/* frank-war2 engine front end: the PSX dialogs. */
#ifndef W2_MENUS_H
#define W2_MENUS_H

#include "render.h"
#include "ui.h"

/* dialog numbers */
#define W2_DLG_PAUSE 12
#define W2_DLG_SAVE 13
#define W2_DLG_LOAD 14
#define W2_DLG_OPTIONS 16
#define W2_DLG_SETTINGS 17
#define W2_DLG_SPEED 18
#define W2_DLG_AUDIO 19
#define W2_DLG_END 20
#define W2_DLG_END_CUSTOM 21
#define W2_DLG_TIPS 23
#define W2_DLG_AUTO 27 /* auto-build: the game keeps running */
/* the front end's */
#define W2_DLG_FRONT_MAIN 0
#define W2_DLG_FRONT_NEW 1
#define W2_DLG_FRONT_CAMPAIGN 2
#define W2_DLG_FRONT_CUSTOM 4
#define W2_DLG_FRONT_CUSTOM_SETTINGS 5
#define W2_DLG_FRONT_SELECT 6
#define W2_DLG_FRONT_OPTIONS 15
#define W2_DLG_FRONT_TIPS 22
/* what a frame of a dialog asks of the game */
#define W2_DLG_NONE 0      /* no dialog open */
#define W2_DLG_STAY 1      /* it stays open */
#define W2_DLG_RESUME 2    /* back to the game */
#define W2_DLG_RESTART 3   /* restart the mission */
#define W2_DLG_SURRENDER 4 /* the defeat */
#define W2_DLG_QUIT 5      /* to the main menu */
#define W2_DLG_JUMP 6      /* a level password's mission */
#define W2_DLG_PAUSE_OVER 7 /* the pause menu over dialog 27 */
#define W2_DLG_CAMPAIGN 8   /* the front end: a new campaign (w2_dialog_jump_map, _race) */
#define W2_DLG_CUSTOM_GAME 9 /* the front end: Start Game (w2_front) */
#define W2_DLG_CREDITS 10
#define W2_DLG_LOAD_GAME 11 /* a saved game to restore: w2_dialog_load_path */
#define W2_DLG_FILM 12      /* a film password: w2_dialog_film */
extern int w2_dialog_film;
extern char w2_dialog_load_path[256];
extern int w2_dialog_jump_map, w2_dialog_jump_race; /* W2_DLG_JUMP: the level password's mission */
extern int w2_dialog_cheated; /* the local player sent a cheat word this game */
const char *w2_dialog_password(int mission); /* a campaign mission index's password */

/* the custom game's choices, 0 = map default; map: 0..95 (MAINDAT 1281 + map), -1 none */
typedef struct w2_front_choice {
    int map, race, resources, units, opponents, terrain;
} w2_front_choice;
extern w2_front_choice w2_front;
void w2_dialog_front_open(void); /* the main menu */

extern int w2_dialog_custom;  /* a custom game: its end menu has no Restart */
extern int w2_dialog_mission; /* the campaign mission index, -1 in a custom game */
/* the settings */
extern int w2_set_cursor_speed, w2_set_game_speed, w2_set_music, w2_set_sfx;
extern int w2_set_speech, w2_set_ack, w2_set_building;

int w2_dialog_load(const w2_group *tiles, const w2_group *font8, const w2_group *font16);
void w2_dialog_open(int id);
int w2_dialog_open_now(void);
void w2_dialog_close(void);
int w2_dialog_running(void); /* dialog 27 is open: the game runs under it */
int w2_dialog_at_main(void); /* the main menu itself, nothing over it */
/* dialog 27's list (lines, the selected one) and "On Hold" */
void w2_dialog_list(const char (*lines)[32], int n, int sel, int hold);
int w2_dialog_list_row(int x, int y); /* the list row under the pointer, or -1 */
int w2_dialog_frame(const w2_ui_input *in);
void w2_dialog_draw(void); /* over the picture: the darkening and the dialog */

#endif
