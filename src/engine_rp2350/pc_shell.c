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
 * the PC interface on the board: the firmware's own screens (welcome and
 * errors, src/rp2350/shell.h), at the full 640 x 480, drawn before any game
 * data is read: every pixel is made here. A stormy night over the Great
 * Sea: clouds, a human castle and an orc fortress on the cliffs either side,
 * Lordaeron burning on the horizon, the title in gold; the log in a stone
 * panel. It moves without redrawing: the sea's waves, the fires and the
 * lit windows are palette cycles; lightning is a palette flash and a bolt;
 * embers drift up from the fires; a glint runs over the title now and then.
 * Everything still lives in a copy (`bg`) the moving parts are restored from.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"

#include "font6x8.h"
#include "pc.h"
#include "pc_board.h"
#include "psram_allocator.h"
#include "shell.h"
#include "pc_title.h"

#define W PC_W
#define H PC_H
#define HORIZON 262
#define MOON_X 322
#define MOON_Y 196
#define MOON_R 20

/* the palette's parts */
enum {
    P_BLACK = 0,
    P_SKY = 1,      /* 1..63 the sky and its clouds, dark to light */
    P_SEA = 64,     /* 64..95 a cycle of the sea's colours */
    P_FIRE = 96,    /* 96..111 the burning horizon, dim to bright */
    P_GOLD = 112,   /* 112..143 the title's gold, dark to light */
    P_RED = 144,    /* 144..159 the subtitle's red */
    P_STONE = 160,  /* 160..175 the panel */
    P_FRAME = 176,  /* 176..183 its gold frame */
    P_TEXT = 184,   /* 184.. the log's inks */
    P_EMBER = 192,  /* 192..207 embers, dying to bright */
    P_DARK = 208,   /* 208..215 the silhouettes */
    P_WINDOW = 216, /* 216..223 lit windows, each its own flicker */
    P_BOLT = 224,   /* 224..227 lightning */
    P_MOON = 228,   /* 228..239 the moon */
};
enum { T_TEXT = P_TEXT, T_HI, T_ERR, T_DIM, T_WHITE, T_BAR, T_SHADOW, T_INK };

static uint8_t pal[256][3]; /* the shell's palette at rest */
static uint8_t *bg;         /* the still picture */
bool shell_active;
static uint32_t shown_us, frame_no, last_tick_us;
static uint32_t seed = 0x2545f491u;

