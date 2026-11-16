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

/* frank-war2 engine front end: the PSX films: STR sectors, the two sound channels and the
 * MDEC frames. */
#include "film.h"
#include "flow.h"
#include "archive.h"
#include "render.h"
#include "voices.h"

#include <stdlib.h>
#include <string.h>

#define SECTOR 2048
#define HEAD 32
#define FILM_W 320
#define FILM_H 144
#define FILM_Y ((W2_SCREEN_H - FILM_H) / 2)
#define FRAME_BYTES (16 * (SECTOR - HEAD))
#define SOUND_PITCH 2045
#define AHEAD 2
#define SECTORS_AT_ONCE 64
#define SECTORS_A_FRAME 3 /* while playing: the reads spread over the frames */

/* ---- the AC codes and their lookup by leading zeros ---- */

static const struct { const char *code; int8_t run, level; } codes[] = {
    {"10", -1, 0}, {"000001", -2, 0}, /* end of block, escape */
    {"11", 0, 1}, {"011", 1, 1}, {"0100", 0, 2}, {"0101", 2, 1}, {"00101", 0, 3}, {"00111", 3, 1}, {"00110", 4, 1},
    {"000110", 1, 2}, {"000111", 5, 1}, {"000101", 6, 1}, {"000100", 7, 1}, {"0000110", 0, 4}, {"0000100", 2, 2},
    {"0000111", 8, 1}, {"0000101", 9, 1}, {"00100110", 0, 5}, {"00100001", 0, 6}, {"00100101", 1, 3},
    {"00100100", 3, 2}, {"00100111", 10, 1}, {"00100011", 11, 1}, {"00100010", 12, 1}, {"00100000", 13, 1},
    {"0000001010", 0, 7}, {"0000001100", 1, 4}, {"0000001011", 2, 3}, {"0000001111", 4, 2}, {"0000001001", 5, 2},
    {"0000001110", 14, 1}, {"0000001101", 15, 1}, {"0000001000", 16, 1}, {"000000011101", 0, 8},
    {"000000011000", 0, 9}, {"000000010011", 0, 10}, {"000000010000", 0, 11}, {"000000011011", 1, 5},
    {"000000010100", 2, 4}, {"000000011100", 3, 3}, {"000000010010", 4, 3}, {"000000011110", 6, 2},
    {"000000010101", 7, 2}, {"000000010001", 8, 2}, {"000000011111", 17, 1}, {"000000011010", 18, 1},
    {"000000011001", 19, 1}, {"000000010111", 20, 1}, {"000000010110", 21, 1}, {"0000000011010", 0, 12},
    {"0000000011001", 0, 13}, {"0000000011000", 0, 14}, {"0000000010111", 0, 15}, {"0000000010110", 1, 6},
    {"0000000010101", 1, 7}, {"0000000010100", 2, 5}, {"0000000010011", 3, 4}, {"0000000010010", 5, 3},
    {"0000000010001", 9, 2}, {"0000000010000", 10, 2}, {"0000000011111", 22, 1}, {"0000000011110", 23, 1},
    {"0000000011101", 24, 1}, {"0000000011100", 25, 1}, {"0000000011011", 26, 1}, {"0000000000010100", 6, 3}};
/* the runs of codes: (length, first code, last code, run or level fixed, the other from) */
static const struct { int8_t len, first, last, run, level; } ranges[] = {
    {14, 0x1F, 0x10, 0, 16}, {15, 0x18, 0x10, 0, 32}, {15, 0x1F, 0x19, 1, 8},
    {16, 0x13, 0x10, 1, 15}, {16, 0x1A, 0x15, 11, -2}, {16, 0x1F, 0x1B, 27, -1}};

#define GROUPS 12
typedef struct vlc { int8_t len, run, level; } vlc;
static vlc *group[GROUPS];
static int width[GROUPS];

static void add_code(unsigned bits, int len, int run, int level) {
    int lz = 0;
    while (lz < len && !(bits & (1u << (len - 1 - lz)))) lz++;
    int rest = len - lz - 1, w = width[lz];
    unsigned suffix = bits & ((1u << rest) - 1);
    for (unsigned k = 0; k < 1u << (w - rest); k++) group[lz][(suffix << (w - rest)) | k] = (vlc){(int8_t)len, (int8_t)run, (int8_t)level};
}

