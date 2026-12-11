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

/* the PC interface on the board: the glue between engine/pc and the FRANK board's video, input and
 * audio. */
#ifndef W2_PC_BOARD_H
#define W2_PC_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "pc.h"

/* pc_video.c */
void board_video_init(void);  /* before psxv_start: the line and vsync callbacks */
void board_present(void);     /* the frame done: its palette shown from the next vertical blank */
void board_wait_below_view(void); /* until just after the scan has passed the view */
void board_palette_update(void); /* a changed palette shown from the next vertical blank */
void board_wait_vsync(void);
void board_cursor(int shape, int x, int y); /* the cursor laid over at scan-out (-1: none) */
extern volatile uint32_t board_vsyncs, board_lines;
void Video_HoldBlack(bool on);

/* pc_input.c */
void board_pc_input(pc_input *in);
void board_mouse_speed(int speed); /* 1..10 */
void board_input_script(const char *script);

/* audio.c */
void board_audio_init(void);
bool board_audio_has_analog(void); /* the board's DAC (or codec) plays */
bool board_audio_dvi_check(void);   /* the input poll: after DEL at power-on (DVI), the sound to the DAC */
void board_audio_fill(void);
void board_audio_set(bool hdmi, int volume, bool effects, bool music);

/* music.c */
void board_music_mix(int16_t *left, int16_t *right, int n);

#endif
