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
 * the engine on the board: the glue between engine/ui and the
 * FRANK board's video, audio, input, files and memory.
 */
#ifndef W2_BOARD_H
#define W2_BOARD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui.h"

/* video.c */
void board_video_init(void);
void board_present(void); /* w2_screen to the scan frame, at the next vsync */
extern volatile uint32_t board_vsyncs;
/* src/rp2350/shell.c's side of the video */
void Video_SetOverlay(const uint16_t *fb); /* a 320 x 240 BGR555 screen, NULL: the game */
void Video_HoldBlack(bool on);

/* audio.c */
void board_audio_init(void);
void board_audio_set(bool hdmi, int volume, bool effects, bool music);
bool board_audio_has_analog(void); /* the board's DAC (or codec) plays */
bool board_audio_dvi_check(void);   /* the input poll: after DEL at power-on (DVI), the sound to the DAC */
void board_audio_fill(void); /* the game thread: tops the output ring up */

/* input.c */
void board_input(w2_ui_input *in); /* one frame of keyboard and mouse */
void board_input_script(const char *script); /* "~C in ...~": scripted input (W2_FRONT_INPUT's form) */

/* heap.c */
void *w2b_malloc(size_t n);
void *w2b_calloc(size_t n, size_t size);
void *w2b_realloc(void *p, size_t n);
void w2b_free(void *p);

/* music.c: the song mixed over the effects (both channels) */
void board_music_mix(int16_t *left, int16_t *right, int n);

#endif
