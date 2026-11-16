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

/* frank-war2 engine front end: the PSX films. */
#ifndef W2_FILM_H
#define W2_FILM_H

#include "ui.h"

int w2_film_start(unsigned id);           /* 0, or -1 when the film is not on hand */
int w2_film_frame(const w2_ui_input *in); /* one video frame; 0 when it has ended */
int w2_film_stopped(void);                /* it was stopped (Cross or Start) */

#endif