static void each_code(void (*fn)(unsigned, int, int, int)) {
    for (size_t i = 0; i < sizeof codes / sizeof *codes; i++) {
        unsigned bits = 0;
        int len = (int)strlen(codes[i].code);
        for (int k = 0; k < len; k++) bits = bits << 1 | (unsigned)(codes[i].code[k] - '0');
        fn(bits, len, codes[i].run, codes[i].level);
    }
    for (size_t i = 0; i < sizeof ranges / sizeof *ranges; i++)
        for (int c = ranges[i].first, n = 0; c >= ranges[i].last; c--, n++) {
            int run = ranges[i].run, level = ranges[i].level;
            if (level == -2) run += n, level = 2; /* 11/2 .. 16/2 */
            else if (level == -1) run += n, level = 1; /* 27/1 .. 31/1 */
            else level += n;
            fn((unsigned)c, ranges[i].len, run, level);
        }
}

static void widen(unsigned bits, int len, int run, int level) {
    (void)run, (void)level;
    int lz = 0;
    while (lz < len && !(bits & (1u << (len - 1 - lz)))) lz++;
    if (lz < GROUPS && len - lz - 1 > width[lz]) width[lz] = len - lz - 1;
}

static void build_tables(void) {
    if (group[0]) return;
    each_code(widen);
    for (int g = 0; g < GROUPS; g++) group[g] = calloc((size_t)1 << width[g], sizeof(vlc));
    each_code(add_code);
}

/* ---- the bitstream ---- */

static const uint8_t *bs, *bs_end;
static uint32_t bitbuf;
static int bitcount;

static void refill(void) {
    while (bitcount <= 16) {
        uint32_t w = bs + 2 <= bs_end ? (uint32_t)(bs[0] | bs[1] << 8) : 0;
        bs += 2;
        bitbuf |= w << (16 - bitcount);
        bitcount += 16;
    }
}

static unsigned peek(int n) { return refill(), bitbuf >> (32 - n); }
static void skip(int n) { bitbuf <<= n, bitcount -= n; }
static unsigned take(int n) {
    unsigned v = peek(n);
    skip(n);
    return v;
}
static int signed_bits(int n) {
    int v = (int)take(n);
    return v & (1 << (n - 1)) ? v - (1 << n) : v;
}

static const uint8_t zigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                                   41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                                   30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static const uint8_t quant[64] = {2,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34,
                                  34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32,
                                  35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83};
static float cosines[8][8]; /* C(u) cos((2x + 1)uπ/16) */
static int codes_seen;

static int block(int q, int out[64]) {
    int32_t f[64] = {0};
    f[0] = signed_bits(10) * quant[0];
    codes_seen++;
    for (int k = 1;;) {
        unsigned w = peek(16);
        int lz = 0;
        while (lz < GROUPS - 1 && !(w & (0x8000u >> lz))) lz++;
        if (lz >= GROUPS) return -1;
        unsigned idx = (w >> (15 - lz - width[lz])) & ((1u << width[lz]) - 1);
        vlc v = group[lz][idx];
        if (!v.len) return -1;
        skip(v.len);
        codes_seen++;
        if (v.run == -1) break;
        int run, level;
        if (v.run == -2) run = (int)take(6), level = signed_bits(10);
        else run = v.run, level = take(1) ? -v.level : v.level;
        k += run;
        if (k > 63) return -1;
        int pos = zigzag[k];
        int32_t val = level * quant[pos] * q;
        f[pos] = (val + (val < 0 ? -4 : 4)) / 8;
        k++;
    }
    float t[64];
    for (int y = 0; y < 8; y++) {
        const int32_t *row = &f[y * 8];
        int last = 7;
        while (last >= 0 && !row[last]) last--;
        if (last < 0) { /* an empty row */
            for (int x = 0; x < 8; x++) t[y * 8 + x] = 0;
            continue;
        }
        for (int x = 0; x < 8; x++) {
            float s = 0;
            for (int u = 0; u <= last; u++) s += (float)row[u] * cosines[u][x];
            t[y * 8 + x] = s;
        }
    }
    for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) {
            float s = 0;
            for (int v = 0; v < 8; v++) s += t[v * 8 + x] * cosines[v][y];
            s *= 0.25f;
            out[y * 8 + x] = (int)(s >= 0 ? s + 0.5f : s - 0.5f);
        }
    return 0;
}

static uint16_t ready[AHEAD + 1][FILM_H][FILM_W]; /* a ring: the shown one first, then the decoded */
static int head;                                   /* the shown one */
static uint8_t frames_ready;                       /* decoded frames waiting (at most AHEAD + 1) */
static uint16_t (*picture)[FILM_W];                /* the frame being decoded: the ring's next slot */