static uint32_t rnd(void) {
    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
    return seed;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void set(int k, int r, int g, int b) { pal[k][0] = (uint8_t)clampi(r, 0, 255), pal[k][1] = (uint8_t)clampi(g, 0, 255), pal[k][2] = (uint8_t)clampi(b, 0, 255); }

static void ramp(int k0, int n, int r0, int g0, int b0, int r1, int g1, int b1) {
    for (int i = 0; i < n; i++)
        set(k0 + i, r0 + (r1 - r0) * i / (n - 1), g0 + (g1 - g0) * i / (n - 1), b0 + (b1 - b0) * i / (n - 1));
}

static void make_palette(void) {
    memset(pal, 0, sizeof pal);
    /* the sky: night navy, storm slate, the lit undersides of the clouds */
    ramp(P_SKY, 24, 4, 6, 16, 26, 30, 52);
    ramp(P_SKY + 24, 24, 27, 31, 54, 70, 66, 92);
    ramp(P_SKY + 48, 15, 72, 66, 92, 150, 120, 120);
    /* the sea: a cycle, dark troughs and pale crests, a glint of fire */
    for (int i = 0; i < 32; i++) {
        int t = i < 16 ? i : 31 - i; /* 0..15..0 */
        set(P_SEA + i, 6 + t * 3, 14 + t * 4, 26 + t * 5);
    }
    set(P_SEA + 15, 150, 92, 52), set(P_SEA + 16, 120, 74, 46); /* the fire on the crests */
    ramp(P_FIRE, 8, 34, 18, 44, 150, 40, 26);
    ramp(P_FIRE + 8, 8, 168, 50, 24, 255, 196, 84);
    ramp(P_MOON, 12, 150, 136, 120, 255, 246, 214);
    ramp(P_GOLD, 16, 70, 30, 6, 214, 140, 30);
    ramp(P_GOLD + 16, 16, 220, 150, 34, 255, 246, 190);
    ramp(P_RED, 16, 60, 4, 4, 255, 110, 50);
    ramp(P_STONE, 16, 14, 14, 20, 52, 50, 60);
    ramp(P_FRAME, 8, 90, 56, 12, 255, 224, 120);
    set(T_TEXT, 232, 220, 190), set(T_HI, 255, 210, 90), set(T_ERR, 255, 90, 70), set(T_DIM, 150, 146, 140);
    set(T_WHITE, 255, 255, 255), set(T_BAR, 120, 14, 14), set(T_SHADOW, 0, 0, 0), set(T_INK, 36, 20, 6);
    ramp(P_EMBER, 16, 60, 10, 0, 255, 230, 120);
    ramp(P_DARK, 8, 2, 3, 8, 22, 22, 34);
    for (int i = 0; i < 8; i++) set(P_WINDOW + i, 255, 170, 60);
    set(P_BOLT, 255, 255, 255), set(P_BOLT + 1, 210, 220, 255), set(P_BOLT + 2, 140, 160, 255), set(P_BOLT + 3, 80, 90, 180);
}

static void show_palette(const uint8_t (*p)[3]) {
    memcpy(pc_palette, p, sizeof pc_palette);
    pc_palette_serial++, pc_palette_base++;
    board_palette_update();
}

/* ---- drawing into the frame and the still copy ---- */

static inline void put(int x, int y, uint8_t c) {
    if ((unsigned)x < W && (unsigned)y < H) {
        pc_frame[y][x] = c;
        if (bg) bg[y * W + x] = c;
    }
}

static void rect(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) put(x, y, c);
}

/* value noise: a hash at the lattice, smoothed between */
static int lattice(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int)((h ^ (h >> 16)) & 255);
}

static int noise(int x, int y, int cell) {
    int gx = x / cell, gy = y / cell, fx = x % cell * 256 / cell, fy = y % cell * 256 / cell;
    fx = fx * fx * (768 - 2 * fx) >> 16, fy = fy * fy * (768 - 2 * fy) >> 16; /* smoothstep */
    int a = lattice(gx, gy), b = lattice(gx + 1, gy), c = lattice(gx, gy + 1), d = lattice(gx + 1, gy + 1);
    int top = a + ((b - a) * fx >> 8), bot = c + ((d - c) * fx >> 8);
    return top + ((bot - top) * fy >> 8);
}

/* clouds: four octaves, stretched wide */
static int clouds(int x, int y) {
    return (noise(x, y * 2, 160) * 8 + noise(x, y * 2, 64) * 4 + noise(x, y * 2, 24) * 2 + noise(x, y * 2, 9)) / 15;
}

