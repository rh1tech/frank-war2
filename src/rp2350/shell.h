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

/*
 * the firmware's own screens: welcome, errors, settings.
 */
#ifndef CASTLE_SHELL_H
#define CASTLE_SHELL_H

#include <stdbool.h>
#include <stdint.h>

/* True while a shell screen is shown instead of the game. */
extern bool shell_active;

void shell_welcome(void);
/* An error screen: `title` in a red bar, `hint` in the footer. */
void shell_error(const char *title, const char *hint);
/* Back to the game's picture (from the next vblank). */
void shell_release(void);
/* The game's first drawing: the welcome goes, black until its first frame. */
void shell_handover(void);

/* Lines into the panel's log (and the UART). */
void shell_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void shell_highlight(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void shell_errorf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void shell_dim(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* One frame: the drips move and whatever was drawn is shown, at vblank. */
void shell_tick(void);
/* Milliseconds since the welcome screen was drawn. */
uint32_t shell_shown_ms(void);

/* ---- the settings (settings.c, ui_gfx.c) ---- */

/* The 640x240 hires screen being drawn (not the one shown). */
uint16_t *shell_hires(void);
/* Show what was drawn, at the next vblank. */
void shell_show(void);

#endif
