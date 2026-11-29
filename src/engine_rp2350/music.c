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
 * the engine on the board: the music:
 * the disc's REDDAT streams (engine/ui/music.c), or without it the CD tracks
 * from /war2/music/ast<N>.wav (IMA-ADPCM, tools/rip_music.py), a block at a
 * time on the game thread, mixed into the audio ring with the effects.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "board.h"
#include "flow.h"
#include "menus.h"
#include "music.h"
#include "voices.h"

#define MAX_BLOCK 4096
#ifndef BOARD_AUDIO_RATE
#define BOARD_AUDIO_RATE 44100
#endif
#define OUT_RATE BOARD_AUDIO_RATE

static FIL file __attribute__((section(".psram_bss.w2music")));
static bool open_now;
static int serial = -1, first, last, loop, track;
static uint32_t data_left, rate, block_align, per_block, channels;
/* in PSRAM, as the file: only the game thread decodes (the SD driver
 * bounces its DMA through SRAM), and SRAM is short on the PIO-USB boards */
static uint8_t block[MAX_BLOCK] __attribute__((section(".psram_bss.w2music")));
static int16_t pcm[MAX_BLOCK * 2] __attribute__((section(".psram_bss.w2music"))); /* decoded frames: L, R */
static uint32_t frames, at, phase, step;

static const int16_t steps[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t index_step[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

static uint32_t rd16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void close_file(void) {
    if (open_now) f_close(&file);
    open_now = false, frames = at = 0;
}

static bool open_track(int t) {
    char path[48];
    close_file();
    snprintf(path, sizeof path, "%s/ast%d.wav", getenv("W2_MUSIC") ? getenv("W2_MUSIC") : "/war2/music", t - 1);
    if (t <= 0 || f_open(&file, path, FA_READ) != FR_OK) return false;
    open_now = true, track = t;
    uint8_t h[12];
    UINT got;
    if (f_read(&file, h, 12, &got) != FR_OK || got != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) goto bad;
    for (;;) {
        uint8_t c[8];
        if (f_read(&file, c, 8, &got) != FR_OK || got != 8) goto bad;
        uint32_t len = rd32(c + 4);
        if (!memcmp(c, "fmt ", 4)) {
            uint8_t f[20];
            if (len < 20 || f_read(&file, f, 20, &got) != FR_OK || got != 20 || rd16(f) != 0x11) goto bad;
            channels = rd16(f + 2), rate = rd32(f + 4), block_align = rd16(f + 12), per_block = rd16(f + 18);
            if (channels < 1 || channels > 2 || block_align > MAX_BLOCK || per_block > MAX_BLOCK) goto bad;
            if (len > 20) f_lseek(&file, f_tell(&file) + (len - 20));
        } else if (!memcmp(c, "data", 4)) {
            data_left = len;
            step = (uint32_t)(((uint64_t)rate << 16) / OUT_RATE), phase = 0;
            return true;
        } else {
            f_lseek(&file, f_tell(&file) + len + (len & 1));
        }
    }
bad:
    close_file();
    return false;
}

/* one IMA-ADPCM block -> pcm (frames of L, R) */
static bool next_block(void) {
    UINT got;
    uint32_t n = data_left < block_align ? data_left : block_align;
    if (!open_now || n < 4 * channels || f_read(&file, block, n, &got) != FR_OK || got != n) return false;
    data_left -= n;
    int pred[2], idx[2];
    for (uint32_t c = 0; c < channels; c++) {
        pred[c] = (int16_t)rd16(block + 4 * c), idx[c] = block[4 * c + 2] > 88 ? 88 : block[4 * c + 2];
        pcm[c] = (int16_t)pred[c];
    }
    frames = 1;
    const uint8_t *p = block + 4 * channels, *end = block + n;
    while (p + 4 * channels <= end && frames + 8 <= MAX_BLOCK) {
        for (uint32_t c = 0; c < channels; c++, p += 4)
            for (int k = 0; k < 8; k++) {
                int nib = (p[k / 2] >> (4 * (k & 1))) & 15, s = steps[idx[c]], d = s >> 3;
                if (nib & 1) d += s >> 2;
                if (nib & 2) d += s >> 1;
                if (nib & 4) d += s;
                pred[c] += nib & 8 ? -d : d;
                pred[c] = pred[c] > 32767 ? 32767 : pred[c] < -32768 ? -32768 : pred[c];
                idx[c] += index_step[nib], idx[c] = idx[c] < 0 ? 0 : idx[c] > 88 ? 88 : idx[c];
                pcm[2 * (frames + k) + c] = (int16_t)pred[c];
            }
        frames += 8;
    }
    if (channels == 1)
        for (uint32_t i = 0; i < frames; i++) pcm[2 * i + 1] = pcm[2 * i];
    at = 0;
    return true;
}

static void follow_song(void) {
    int s, when, race;
    w2_flow_song(&s, &when, &race);
    if (s == serial) return;
    serial = s;
    w2_music_song(when, race, 0, &first, &last, &loop);
    if (!open_track(first)) close_file();
}

/* the music's next output frame (44.1 kHz), L | R << 16; silence when none */
static void music_frame(int *l, int *r) {
    *l = *r = 0;
    while (open_now && at >= frames) {
        if (next_block()) continue;
        int next = track + 1;
        if (next > last) {
            if (!loop) {
                close_file();
                return;
            }
            next = first;
        }
        if (!open_track(next)) return;
    }
    if (!open_now) return;
    *l = pcm[2 * at], *r = pcm[2 * at + 1];
    phase += step;
    at += phase >> 16, phase &= 0xFFFF;
}

void board_music_mix(int16_t *left, int16_t *right, int n) {
    if (w2_music_have()) {
        w2_music_follow(), w2_music_pump(), w2_music_mix(left, right, n, OUT_RATE);
        return;
    }
    follow_song();
    for (int i = 0; i < n; i++) {
        int l, r;
        music_frame(&l, &r);
        l = left[i] + l / 2 * w2_set_music / 0x3000, r = right[i] + r / 2 * w2_set_music / 0x3000;
        left[i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        right[i] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
}