static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static void sky(void) {
    for (int y = 0; y < HORIZON; y++)
        for (int x = 0; x < W; x++) {
            int c = clouds(x + 1000, y), dith = bayer[y & 3][x & 3];
            /* darker high up; the clouds thicken into lit masses */
            int v = 4 + y * 16 / HORIZON + (c > 104 ? (c - 104) * 52 / 151 : 0);
            /* the moon and its halo, the thick clouds before it */
            int dx = x - MOON_X, dy = (y - MOON_Y) * 5 / 4, d2 = dx * dx + dy * dy;
            if (d2 < MOON_R * MOON_R && c < 150) {
                int m = 11 - noise(x * 2, y * 2, 11) / 90 - d2 * 4 / (MOON_R * MOON_R); /* seas, a darker limb */
                put(x, y, (uint8_t)(P_MOON + clampi(m - (c > 130 ? (c - 130) / 4 : 0), 0, 11)));
                continue;
            }
            if (d2 < 9 * MOON_R * MOON_R) v += (9 * MOON_R * MOON_R - d2) * 20 / (9 * MOON_R * MOON_R) * (c > 90 ? 2 : 1);
            /* the fires' glow, strong at the horizon and on the clouds' undersides */
            int up = HORIZON - y, glow = up < 120 ? (120 - up) * (120 - up) / 56 : 0; /* 0..257 */
            glow = glow * (96 + c + noise(x, 0, 80) / 2) / 352;
            int f = (glow - 50) * 256 / 150 + dith * 16 - 120; /* the fire's level in 1/16s, dithered */
            uint8_t k = (uint8_t)(P_SKY + clampi(v + dith / 8, 0, 62));
            if (f >= 0) k = (uint8_t)(P_FIRE + clampi(f >> 4, 0, 15));
            put(x, y, k);
        }
}

/* a ridge of flames along the horizon, under the silhouettes */
static void fires(void) {
    for (int x = 0; x < W; x++) {
        int h = 4 + noise(x, 7, 18) / 24 + noise(x, 3, 5) / 40;
        for (int r = 0; r < h; r++) put(x, HORIZON - r, (uint8_t)(P_FIRE + 15 - r * 12 / h));
    }
}

static void sea(void) {
    for (int y = HORIZON; y < H; y++) {
        int d = y - HORIZON + 4; /* nearer, bigger waves */
        for (int x = 0; x < W; x++) {
            int w = 1600 / d + (x * 3 + noise(x, y * 3, 6 + d / 4) * d / 40) / (6 + d / 3);
            put(x, y, (uint8_t)(P_SEA + (w & 31)));
        }
    }
}

static void silhouette_fill(int x0, int y0, int x1, int y1) { rect(x0, y0, x1, y1, P_DARK + 1); }

/* a tower: walls, battlements or a roof, lit slits; its foot goes into the ground drawn after */
static void tower(int x, int w, int top, int bottom, int roof, int orc) {
    silhouette_fill(x, top, x + w, bottom + 40);
    if (roof)
        for (int r = 0; r < roof; r++) {
            int half = (w / 2 + 2) * r / roof;
            for (int k = -half; k <= half; k++) put(x + w / 2 + k, top - roof + r, P_DARK + 1);
        }
    else
        for (int k = x; k < x + w; k += 6) rect(k, top - 5, k + 3, top, P_DARK + 1);
    if (orc) /* spikes and horns */
        for (int k = 0; k < 3; k++) {
            int sx = x + w * (k + 1) / 4;
            for (int r = 0; r < 10 + k * 3; r++) put(sx + (k - 1) * r / 4, top - r - (roof ? roof : 5), P_DARK + 1);
        }
    for (int y = top + 8; y < bottom - 10; y += 16)
        for (int k = x + 4; k + 3 < x + w - 3; k += 10)
            if (rnd() % 3 == 0) rect(k, y, k + 3, y + 6, (uint8_t)(P_WINDOW + rnd() % 8));
}

/* a rocky shore from x0 to x1: its top edge lit by the fires, the rock below in dark strata */
static void ground(int x0, int x1, int (*top_at)(int)) {
    for (int x = x0; x < x1; x++) {
        int top = top_at(x);
        for (int y = top; y < H; y++) {
            int d = y - top, rock = (noise(x * 2, y * 3, 13) + noise(x, y * 4, 5)) / 128; /* 0..3 */
            put(x, y, (uint8_t)(d < 2 ? P_DARK + 6 - d : d < 5 ? P_DARK + 3 : P_DARK + clampi(rock - d / 60, 0, 3)));
        }
    }
}

