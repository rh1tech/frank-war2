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

/*
 * the desktop editions (macOS, Windows): what both apps share. The window
 * (scaled, fullscreen), the game's 60 Hz clock on any display, the folder the
 * game's files and saves live in, and the import of the player's disc images.
 */
#ifndef W2_DESK_H
#define W2_DESK_H

#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>

#define DESK_FPS 60

typedef enum { DESK_PSX, DESK_PC } desk_edition;

/* the window, sized to the largest whole multiple of w x h that fits the
 * screen; the picture is w x h, scaled with its aspect kept */
bool desk_open(const char *title, int w, int h);
void desk_close(void);
SDL_Window *desk_window(void);
SDL_Renderer *desk_renderer(void);
/* the picture's size (the import screen is 640 x 480 whatever the game's) */
void desk_set_size(int w, int h);
/* one picture: `pixels` w x h in `format`, `pitch` bytes a row */
void desk_present(const void *pixels, int pitch, Uint32 format);

void desk_toggle_fullscreen(void);
/* true while the import screen is up (the Mac's File > Import Disc Image...) */
bool desk_importing(void);
/* the platform's menus: the Mac's menu bar, Windows' About in the window menu */
void desk_platform_menu(void);

/* the events a frame's game step sees. Returns false on quit. The desktop's
 * own keys (fullscreen: Cmd+F, Cmd+Enter, Alt+Enter, F11) are taken here;
 * every other event goes to `on_event`. */
bool desk_events(void (*on_event)(const SDL_Event *e, void *user), void *user);
/* game steps due since the last call, at DESK_FPS: 0..4 (a long stall drops the rest) */
int desk_steps(void);
uint32_t desk_clock_us(void);

/* the folder of the game's files and saves (with a trailing separator), and
 * a path in it */
const char *desk_home(void);
const char *desk_path(char *out, size_t n, const char *rel);
/* W2_DATA, W2_DOS, W2_MUSIC, W2_SAVES, W2_CONFIG for the engine */
void desk_setenv(desk_edition ed);

/* the files an edition needs: true when it can start */
bool desk_have_files(desk_edition ed);
/* the import screen until the files are there (a disc image dropped on the
 * window); false: the player closed it */
bool desk_import_screen(desk_edition ed);
/* a disc image to import first (a command-line argument) */
void desk_import_file(const char *path);

/* text on a 640 x 480 RGB picture, the firmware's 6x8 font at `scale` */
void desk_text(uint8_t *rgb, int x, int y, int scale, const char *s, uint32_t colour);
int desk_text_width(const char *s, int scale);

#endif