static int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static int frame_q, frame_count, next_column = FILM_W; /* the frame being decoded, column by column */

static int start_frame(const uint8_t *d, int n) {
    if (n < 8 || (d[2] | d[3] << 8) != 0x3800) return -1;
    picture = ready[(head + frames_ready) % (AHEAD + 1)];
    frame_count = d[0] | d[1] << 8, frame_q = d[4] | d[5] << 8;
    bs = d + 8, bs_end = d + n, bitbuf = 0, bitcount = 0, codes_seen = 0, next_column = 0;
    return 0;
}

/* up to `columns` more macroblock columns; 1 when the frame is complete, -1 on a bad stream */
static int decode_columns(int columns) {
    int q = frame_q, cr[64], cb[64], y4[4][64];
    for (int c = 0; c < columns && next_column < FILM_W; c++, next_column += 16) {
        int mx = next_column;
        for (int my = 0; my < FILM_H; my += 16) {
            if (block(q, cr) || block(q, cb)) return -1;
            for (int b = 0; b < 4; b++)
                if (block(q, y4[b])) return -1;
            for (int py = 0; py < 16; py++)
                for (int px = 0; px < 16; px++) {
                    int Y = y4[(py >> 3) * 2 + (px >> 3)][(py & 7) * 8 + (px & 7)] + 128;
                    int c = (py >> 1) * 8 + (px >> 1), R = cr[c], B = cb[c];
                    int r = clamp255(Y + (1436 * R >> 10)), g = clamp255(Y - (352 * B >> 10) - (731 * R >> 10)),
                        bl = clamp255(Y + (1815 * B >> 10));
                    if (my + py < FILM_H) picture[my + py][mx + px] = W2_RGB(r, g, bl);
                }
        }
    }
    (void)frame_count; /* 's check: codes_seen rounded up to 64 == 2 * frame_count */
    return next_column >= FILM_W;
}

/* ---- the stream ---- */

static unsigned film;
static int32_t sectors, at_sector;
static uint8_t frame_buf[2][FRAME_BYTES]; /* one being filled while the other is decoded */
static int fill, waiting, waiting_n;
static int16_t *sound;
static int sound_n, sound_cap, old[2][2];
static int16_t left[2048]; /* a frame's left sector, until its right one comes */
static int left_n;
static int shown, ticks, fade, bright, ended, stream_done, changed, stopped;


