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

/* frank-war2 engine: the music streams of REDDAT.
 *
 * The song's tracks are decoded a sector (or a left/right pair) at a time
 * into a ring of stereo frames at the stream's rate, and resampled (linear)
 * to the output rate at the SPU pitch as they are mixed. */
#include <stdlib.h>
#include <string.h>

#include "archive.h"
#include "flow.h"
#include "menus.h"
#include "music.h"
#include "voices.h"

#define FIRST_ID 7000u /* track t is REDDAT entry 7000 + t */
#define SECTOR 2048
#define HEAD 32
#define BLOCKS 126
#define CHUNK (BLOCKS * 28) /* the samples of one sector */
#define RING (4 * CHUNK)

static int16_t (*ring)[2]; /* frames: L, R */
static uint32_t wr, rd, phase; /* phase: 16.16, between frames rd and rd + 1 */
static int serial = -1, first, last, loop, track = -1, channels;
static uint32_t step, at, size;
static int hist[2][2];

int w2_music_have(void) { return w2_arc_size(FIRST_ID + 2) >= SECTOR; }

static int open_track(int t) {
    int32_t s = t < 0 ? -1 : w2_arc_size(FIRST_ID + (unsigned)t);
    if (s < SECTOR) {
        track = -1;
        return 0;
    }
    track = t, size = (uint32_t)s, at = 0;
    channels = t < 2 ? 1 : 2; /* the act themes are mono */
    memset(hist, 0, sizeof hist);
    return 1;
}

/* one sector's 126 SPU-ADPCM blocks into channel c of the ring */
static void decode(const uint8_t *sec, int c) {
    static const int f[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    int old = hist[c][0], older = hist[c][1];
    uint32_t w = wr;
    for (int k = 0; k < BLOCKS; k++) {
        const uint8_t *p = sec + HEAD + 16 * k;
        int shift = p[0] & 15, filter = p[0] >> 4;
        if (filter > 4) filter = 4;
        for (int j = 0; j < 28; j++, w++) {
            int nib = (p[2 + j / 2] >> (4 * (j & 1))) & 15;
            int v = ((int16_t)(nib << 12) >> shift) + ((old * f[filter][0] + older * f[filter][1] + 32) >> 6);
            v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            older = old, old = v;
            ring[w % RING][c] = (int16_t)v;
        }
    }
    hist[c][0] = old, hist[c][1] = older;
}

void w2_music_follow(void) {
    int s, when, race;
    w2_flow_song(&s, &when, &race);
    if (s == serial) return;
    serial = s;
    if (!ring) ring = malloc(sizeof *ring * RING);
    wr = rd = phase = 0;
    w2_music_song(when, race, 1, &first, &last, &loop);
    if (!ring || !open_track(first)) track = -1;
}

void w2_music_pump(void) {
    uint8_t sec[SECTOR];
    while (ring && track >= 0 && RING - (wr - rd) >= CHUNK) {
        if (at + (uint32_t)channels * SECTOR > size) { /* the next track of the song */
            int next = track + 1;
            if (next > last) next = loop ? first : -1;
            open_track(next);
            continue;
        }
        for (int c = 0; c < channels; c++) {
            if (w2_arc_read(FIRST_ID + (unsigned)track, at, sec, SECTOR) != SECTOR) {
                track = -1;
                return;
            }
            decode(sec, c);
            at += SECTOR;
        }
        if (channels == 1)
            for (uint32_t i = wr; i != wr + CHUNK; i++) ring[i % RING][1] = ring[i % RING][0];
        /* the SPU pitch (4085 stereo at 44.1 kHz, 2046 mono at 22.05 kHz) as a step at the output rate */
        step = channels == 2 ? 4085u * 44100u : 2046u * 22050u;
        wr += CHUNK;
    }
}

static int16_t clamp(int v) { return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }

void w2_music_mix(int16_t *left, int16_t *right, int n, int rate) {
    if (!ring || !step || rate <= 0) return;
    uint32_t inc = (uint32_t)(((uint64_t)step << 16) / (4096u * (uint32_t)rate));
    for (int i = 0; i < n && wr - rd >= 2; i++) {
        const int16_t *a = ring[rd % RING], *b = ring[(rd + 1) % RING];
        int t = (int)(phase >> 1); /* 0..32767 */
        int l = a[0] + (((b[0] - a[0]) * t) >> 15), r = a[1] + (((b[1] - a[1]) * t) >> 15);
        l = l / 2 * w2_set_music / 0x3000, r = r / 2 * w2_set_music / 0x3000;
        if (right) left[i] = clamp(left[i] + l), right[i] = clamp(right[i] + r);
        else left[i] = clamp(left[i] + (l + r) / 2);
        phase += inc;
        rd += phase >> 16, phase &= 0xFFFF;
    }
}
