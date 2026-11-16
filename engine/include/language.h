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

/* frank-war2 engine front end: the PSX language select. */
#ifndef W2_LANGUAGE_H
#define W2_LANGUAGE_H

#include "ui.h"

void w2_lang_start(void);
int w2_lang_frame(const w2_ui_input *in); /* 0 when chosen */
int w2_lang_chosen(void);                 /* 0 English, 1 German, 2 French, 3 Spanish, 4 Italian */

#endif
