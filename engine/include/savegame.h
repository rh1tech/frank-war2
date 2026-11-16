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

/* frank-war2 engine front end: a game's state as a file. */
#ifndef W2_SAVEGAME_H
#define W2_SAVEGAME_H

#include <stddef.h>

/* the title, the engine's data, the host's play state and the interface's `ui` bytes into `path`;
 * 0 or -1 */
int w2_save_write(const char *path, const char *title, const void *ui, size_t ui_len);
size_t w2_save_size(const void *ui, size_t ui_len); /* the bytes w2_save_write would write; 0: unsupported */
int w2_save_title(const char *path, char title[33]); /* 0, or -1: no such file */
int w2_save_check(const char *path, size_t ui_len); /* 0: a game this build can read */
/* the same back; the interface's bytes into ui (ui_len must match); 0, or -1 (nothing changed) */
int w2_save_read(const char *path, void *ui, size_t ui_len);
int w2_save_supported(void);

#endif
