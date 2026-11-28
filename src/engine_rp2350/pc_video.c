/*
 * FRANK War2 — Warcraft II for the FRANK boards (RP2350)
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
 * the PC interface on the board: video (after frank-diablo's dx_video.c).
 * The game draws the 640 x 480 8-bit frame (pc_frame) in SRAM, and core 1
 * scans that same frame out, each row through the palette into a BGR555
 * line. The frame persists between frames: the panels are drawn again only
 * when they change, and the map view is drawn in bands behind the beam
 * (engine/pc/view.c), so nothing is seen half drawn. The cursor is laid over
 * at scan-out, so it never costs a redraw. Palette changes take effect at
 * the vertical blank.
 */
#include <stdlib.h>
#include <string.h>

#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "psx_video.h"

#include "pc.h"
#include "pc_board.h"

#define NSLOT 4 /* line buffers: the DMA reads a slot up to two lines after the callback */
#define CURSOR_MAX 40

static uint16_t pal[2][256] __attribute__((aligned(4)));
static uint32_t line_buf[NSLOT][PC_W / 2];
static volatile int pal_front, pal_pending = -1;
volatile uint32_t board_vsyncs, board_lines;
static uint32_t palette_seen = ~0u;

static volatile uint32_t beam;     /* the row being sent */
static volatile uint32_t beam_at; /* when the scan reached the view's last row (464) */

/* the firmware's own screens (src/rp2350/shell.c), BGR555, shown instead */
static const uint16_t *volatile overlay;
static volatile int overlay_w;
static volatile bool held_black;
static uint16_t black[PC_W] __attribute__((aligned(4)));

/* the cursor: 8-bit pixels and an opaque mask, two slots in turn */
typedef struct {
    uint8_t px[CURSOR_MAX * CURSOR_MAX], mask[CURSOR_MAX * CURSOR_MAX];
    int16_t x, y;
    uint8_t w, h;
} cursor_t;
static cursor_t cursors[2];
static cursor_t *volatile cursor;
static int cursor_next, cursor_shape = -2;
static uint16_t cursor_pal[256]; /* the cursors' own colours: shown whatever the screen's palette */

static void __not_in_flash_func(on_vsync)(void) {
    if (pal_pending >= 0) pal_front = pal_pending, pal_pending = -1;
    board_vsyncs++;
}

static void __not_in_flash_func(on_line)(uint32_t out_line, psxv_line_t *line) {
    board_lines++;
    if (held_black) {
        line->pixels = black, line->mode = PSXV_LINE_NATIVE;
        return;
    }
    const uint16_t *o = overlay;
    if (o) {
        int w = overlay_w; /* 320 or 640 pixels by 240 rows: each row shown twice */
        line->pixels = o + (out_line >> 1) * (uint32_t)w;
        line->mode = w == PC_W ? PSXV_LINE_NATIVE : PSXV_LINE_DOUBLE;
        return;
    }
    uint32_t *dst = line_buf[out_line & (NSLOT - 1)];
    const uint32_t *src = (const uint32_t *)&pc_frame[out_line][0];
    beam = out_line;
    if (out_line == PC_VIEW_Y + PC_VIEW_H) beam_at = time_us_32();
    const uint16_t *p = pal[pal_front];
    for (int i = 0; i < PC_W / 4; i++) {
        uint32_t s = src[i];
        dst[2 * i] = p[s & 0xff] | (uint32_t)p[(s >> 8) & 0xff] << 16;
        dst[2 * i + 1] = p[(s >> 16) & 0xff] | (uint32_t)p[s >> 24] << 16;
    }
    const cursor_t *c = cursor;
    if (c && out_line - (uint32_t)c->y < c->h) {
        uint32_t row = out_line - (uint32_t)c->y;
        const uint8_t *px = c->px + row * c->w, *m = c->mask + row * c->w;
        uint16_t *d16 = (uint16_t *)dst;
        for (int i = 0; i < c->w; i++) {
            int x = c->x + i;
            if ((unsigned)x < PC_W && m[i]) d16[x] = cursor_pal[px[i]];
        }
    }
    line->pixels = (const uint16_t *)dst;
    line->mode = PSXV_LINE_NATIVE;
}

void board_video_init(void) {
    psxv_set_line_callback(on_line);
    psxv_set_vsync_callback(on_vsync);
}

void board_palette_update(void) {
    if (palette_seen == pc_palette_serial) return;
    while (pal_pending >= 0) tight_loop_contents();
    int n = pal_front ^ 1;
    for (int i = 0; i < 256; i++)
        pal[n][i] = (uint16_t)((pc_palette[i][2] >> 3) << 10 | (pc_palette[i][1] >> 3) << 5 | pc_palette[i][0] >> 3);
    __dmb();
    pal_pending = n;
    palette_seen = pc_palette_serial;
}

/* the cursor: `shape` from the game's art, its hot spot at (x, y) */
void board_cursor(int shape, int x, int y) {
    if (shape < 0) {
        cursor = NULL, cursor_shape = shape;
        return;
    }
    int w, h, hx, hy;
    const uint8_t *bits = pc_cursor_bits(shape, &w, &h, &hx, &hy);
    if (!bits) {
        cursor = NULL;
        return;
    }
    w = w > CURSOR_MAX ? CURSOR_MAX : w, h = h > CURSOR_MAX ? CURSOR_MAX : h;
    cursor_t *c = cursor;
    if (!cursor_pal[255]) {
        const uint8_t *rgb = pc_cursor_rgb();
        for (int i = 0; i < 256; i++)
            cursor_pal[i] = (uint16_t)((rgb[3 * i + 2] >> 3) << 10 | (rgb[3 * i + 1] >> 3) << 5 | rgb[3 * i] >> 3);
        cursor_pal[255] |= 0x8000; /* made (bit 15 is not shown) */
    }
    if (shape != cursor_shape || !c) {
        c = &cursors[cursor_next];
        for (int r = 0; r < h; r++)
            for (int q = 0; q < w; q++) {
                uint8_t v = bits[r * w + q];
                c->px[r * w + q] = v, c->mask[r * w + q] = v != 0;
            }
        c->w = (uint8_t)w, c->h = (uint8_t)h;
        cursor_next ^= 1, cursor_shape = shape;
    }
    c->x = (int16_t)(x - hx), c->y = (int16_t)(y - hy);
    __dmb();
    cursor = c;
}

/* the finished frame: its palette from the next vertical blank */
void board_present(void) { board_palette_update(); }

/* the row the scan-out is sending: 0..479 (it stays 479 through the vertical blank) */
uint32_t board_beam(void) { return beam; }

/* a moment just after the scan passed the view's last row: from there the view, drawn top to
 * bottom, stays ahead of the scan (2.4 ms to its first rows); later in the blank it may not */
void board_wait_below_view(void) {
    for (;;) {
        uint32_t b = beam, since = time_us_32() - beam_at;
        if (b >= PC_VIEW_Y + PC_VIEW_H && since < 800) return;
        tight_loop_contents();
    }
}

void board_wait_vsync(void) {
    uint32_t v = board_vsyncs;
    absolute_time_t end = make_timeout_time_ms(40);
    while (board_vsyncs == v && !time_reached(end)) tight_loop_contents();
}

/* src/rp2350/shell.c's screens: `fb` is width x 240 (320 or 640) BGR555, NULL: the game again */
void Video_SetOverlay(const uint16_t *fb, int width) {
    overlay_w = width;
    __dmb();
    overlay = fb;
}

void Video_PsramPace(void) {}
void Video_HoldBlack(bool on) { held_black = on; }