static int human_top(int x) { return 240 + x * x / 1100 + noise(x, 1, 14) / 20 - noise(x, 5, 40) / 16; }
static int orc_top(int x) {
    int k = W - x;
    return 238 + k * k / 1100 + noise(x, 2, 11) / 14 - noise(x, 6, 30) / 14;
}

static void cliffs(void) {
    /* the human shore, left: a castle on its cliff */
    tower(22, 28, 150, 240, 30, 0);
    tower(54, 82, 172, 240, 0, 0);
    tower(140, 24, 150, 246, 26, 0);
    tower(96, 16, 146, 176, 20, 0);
    rect(35, 96, 37, 121, P_FRAME + 1); /* a banner on the keep */
    rect(37, 97, 53, 107, T_BAR);
    ground(0, 250, human_top);
    /* the orc shore, right: a fortress on the crags */
    tower(512, 44, 160, 240, 0, 1);
    tower(560, 32, 146, 236, 28, 1);
    tower(462, 46, 186, 244, 0, 1);
    tower(598, 30, 168, 236, 0, 1);
    ground(380, W, orc_top);
}

/* ---- text: the 6 x 8 font made larger with Scale2x (smooth diagonals) ---- */

#define GW_MAX 48
#define GH_MAX 64

/* glyph c at scale 2^n (1, 2, 4, 8) into out (w x h), 1 = ink */
static void glyph_scaled(char ch, int n, uint8_t *out, int *w, int *h) {
    static uint8_t a[GW_MAX * GH_MAX], b[GW_MAX * GH_MAX];
    unsigned u = (unsigned char)ch;
    const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
    int cw = 6, chh = 8;
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 6; k++) a[r * 6 + k] = (g[r] & (0x80 >> k)) != 0;
    for (int s = 0; s < n; s++) {
        int nw = cw * 2, nh = chh * 2;
        for (int y = 0; y < chh; y++)
            for (int x = 0; x < cw; x++) {
                int P = a[y * cw + x], A = y ? a[(y - 1) * cw + x] : 0, B = x + 1 < cw ? a[y * cw + x + 1] : 0;
                int C = x ? a[y * cw + x - 1] : 0, D = y + 1 < chh ? a[(y + 1) * cw + x] : 0;
                int e0 = P, e1 = P, e2 = P, e3 = P;
                if (C == A && C != D && A != B) e0 = A;
                if (A == B && A != C && B != D) e1 = B;
                if (D == C && D != B && C != A) e2 = C;
                if (B == D && B != A && D != C) e3 = D;
                b[(2 * y) * nw + 2 * x] = (uint8_t)e0, b[(2 * y) * nw + 2 * x + 1] = (uint8_t)e1;
                b[(2 * y + 1) * nw + 2 * x] = (uint8_t)e2, b[(2 * y + 1) * nw + 2 * x + 1] = (uint8_t)e3;
            }
        memcpy(a, b, (size_t)nw * nh);
        cw = nw, chh = nh;
    }
    memcpy(out, a, (size_t)cw * chh);
    *w = cw, *h = chh;
}

/* a title line from pc_title.h, centred: shadow, outline, the ramp's shades from `base` */
static void title_blit(int y0, const uint8_t *px, int w, int h, int base) {
    int x0 = (W - w) / 2;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t v = px[y * w + x];
            if (v) put(x0 + x, y0 + y, v == 1 ? T_SHADOW : v == 2 ? T_INK : (uint8_t)(base + v - 3));
        }
}

/* plain text in the 12 x 16 smoothed font, with a shadow; returns the x after it */
static int text2(int x, int y, const char *s, uint8_t ink) {
    static uint8_t gl[GW_MAX * GH_MAX];
    for (; *s; s++, x += 12) {
        int w, h;
        glyph_scaled(*s, 1, gl, &w, &h);
        for (int r = 0; r < h; r++)
            for (int k = 0; k < w; k++)
                if (gl[r * w + k]) put(x + k + 1, y + r + 1, T_SHADOW), put(x + k, y + r, ink);
    }
    return x;
}

