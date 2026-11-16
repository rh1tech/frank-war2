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

/* frank-war2 engine: the music streams of REDDAT.
 *
 * w2_music_follow and w2_music_pump read the archive (the thread that reads
 * the other archives); w2_music_mix only takes decoded samples, so a front
 * may call it from its audio thread with the other two under its lock. */
#ifndef W2_MUSIC_H
#define W2_MUSIC_H

#include <stdint.h>

int w2_music_have(void);  /* REDDAT is open */
void w2_music_follow(void); /* the song the flow asks for (w2_flow_song) */
void w2_music_pump(void);   /* decode ahead */
/* add the music to n output samples at `rate` (right NULL: one mono channel) */
void w2_music_mix(int16_t *left, int16_t *right, int n, int rate);

#endif
