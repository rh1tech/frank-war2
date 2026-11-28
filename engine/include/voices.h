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

/* frank-war2 engine front end: sound effects and voices. */
#ifndef W2_VOICES_H
#define W2_VOICES_H

#include <stdint.h>

struct w2_unit;
struct w2_missile;

/* the simulation's sound events (hooks.h), as the host passes them on: each the hook's own
 * letter code */
#define W2_SND_ATTACK 'A'
#define W2_SND_HARVEST 'H'
#define W2_SND_ANIM 'O'
#define W2_SND_TOWER 'T'
#define W2_SND_EXPLODE 'X'
#define W2_SND_MISSILE 'M'
#define W2_SND_MAN_KILLED 'K'
#define W2_SND_BUILDING_KILLED 'B'
#define W2_SND_CAPTURE 'C'
#define W2_SND_RESCUE 'R'
#define W2_SND_DOCK 'D'
#define W2_SND_SPELL 'S'
#define W2_SND_SPELL_AT 's'
#define W2_SND_BUILD 'U'
#define W2_SND_BUILD_DONE 'u'
#define W2_SND_TRAINED 'N'
#define W2_SND_ACK 'Y'
#define W2_SND_HIT '!'

/* the bank for the local race; 0 or -1 */
int w2_sound_load(int race);
int w2_sound_load_front(void);                      /* bank 1554 */
/* the bank for the local race, its samples from `load` by name (8-bit unsigned PCM inside `own`, a
 * malloc'd buffer freed with the bank, and its pitch, 4096 = 44100 Hz); 0 or -1 */
int w2_sound_load_named(int race, int (*load)(const char *name, const uint8_t **u8, void **own, int *len, unsigned *pitch));
void w2_sound_play_entry(int k, unsigned pitch);    /* entry k of the loaded bank */
void w2_sound_play_pcm(int16_t *pcm, int n, unsigned pitch); /* a stream's samples (kept by the caller), or NULL */
void w2_sound_play_pcm8(const uint8_t *u8, int n, unsigned pitch); /* the same, 8-bit unsigned samples */
void w2_sound_stop_all(void);
int w2_sound_busy_pcm(void); /* the stream still sounds */
/* one event: u (or the missile for W2_SND_MISSILE), a, b and c as the hook gives them */
void w2_sound_event(int event, void *u, int a, int b, int c);
/* the interface's own sounds */
void w2_sound_select(struct w2_unit *u);
void w2_sound_acknowledge(struct w2_unit *u);
void w2_sound_play(int id);
/* once per video frame (60 a second), with the view origin */
void w2_sound_frame(int vx, int vy);
/* mono 16-bit samples at `rate` Hz; called from the audio side */
void w2_sound_mix(int16_t *out, int n, int rate);

/* the CD tracks of a song, by occasion and race */
/* W2_SONG_TITLE: `race` is the pick 0..6 */
enum { W2_SONG_GAME, W2_SONG_BRIEFING, W2_SONG_VICTORY, W2_SONG_DEFEAT, W2_SONG_FINAL, W2_SONG_CREDITS, W2_SONG_TITLE, W2_SONG_NONE };
/* the song's tracks; reddat 0: the ripped CD tracks' stand-ins; first -1: none */
void w2_music_song(int when, int race, int reddat, int *first, int *last, int *loop);

#endif
