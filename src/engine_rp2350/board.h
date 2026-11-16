/*
 * frank-war2 — the engine on the board: the glue between engine/ui and the
 * FRANK M2's video, audio, input, files and memory.
 *
 * SPDX-License-Identifier: AGPL-3.0-or-later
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
void Video_SetOverlay(const uint16_t *fb, int width);
void Video_PsramPace(void);
void Video_HoldBlack(bool on);

/* audio.c */
void board_audio_init(void);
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
