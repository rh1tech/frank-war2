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

/*
 * the engine on the board: video. The engine draws into
 * w2_screen (320 x 240 BGR555, SRAM); at each frame's end it is copied into
 * the scan frame during the vertical blank, and the HDMI line callback
 * sends each of its rows twice (640 x 480). The firmware's own screens
 * (src/rp2350/shell.c) are copied in instead while they are shown.
 */
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "frank/platform.h"
#include "psx_video.h"

#include "board.h"
#include "render.h"

static uint16_t scan[W2_SCREEN_H][W2_SCREEN_W] __attribute__((aligned(4)));
static uint16_t black[PSXV_OUT_W] __attribute__((aligned(4)));
static volatile bool overlay_on, held_black;
volatile uint32_t board_vsyncs, board_lines;

static void __not_in_flash_func(on_vsync)(void) { board_vsyncs++; }

static void __not_in_flash_func(on_line)(uint32_t out_line, psxv_line_t *line) {
    board_lines++;
    if (held_black) {
        line->pixels = black, line->mode = PSXV_LINE_NATIVE;
        return;
    }
    line->pixels = scan[(out_line >> 1) % W2_SCREEN_H];
    line->mode = PSXV_LINE_DOUBLE;
}

/* "~C video~": the HDMI driver's counters (a dropout on the sink shows as a resync) */
static void cmd_video(const char *args) {
    (void)args;
    extern volatile uint32_t psxv_late, psxv_fifo_low, psxv_resyncs;
    printf("video: hstx %dx%d, frame %lu, late IRQs %lu, FIFO found empty %lu, resyncs %lu\n", psxv_out_w(), psxv_out_h(),
           (unsigned long)psxv_frame_count, (unsigned long)psxv_late, (unsigned long)psxv_fifo_low,
           (unsigned long)psxv_resyncs);
}

void board_video_init(void) {
    psxv_set_line_callback(on_line);
    psxv_set_vsync_callback(on_vsync);
    frank_console_add("video", cmd_video, "the HDMI counters: frames, late line IRQs, empty FIFO, resyncs");
}

static void wait_vsync(void) {
    uint32_t v = board_vsyncs;
    absolute_time_t end = make_timeout_time_ms(40);
    while (board_vsyncs == v && !time_reached(end)) tight_loop_contents();
}

void board_present(void) {
    if (overlay_on) return;
    wait_vsync();
    memcpy(scan, w2_screen, sizeof scan);
}

/* src/rp2350/shell.c's screens: `fb` is 320 x 240, NULL: the game again */
void Video_SetOverlay(const uint16_t *fb) {
    if (!fb) {
        overlay_on = false;
        return;
    }
    wait_vsync();
    memcpy(scan, fb, sizeof scan);
    overlay_on = true;
}

void Video_HoldBlack(bool on) { held_black = on; }

int board_scan_nonzero(void) {
    int n = 0;
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) n += scan[y][x] != 0;
    return n;
}