static void text1(int x, int y, const char *s, uint8_t ink) {
    for (; *s; s++, x += 6) {
        unsigned u = (unsigned char)*s;
        const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 6; k++)
                if (g[r] & (0x80 >> k)) put(x + k + 1, y + r + 1, T_SHADOW), put(x + k, y + r, ink);
    }
}

static void text1_centre(int y, const char *s, uint8_t ink) { text1((W - 6 * (int)strlen(s)) / 2, y, s, ink); }

/* ---- the panel and its log ---- */

#define PX0 88
#define PX1 (W - 88)
#define PY0 296
#define PY1 446
#define LX0 (PX0 + 16)
#define LCOLS ((PX1 - PX0 - 32) / 12)
#define LINES 8
#define LY0 (PY0 + 46)

static uint8_t *panel_bg; /* the panel without its log, for scrolling */
static struct {
    char s[LCOLS + 1];
    uint8_t ink;
} lines[LINES];
static int nlines, col, log_y0 = LY0, bar_on;

static void panel(const char *bar) {
    for (int y = PY0; y < PY1; y++)
        for (int x = PX0; x < PX1; x++) put(x, y, (uint8_t)(P_STONE + 2 + (noise(x, y, 7) + noise(x, y, 23)) / 64));
    for (int i = 0; i < 4; i++) { /* the frame: gold, lit at the top left */
        uint8_t lit = (uint8_t)(P_FRAME + 7 - i * 2), shade = (uint8_t)(P_FRAME + 3 - i);
        rect(PX0 + i, PY0 + i, PX1 - i, PY0 + i + 1, lit);
        rect(PX0 + i, PY0 + i, PX0 + i + 1, PY1 - i, lit);
        rect(PX0 + i, PY1 - i - 1, PX1 - i, PY1 - i, shade);
        rect(PX1 - i - 1, PY0 + i, PX1 - i, PY1 - i, shade);
    }
    char line[96];
    snprintf(line, sizeof line, "FRANK War2 %s", W2_VERSION);
    text2((W - 12 * (int)strlen(line)) / 2, PY0 + 10, line, T_HI);
    rect(PX0 + 14, PY0 + 34, PX1 - 14, PY0 + 35, P_FRAME + 2);
    rect(PX0 + 14, PY0 + 35, PX1 - 14, PY0 + 36, T_SHADOW);
    log_y0 = LY0, bar_on = bar != NULL;
    if (bar) {
        rect(PX0 + 14, LY0, PX1 - 14, LY0 + 20, T_BAR);
        rect(PX0 + 14, LY0, PX1 - 14, LY0 + 1, T_ERR);
        text2((W - 12 * (int)strlen(bar)) / 2, LY0 + 2, bar, T_WHITE);
        log_y0 = LY0 + 24;
    }
    if (panel_bg && bg)
        for (int y = 0; y < PY1 - PY0; y++) memcpy(panel_bg + y * (PX1 - PX0), &bg[(PY0 + y) * W + PX0], PX1 - PX0);
    nlines = 0, col = 0;
}

static int log_rows(void) { return (PY1 - 8 - log_y0) / 17; }

static void log_redraw(void) {
    if (panel_bg && bg)
        for (int y = log_y0 - PY0; y < PY1 - PY0 - 4; y++) {
            memcpy(&bg[(PY0 + y) * W + PX0 + 4], panel_bg + y * (PX1 - PX0) + 4, PX1 - PX0 - 8);
            memcpy(&pc_frame[PY0 + y][PX0 + 4], panel_bg + y * (PX1 - PX0) + 4, PX1 - PX0 - 8);
        }
    for (int i = 0; i < nlines; i++) text2(LX0, log_y0 + 17 * i, lines[i].s, lines[i].ink);
}

