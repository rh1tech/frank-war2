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

/* frank-war2 engine front end: the PSX mission start: the travel map and the briefing desk
 *. */
#ifndef W2_BRIEF_H
#define W2_BRIEF_H

#include "ui.h"

void w2_brief_start(int mission); /* mission index 0..51 */
void w2_brief_finale(int race, int portal);
void w2_brief_credits(void);
int w2_brief_frame(const w2_ui_input *in); /* one frame; 0 when the mission should start */
int w2_brief_desk(void);                   /* past the travel map (no music: the speech) */
int w2_brief_music(void);                  /* the travel map: the act theme plays */

#endif
