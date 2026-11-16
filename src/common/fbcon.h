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
 * minimal text console on a BGR555 framebuffer.
 */
#ifndef FBCON_H
#define FBCON_H

#include <stdint.h>

/* PS1 VRAM pixel: 0bBBBBBGGGGGRRRRR */
#define BGR555(r, g, b) ((uint16_t)((((b) >> 3) << 10) | (((g) >> 3) << 5) | ((r) >> 3)))

typedef struct {
    uint16_t *pixels;
    int width, height, stride; /* stride in pixels */
    int col, row;              /* cursor, in 6x8 cells */
    uint16_t fg, bg;
} fbcon_t;

void fbcon_init(fbcon_t *c, uint16_t *pixels, int width, int height, int stride);
void fbcon_clear(fbcon_t *c);
void fbcon_fill_rect(fbcon_t *c, int x, int y, int w, int h, uint16_t color);
void fbcon_putc(fbcon_t *c, char ch);
void fbcon_puts(fbcon_t *c, const char *s);
void fbcon_printf(fbcon_t *c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void fbcon_goto(fbcon_t *c, int col, int row);

#endif