static void log_newline(uint8_t ink) {
    col = 0;
    if (nlines == log_rows()) {
        memmove(&lines[0], &lines[1], sizeof lines[0] * (LINES - 1));
        nlines--;
        log_redraw();
    }
    lines[nlines].s[0] = 0, lines[nlines].ink = ink;
    nlines++;
}

static void log_text(uint8_t ink, const char *s) {
    if (!shell_active) return;
    if (!nlines) log_newline(ink);
    for (char prev = ' '; *s; prev = *s++) {
        if (*s == '\n') {
            log_newline(ink);
            continue;
        }
        if (*s != ' ' && prev == ' ') { /* a word: whole on the next line if it does not fit */
            int len = (int)strcspn(s, " \n");
            if (col && col + len > LCOLS) log_newline(ink);
        }
        if (col >= LCOLS) log_newline(ink);
        if (*s == ' ' && col == 0 && prev != '\n') continue; /* no space starting a wrapped line */
        int i = nlines - 1;
        lines[i].s[col] = *s, lines[i].s[col + 1] = 0, lines[i].ink = ink;
        char one[2] = {*s, 0};
        text2(LX0 + 12 * col, log_y0 + 17 * i, one, ink);
        col++;
    }
}

/* ---- moving parts ---- */

#define EMBERS 40
static struct {
    int16_t x, y; /* 1/16 pixels */
    int8_t vx, life;
    int16_t ox, oy; /* where it was drawn; -1: nowhere */
} embers[EMBERS];
static int glint = -9999, flash, bolt_n;
static int16_t bolt[40][2];

static void restore(int x, int y, int w, int h) {
    for (int r = y; r < y + h; r++)
        if ((unsigned)r < H)
            for (int k = x; k < x + w; k++)
                if ((unsigned)k < W) pc_frame[r][k] = bg[r * W + k];
}

static int in_panel(int x, int y) { return x >= PX0 - 2 && x < PX1 + 2 && y >= PY0 - 2 && y < PY1 + 2; }

static void ember_spawn(int i) {
    embers[i].x = (int16_t)((int)(rnd() % W) * 16), embers[i].y = (int16_t)((HORIZON - (int)(rnd() % 8)) * 16);
    embers[i].vx = (int8_t)((int)(rnd() % 13) - 6), embers[i].life = (int8_t)(40 + rnd() % 80);
}

static void embers_frame(void) {
    for (int i = 0; i < EMBERS; i++) {
        if (embers[i].ox >= 0) restore(embers[i].ox, embers[i].oy, 2, 2), embers[i].ox = -1;
        if (--embers[i].life <= 0) {
            ember_spawn(i);
            continue;
        }
        embers[i].x = (int16_t)(embers[i].x + embers[i].vx + (int)(rnd() % 7) - 3);
        embers[i].y = (int16_t)(embers[i].y - 10 - (int)(rnd() % 8));
        int x = embers[i].x >> 4, y = embers[i].y >> 4;
        if (y < 2 || x < 0 || x >= W - 2 || in_panel(x, y)) continue;
        uint8_t c = (uint8_t)(P_EMBER + clampi(embers[i].life / 8, 0, 15));
        pc_frame[y][x] = pc_frame[y][x + 1] = pc_frame[y + 1][x] = c;
        pc_frame[y + 1][x + 1] = (uint8_t)(c > P_EMBER + 3 ? c - 3 : c);
        embers[i].ox = (int16_t)x, embers[i].oy = (int16_t)y;
    }
}

/* the title's glint: a slanted band of light passing over the gold */
#define TITLE_Y0 6
#define TITLE_Y1 (TITLE_Y0 + TITLE_MAIN_H - 8 + TITLE_SUB_H)