static void adpcm(int c, const uint8_t *p, int bytes) {
    static const int f[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    int n = 0;
    if (!c) left_n = 0;
    for (int b = 0; b + 16 <= bytes; b += 16, p += 16) {
        int shift = p[0] & 15, filter = p[0] >> 4;
        if (filter > 4) filter = 4;
        for (int i = 0; i < 28; i++) {
            int nib = (p[2 + i / 2] >> (4 * (i & 1))) & 15;
            int v = ((int16_t)(nib << 12) >> shift) + ((old[c][0] * f[filter][0] + old[c][1] * f[filter][1] + 32) >> 6);
            v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            old[c][1] = old[c][0], old[c][0] = v;
            if (!c && left_n < (int)(sizeof left / sizeof *left)) left[left_n++] = (int16_t)v;
            else if (c && n < left_n && sound_n < sound_cap) sound[sound_n++] = (int16_t)((left[n] + v) / 2);
            n++;
        }
    }
}

/* up to `max` more sectors towards the next frame (the sound sectors on the way decoded): 1 when
 * the frame is complete and decoding has started, 0 for more, -1 at the end */
static int have, want = -1;

static int pump(int max) {
    uint8_t s[SECTOR];
    for (int done = 0; done < max && at_sector < sectors; done++) {
        if (w2_arc_read(film, (uint32_t)at_sector * SECTOR, s, SECTOR) != SECTOR) return -1;
        at_sector++;
        int kind = s[2] | s[3] << 8;
        if (kind == 0x4242 || kind == 0x4269) {
            adpcm(kind == 0x4269, s + HEAD, s[4] | s[5] << 8);
            continue;
        }
        if (kind != 0x8001) continue;
        int k = s[4] | s[5] << 8, total = s[6] | s[7] << 8;
        if (k == 0) have = 0;
        if (k * (SECTOR - HEAD) + SECTOR - HEAD <= FRAME_BYTES)
            memcpy(frame_buf[fill] + k * (SECTOR - HEAD), s + HEAD, SECTOR - HEAD);
        have++, want = total;
        if (have == want) {
            have = 0, waiting = 1, waiting_n = want * (SECTOR - HEAD);
            return 1;
        }
    }
    return at_sector < sectors ? 0 : -1;
}

/* the waiting frame to the decoder, when it is free */
static int take_waiting(void) {
    if (!waiting || next_column < FILM_W) return 0;
    waiting = 0;
    int r = start_frame(frame_buf[fill], waiting_n);
    fill ^= 1;
    return r ? -1 : 1;
}

static int read_whole_frame(void) { /* a whole frame at once (the start) */
    int r = 0;
    while (!waiting && !(r = pump(SECTORS_AT_ONCE))) {}
    return waiting && take_waiting() == 1 ? 0 : -1;
}

int w2_film_start(unsigned id) {
    int32_t size = w2_arc_size(id);
    if (size < SECTOR) return -1;
    build_tables();
    for (int u = 0; u < 8; u++)
        for (int x = 0; x < 8; x++) {
            double c = (u ? 1.0 : 0.70710678118654752) * __builtin_cos((2 * x + 1) * u * 3.14159265358979323846 / 16);
            cosines[u][x] = (float)c;
        }
    film = id, sectors = size / SECTOR, at_sector = 0;
    free(sound);
    sound_cap = (int)(sectors / 10 + 1) * 1500;
    sound = calloc((size_t)sound_cap, sizeof *sound);
    if (!sound) return -1;
    sound_n = left_n = 0, memset(old, 0, sizeof old);
    frames_ready = 0, shown = 0, ticks = 0, fade = 0, bright = 128, ended = 0, stream_done = 0, next_column = FILM_W;
    have = 0, want = -1, fill = 0, waiting = 0, changed = 1, stopped = 0;
    head = 0;
    while (frames_ready <= AHEAD && !read_whole_frame() && decode_columns(FILM_W / 16) == 1) frames_ready++;
    if (!frames_ready) return -1;
    w2_sound_play_pcm(sound, sound_cap, SOUND_PITCH);
    return 0;
}

int w2_film_stopped(void) { return stopped; }

int w2_film_frame(const w2_ui_input *in) {
    if (in->key == W2_KEY_ENTER || in->key == W2_KEY_MENU || in->left_down) fade = 1, stopped = 1;
    if (fade && (bright -= 8) < 0) ended = 1;
    /* the next frame decoded a quarter at a time, between the pictures */
    if (!ended && frames_ready <= AHEAD) {
        uint32_t t0 = w2_clock_us ? w2_clock_us() : 0;
        if (!waiting && !stream_done && pump(SECTORS_A_FRAME) < 0) stream_done = 1;
        if (take_waiting() < 0) stream_done = 1;
        uint32_t t1 = w2_clock_us ? w2_clock_us() : 0;
        if (w2_clock_us) w2_flow_us[0] = t1 - t0;
        if (next_column < FILM_W) {
            int r = decode_columns(FILM_W / 16 / 4);
            if (w2_clock_us) w2_flow_us[1] = w2_clock_us() - t1;
            if (r == 1) frames_ready++;
            if (r < 0) next_column = FILM_W, stream_done = 1;
        }
    }
    if (!ended && ++ticks >= 4) { /* the next picture, 15 a second */
        ticks = 0;
        if (frames_ready > 1) {
            head = (head + 1) % (AHEAD + 1);
            frames_ready--, changed = 1;
        } else if (stream_done && !waiting && next_column >= FILM_W) {
            ended = 1;
        }
    }
    uint32_t t2 = w2_clock_us ? w2_clock_us() : 0;
    /* the screen keeps its picture between frames: drawn when it changes */
    if (changed || bright < 128) w2_fill(0, 0, W2_SCREEN_W, W2_SCREEN_H, 0);
    for (int y = 0; y < FILM_H && (changed || bright < 128); y++)
        if (bright >= 128) memcpy(w2_screen[FILM_Y + y], ready[head][y], sizeof ready[head][y]);
        else
            for (int x = 0; x < FILM_W; x++) w2_screen[FILM_Y + y][x] = w2_bright(ready[head][y][x], bright < 0 ? 0 : bright);
    changed = 0;
    if (w2_clock_us) w2_flow_us[2] = w2_clock_us() - t2;
    if (ended) {
        w2_sound_play_pcm(NULL, 0, 0);
        return 0;
    }
    return 1;
}
