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

/* frank-war2 engine: the headless host's game (host.c), for front ends that run it. */
#ifndef W2_HOST_H
#define W2_HOST_H

#include <stddef.h>

int w2_host_setup(void);   /* opens the data, sets up a test game (W2_GAME_*), ticks 0 and 1; 0 or an exit code */
int w2_host_open(void);    /* opens the data only (once); 0 or an exit code */
void w2_host_close(void);  /* closes the data files */
int w2_host_language(int code); /* reopens the data with that language's strings and speech */
/* a game for a human local player: a campaign map, or a custom map with race (0, 1, 2 = the
 * map's) and resources (0 = the map's, 1..3 low, medium, high); 0 or an exit code */
int w2_host_game(int campaign, unsigned map, int race, int res);
/* the next custom game's other options: opponents (0 = the map's), one peasant, the
 * tileset (-1 = the map's); they stay until changed */
void w2_host_custom(int opponents, int one_peasant, int era);
int w2_host_result(void);  /* 1 won, -1 lost, 0 not over */
unsigned w2_host_map(void); /* the game's map (an archive id) */
int w2_host_demo(unsigned map); /* an attract-mode game; 0 or an exit code */
int w2_host_demo_over(void);      /* the game's own demo limit came */
/* the host's play state for a saved game (its size; written when out has room), and
 * its restore after the engine's data has been restored; 0 or -1 */
size_t w2_host_state(void *out, size_t max);
int w2_host_restore(const void *in, size_t len);
int w2_host_running(void); /* not over and under the tick limit */
void w2_host_finish(void); /* writes the trace's end */
/* queue a packet of the local slot for the next packet turns */
void w2_host_send(int type, const unsigned char *data, int len);

/* the sound events (engine/include/sound.h), passed on when set */
extern void (*w2_host_sound)(int event, void *u, int a, int b, int c);
/* the interface's side of auto-build and auto-upgrade and of the cheats,
 * passed on when set */
enum { W2_AUTO_POLL, W2_AUTO_UPGRADE, W2_AUTO_UPGRADE_DONE, W2_AUTO_TRAIN_DONE, W2_AUTO_CONVERT, W2_AUTO_MARK,
       W2_AUTO_COST, W2_AUTO_CHEAT };
extern void (*w2_host_auto)(int event, void *b, int x, int y);

#endif