static void glint_frame(void) {
    if (glint < -100) {
        if (frame_no % 300 == 60) glint = -60;
        return;
    }
    int x0 = glint - 60 - 8, x1 = glint + 8 + 140;
    for (int y = TITLE_Y0; y < TITLE_Y1; y++) {
        int c = glint + (TITLE_Y1 - y) / 2; /* the band's centre on this row */
        for (int x = clampi(x0 + (TITLE_Y1 - y) / 2, 0, W); x < clampi(x1, 0, W); x++) {
            uint8_t v = bg[y * W + x];
            int d = abs(x - c);
            if (v >= P_GOLD && v < P_GOLD + 32 && d < 20) v = (uint8_t)(d < 4 ? T_WHITE : P_GOLD + clampi(v - P_GOLD + (20 - d) * 2, 0, 31));
            else if (v >= P_RED && v < P_RED + 16 && d < 20) v = (uint8_t)(d < 4 ? T_WHITE : P_RED + clampi(v - P_RED + (20 - d), 0, 15));
            pc_frame[y][x] = v;
        }
    }
    glint += 9;
    if (glint > W + 120) restore(0, TITLE_Y0, W, TITLE_Y1 - TITLE_Y0), glint = -9999;
}

/* lightning: a jagged bolt from the clouds, the sky lit for a moment */
static void bolt_draw(uint8_t c) {
    for (int i = 0; i + 1 < bolt_n; i++) {
        int x0 = bolt[i][0], y0 = bolt[i][1], x1 = bolt[i + 1][0], y1 = bolt[i + 1][1];
        int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
        for (int s = 0; s <= n; s++) {
            int x = x0 + (x1 - x0) * s / (n ? n : 1), y = y0 + (y1 - y0) * s / (n ? n : 1);
            if (in_panel(x, y) || x < 1 || x >= W - 2 || (unsigned)y >= H) continue;
            for (int k = -1; k <= 2; k++) /* a white core, a blue glow either side */
                pc_frame[y][x + k] = c ? (uint8_t)(c + (k == -1 || k == 2 ? 2 : k)) : bg[y * W + x + k];
        }
    }
}

static void lightning_frame(uint8_t (*p)[3]) {
    if (!flash && rnd() % 420 == 0) {
        flash = 14, bolt_n = 0;
        int x = 140 + (int)(rnd() % 360), y = 142 + (int)(rnd() % 12);
        while (y < HORIZON - 6 && bolt_n < 40) {
            bolt[bolt_n][0] = (int16_t)x, bolt[bolt_n][1] = (int16_t)y, bolt_n++;
            x += (int)(rnd() % 25) - 12, y += 5 + (int)(rnd() % 9);
        }
        bolt_draw(P_BOLT);
    }
    if (!flash) return;
    flash--;
    int k = flash > 10 ? 100 : flash > 7 ? 30 : flash > 4 ? 60 : flash * 6; /* a double flicker, fading */
    for (int i = P_SKY; i < P_SKY + 63; i++)
        for (int c = 0; c < 3; c++) p[i][c] = (uint8_t)clampi(p[i][c] + k * (c == 2 ? 6 : 5) / 8, 0, 255);
    if (flash == 4) bolt_draw(0);
}

/* the palette this frame: the sea rolls, fires and windows flicker, lightning */
static void palette_frame(void) {
    static uint8_t p[256][3];
    memcpy(p, pal, sizeof p);
    int shift = (int)(frame_no / 3) & 31;
    for (int i = 0; i < 32; i++) memcpy(p[P_SEA + i], pal[P_SEA + ((i + shift) & 31)], 3);
    int f = 90 + (int)(rnd() % 30) - (int)(rnd() % 30) / 2;
    for (int i = P_FIRE; i < P_FIRE + 16; i++)
        for (int c = 0; c < 3; c++) p[i][c] = (uint8_t)clampi(pal[i][c] * f / 100, 0, 255);
    for (int i = 0; i < 8; i++) {
        int v = 160 + (int)((lattice((int)frame_no / 4 + i * 31, i) * 95) >> 8);
        p[P_WINDOW + i][0] = (uint8_t)v, p[P_WINDOW + i][1] = (uint8_t)(v * 2 / 3), p[P_WINDOW + i][2] = (uint8_t)(v / 4);
    }
    lightning_frame(p);
    show_palette(p);
}

