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

/* frank-war2 engine: the frames of a game. */
#ifndef W2_PLAY_H
#define W2_PLAY_H

#include <stdint.h>

/* ticks 0 and 1 with the forced minimap between. The caller then installs
 * its packet handling and processes the first packet turn itself (step 6). */
void w2_play_start(void);

/* one video frame of the main loop: 1 if it ran a game step (a packet turn and a tick) */
int w2_play_frame(void);

#endif