/* ---- the screens ---- */

static void footer(void) {
    char line[96];
    unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    unsigned psram = sys / ((qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB);
    unsigned flash_mhz = sys / ((qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB);
    snprintf(line, sizeof line, "Warcraft II (c) 1995-97 Blizzard   RP2350: CPU %u MHz, PSRAM %u MHz, flash %u MHz", sys, psram,
             flash_mhz);
    rect(0, 450, W, H, P_DARK);
    rect(0, 450, W, 451, P_FRAME + 1);
    text1_centre(456, line, T_DIM);
    text1_centre(468, "Port (c) 2026 Mikhail Matveev, rh1.tech   github.com/rh1tech/frank-war2", T_HI);
}

static void screen(const char *bar) {
    if (!bg) bg = psram_malloc((size_t)W * H);
    if (!panel_bg) panel_bg = psram_malloc((size_t)(PX1 - PX0) * (PY1 - PY0));
    /* without the copy (memory short, late in a game) it is drawn still */
    Video_SetOverlay(NULL, 0);
    Video_HoldBlack(true); /* not seen while it is drawn */
    make_palette();
    show_palette(pal);
    memset(pc_frame, 0, sizeof pc_frame);
    sky();
    fires();
    sea();
    cliffs();
    title_blit(TITLE_Y0, &title_main[0][0], TITLE_MAIN_W, TITLE_MAIN_H, P_GOLD);
    title_blit(TITLE_Y0 + TITLE_MAIN_H - 8, &title_sub[0][0], TITLE_SUB_W, TITLE_SUB_H, P_RED);
    panel(bar);
    footer();
    for (int i = 0; i < EMBERS; i++) ember_spawn(i), embers[i].ox = -1, embers[i].life = (int8_t)(rnd() % 120);
    glint = -9999, flash = 0;
    shell_active = true;
    Video_HoldBlack(false);
}

void shell_welcome(void) {
    screen(NULL);
    shown_us = time_us_32();
}

void shell_error(const char *title, const char *hint) {
    screen(title);
    if (hint) log_text(T_HI, hint), log_text(T_HI, "\n");
}

void shell_release(void) {
    if (!shell_active) return;
    shell_active = false;
    memset(pc_frame, 0, sizeof pc_frame);
    psram_free(bg), psram_free(panel_bg); /* the game's memory now */
    bg = panel_bg = NULL;
}

void shell_handover(void) { shell_release(); }

/* one frame of movement (at most 60 a second, so it can be called from long loops too) */
void shell_tick(void) {
    if (!shell_active || !bg) return;
    uint32_t now = time_us_32();
    if (now - last_tick_us < 16000) return;
    last_tick_us = now, frame_no++;
    embers_frame();
    glint_frame();
    palette_frame();
}

uint32_t shell_shown_ms(void) { return (time_us_32() - shown_us) / 1000u; }

static void vlog(uint8_t ink, const char *fmt, va_list ap) {
    char buf[256];
    vsnprintf(buf, sizeof buf, fmt, ap);
    fputs(buf, stdout);
    log_text(ink, buf);
}

#define SHELL_PRINT(name, ink)        \
    void name(const char *fmt, ...) { \
        va_list ap;                   \
        va_start(ap, fmt);            \
        vlog(ink, fmt, ap);           \
        va_end(ap);                   \
    }
SHELL_PRINT(shell_printf, T_TEXT)
SHELL_PRINT(shell_highlight, T_HI)
SHELL_PRINT(shell_errorf, T_ERR)
SHELL_PRINT(shell_dim, T_DIM)

/* the PSX shell's settings page: not on this screen */
uint16_t *shell_hires(void) { return NULL; }
void shell_show(void) {}
