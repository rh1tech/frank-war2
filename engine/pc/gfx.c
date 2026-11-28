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

/* frank-war2 PC interface: the 8-bit picture, GRP sprites, bitmaps and text. */
#include "pc.h"

#include <stdlib.h>
#include <string.h>

#ifndef PC_FRAME_SECTION
#define PC_FRAME_SECTION
#endif
#ifndef PC_FAST
#define PC_FAST
#endif

PC_FRAME_SECTION uint8_t pc_frame[PC_H][PC_W] __attribute__((aligned(4)));
uint8_t (*pc_dst)[PC_W] = pc_frame;
uint8_t pc_palette[256][3];
uint32_t pc_palette_serial, pc_palette_base;
pc_rect pc_clip = {0, 0, PC_W, PC_H};

void pc_clip_all(void) { pc_clip = (pc_rect){0, 0, PC_W, PC_H}; }

/* the player colours: four shades each at 208 + 4p. Yellow's would be 236..239, but there the
 * tileset palettes hold browns and the shadow black that the sprites use, so yellow is drawn with
 * the palette's nearest colours instead */
#define PLAYER_BASE 208
#define YELLOW 7
static const uint8_t yellow[4][3] = {{252, 252, 72}, {228, 204, 40}, {204, 160, 16}, {180, 116, 0}};

void pc_set_palette(const uint8_t *vga, int first, int count) {
    for (int i = 0; i < count && first + i < 256; i++)
        for (int c = 0; c < 3; c++) {
            uint8_t v = vga[3 * i + c] & 63;
            pc_palette[first + i][c] = (uint8_t)(v << 2 | v >> 4);
        }
    pc_palette_serial++, pc_palette_base++;
}

/* the tilesets' colour cycling: the water's shades (38..47) and its glints (240..244, also on
 * ships' wakes and torpedoes) each turn by one entry, four times a second */
#define CYCLE_FRAMES 15
static const uint8_t cycles[2][2] = {{38, 47}, {240, 244}};

void pc_palette_cycle(void) {
    static unsigned frames;
    if (++frames < CYCLE_FRAMES) return;
    frames = 0;
    for (int r = 0; r < 2; r++) {
        int a = cycles[r][0], b = cycles[r][1];
        uint8_t first[3];
        memcpy(first, pc_palette[a], 3);
        memmove(pc_palette[a], pc_palette[a + 1], (size_t)(b - a) * 3);
        memcpy(pc_palette[b], first, 3);
    }
    pc_palette_serial++;
}

/* creator slot → colour: as the game shows them (slots 8..14 red, neutral yellow) */
static uint8_t remaps[8][256];
static uint32_t remaps_for = ~0u;

/* the entry nearest a colour, outside the player colours */
static uint8_t nearest_plain(const uint8_t rgb[3]) {
    long best = 1L << 30;
    uint8_t k = 1;
    for (int i = 1; i < 256; i++) {
        if (i >= PLAYER_BASE && i < PLAYER_BASE + 32) continue;
        long dr = pc_palette[i][0] - rgb[0], dg = pc_palette[i][1] - rgb[1], db = pc_palette[i][2] - rgb[2];
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best) best = d, k = (uint8_t)i;
    }
    return k;
}

const uint8_t *pc_player_remap(int slot) {
    if (remaps_for != pc_palette_base) {
        for (int p = 0; p < 8; p++) {
            for (int i = 0; i < 256; i++) remaps[p][i] = (uint8_t)i;
            for (int i = 0; i < 4; i++)
                remaps[p][PLAYER_BASE + i] = p == YELLOW ? nearest_plain(yellow[i]) : (uint8_t)(PLAYER_BASE + 4 * p + i);
        }
        remaps_for = pc_palette_base;
    }
    slot &= 15;
    return remaps[slot < 8 ? slot : slot == 15 ? 7 : 0];
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned le16(const uint8_t *p) { return p[0] | p[1] << 8; }

int pc_grp_init(pc_grp *g, const uint8_t *data, uint32_t size) {
    memset(g, 0, sizeof *g);
    if (!data || size < 6) return -1;
    g->data = data, g->size = size;
    g->frames = (uint16_t)le16(data), g->w = (uint16_t)le16(data + 2), g->h = (uint16_t)le16(data + 4);
    if (6 + 8u * g->frames > size) return -1;
    /* raw frames: each frame's bytes run exactly to the next distinct offset (or the end) */
    int raw = g->frames > 0;
    for (unsigned f = 0; f < g->frames && raw; f++) {
        const uint8_t *r = data + 6 + 8 * f;
        uint32_t at = le32(r + 4), end = size;
        for (unsigned k = 0; k < g->frames; k++) {
            uint32_t o = le32(data + 6 + 8 * k + 4);
            if (o > at && o < end) end = o;
        }
        if (at + (uint32_t)r[2] * r[3] != end) raw = 0;
    }
    g->raw = (uint8_t)raw;
    return 0;
}

/* one RLE line of w pixels into dst (pixel 0 at dst[0], going right, or left when mirrored),
 * only pixels lo..hi-1 of the line drawn */
static PC_FAST void rle_line(const uint8_t *p, int w, uint8_t *dst, int lo, int hi, int dir, const uint8_t *remap) {
    int c = 0;
    while (c < w) {
        unsigned b = *p++;
        if (b & 0x80) {
            c += b & 0x7F;
            continue;
        }
        int n = b & 0x40 ? (int)(b & 0x3F) : (int)b;
        int a = c < lo ? lo : c, e = c + n > hi ? hi : c + n;
        if (b & 0x40) {
            uint8_t v = remap ? remap[*p] : *p;
            for (int k = a; k < e; k++) dst[k * dir] = v;
            p++;
        } else {
            const uint8_t *s = p + (a - c);
            if (remap)
                for (int k = a; k < e; k++) dst[k * dir] = remap[*s++];
            else if (dir > 0 && e > a)
                memcpy(dst + a, s, (size_t)(e - a));
            else
                for (int k = a; k < e; k++) dst[k * dir] = *s++;
            p += n;
        }
        c += n;
        if (c >= hi) return;
    }
}

static PC_FAST void blit(const pc_grp *g, int f, int x, int y, int mirror, const uint8_t *remap, int dither) {
    if (f < 0 || f >= g->frames) return;
    const uint8_t *r = g->data + 6 + 8 * f;
    int fx = r[0], fy = r[1], fw = r[2], fh = r[3];
    uint32_t at = le32(r + 4);
    if (at >= g->size) return;
    int left = x + (mirror ? g->w - fx - fw : fx), top = y + fy;
    if (left >= pc_clip.x1 || top >= pc_clip.y1 || left + fw <= pc_clip.x0 || top + fh <= pc_clip.y0) return;
    int r0 = top < pc_clip.y0 ? pc_clip.y0 - top : 0, r1 = top + fh > pc_clip.y1 ? pc_clip.y1 - top : fh;
    /* the drawn part of a line, in line pixels */
    int lo = left < pc_clip.x0 ? pc_clip.x0 - left : 0, hi = left + fw > pc_clip.x1 ? pc_clip.x1 - left : fw;
    if (mirror) { /* line pixel k lands at left + fw - 1 - k */
        int l2 = fw - hi, h2 = fw - lo;
        lo = l2, hi = h2;
    }
    const uint8_t *frame = g->data + at;
    for (int row = r0; row < r1; row++) {
        uint8_t *dst = &pc_dst[top + row][left];
        if (g->raw) {
            const uint8_t *s = frame + row * fw;
            for (int k = lo; k < hi; k++) {
                int px = mirror ? fw - 1 - k : k;
                if (!dither || !((left + px + top + row) & 1)) dst[px] = remap ? remap[s[k]] : s[k];
            }
            continue;
        }
        const uint8_t *line = frame + le16(frame + 2 * row);
        if (dither) { /* the line decoded, then every other opaque pixel */
            uint8_t tmp[256], seen[256];
            if (fw > 256) continue;
            memset(seen, 0, (size_t)fw);
            for (int c = 0; c < fw;) {
                unsigned b = *line++;
                if (b & 0x80) {
                    c += b & 0x7F;
                    continue;
                }
                int n = b & 0x40 ? (int)(b & 0x3F) : (int)b;
                for (int k = 0; k < n && c + k < fw; k++) tmp[c + k] = b & 0x40 ? *line : line[k], seen[c + k] = 1;
                line += b & 0x40 ? 1 : n;
                c += n;
            }
            for (int k = lo; k < hi; k++) {
                int px = mirror ? fw - 1 - k : k;
                if (seen[k] && !((left + px + top + row) & 1)) dst[px] = remap ? remap[tmp[k]] : tmp[k];
            }
            continue;
        }
        if (mirror)
            rle_line(line, fw, dst + fw - 1, lo, hi, -1, remap);
        else
            rle_line(line, fw, dst, lo, hi, 1, remap);
    }
}

void pc_blit(const pc_grp *g, int f, int x, int y, int mirror, const uint8_t *remap) { blit(g, f, x, y, mirror, remap, 0); }
void pc_blit_dither(const pc_grp *g, int f, int x, int y, const uint8_t *remap) { blit(g, f, x, y, 0, remap, 1); }

void pc_fill(int x, int y, int w, int h, uint8_t c) {
    int x0 = x < pc_clip.x0 ? pc_clip.x0 : x, y0 = y < pc_clip.y0 ? pc_clip.y0 : y;
    int x1 = x + w > pc_clip.x1 ? pc_clip.x1 : x + w, y1 = y + h > pc_clip.y1 ? pc_clip.y1 : y + h;
    for (int r = y0; r < y1; r++)
        if (x1 > x0) memset(&pc_dst[r][x0], c, (size_t)(x1 - x0));
}

void pc_box(int x, int y, int w, int h, uint8_t c) {
    pc_fill(x, y, w, 1, c), pc_fill(x, y + h - 1, w, 1, c);
    pc_fill(x, y, 1, h, c), pc_fill(x + w - 1, y, 1, h, c);
}

void pc_bitmap(const uint8_t *bmp, int x, int y) {
    if (!bmp) return;
    int w = (int)le16(bmp), h = (int)le16(bmp + 2);
    const uint8_t *s = bmp + 4;
    for (int r = 0; r < h; r++) {
        int yy = y + r;
        if (yy < pc_clip.y0 || yy >= pc_clip.y1) continue;
        int a = x < pc_clip.x0 ? pc_clip.x0 - x : 0, b = x + w > pc_clip.x1 ? pc_clip.x1 - x : w;
        if (b > a) memcpy(&pc_dst[yy][x + a], s + r * w + a, (size_t)(b - a));
    }
}

/* the same, each pixel through `remap` (a picture made for another palette) */
void pc_bitmap_remap(const uint8_t *bmp, int x, int y, const uint8_t *remap) {
    if (!bmp) return;
    int w = (int)le16(bmp), h = (int)le16(bmp + 2);
    const uint8_t *s = bmp + 4;
    for (int r = 0; r < h; r++) {
        int yy = y + r;
        if (yy < pc_clip.y0 || yy >= pc_clip.y1) continue;
        int a = x < pc_clip.x0 ? pc_clip.x0 - x : 0, b = x + w > pc_clip.x1 ? pc_clip.x1 - x : w;
        for (int q = a; q < b; q++) pc_dst[yy][x + q] = remap[s[r * w + q]];
    }
}

/* ---- text ---- */

pc_font pc_fonts[PC_FONTS];
#define FONT_ENTRY 279

int pc_fonts_load(void) {
    for (int k = 0; k < PC_FONTS; k++) {
        if (pc_fonts[k].data) continue;
        uint32_t n;
        uint8_t *d = pc_dat_load(PC_MAIN, FONT_ENTRY + (unsigned)k, &n);
        if (!d || n < 8 || memcmp(d, "FONT", 4)) {
            free(d);
            return -1;
        }
        pc_fonts[k] = (pc_font){d, d[4], d[5], d[7]};
    }
    return 0;
}

/* the font's colour codes 0..6 per ink (1 light, 2 body, 4 middle, 5 shadow), as RGB; each is
 * shown as the nearest entry of the palette in use */
static const uint8_t ink_rgb[PC_INKS][7][3] = {
    [PC_INK_WHITE] = {{0, 0, 0}, {255, 255, 255}, {232, 232, 232}, {200, 200, 200}, {176, 176, 176}, {0, 0, 0}, {140, 140, 140}},
    [PC_INK_YELLOW] = {{0, 0, 0}, {255, 252, 160}, {252, 220, 40}, {220, 180, 24}, {196, 152, 16}, {0, 0, 0}, {150, 110, 8}},
    [PC_INK_GREY] = {{0, 0, 0}, {190, 190, 190}, {150, 150, 150}, {130, 130, 130}, {120, 120, 120}, {0, 0, 0}, {100, 100, 100}},
    [PC_INK_RED] = {{0, 0, 0}, {255, 120, 100}, {228, 24, 16}, {180, 16, 8}, {160, 8, 4}, {0, 0, 0}, {120, 0, 0}},
};
static uint8_t inks[PC_INKS][8];
static uint8_t nearest(const uint8_t rgb[3]);
static uint8_t nearest_above0(const uint8_t rgb[3]);
static uint32_t inks_for = ~0u;

/* colour i of another palette (6-bit VGA values) as the nearest entry of the one shown; one table
 * per caller's slot, made again when the palette changes */
const uint8_t *pc_remap_from(const uint8_t *vga, int slot) {
    static uint8_t table[4][256];
    static uint32_t made[4] = {~0u, ~0u, ~0u, ~0u};
    static const uint8_t *from[4];
    slot &= 3;
    if (made[slot] != pc_palette_base || from[slot] != vga) {
        for (int i = 0; i < 256; i++) {
            uint8_t rgb[3];
            for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)((vga[3 * i + c] & 63) << 2 | (vga[3 * i + c] & 63) >> 4);
            /* the same colour at the same place stays */
            table[slot][i] = pc_palette[i][0] == rgb[0] && pc_palette[i][1] == rgb[1] && pc_palette[i][2] == rgb[2]
                                 ? (uint8_t)i
                                 : nearest(rgb);
            if (!table[slot][i] && i) table[slot][i] = nearest_above0(rgb); /* 0 is transparent to sprites */
        }
        made[slot] = pc_palette_base, from[slot] = vga;
    }
    return table[slot];
}

uint8_t pc_nearest(int r, int g, int b) {
    const uint8_t rgb[3] = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
    return nearest(rgb);
}

static uint8_t nearest_above0(const uint8_t rgb[3]) {
    long best = 1L << 30;
    uint8_t k = 1;
    for (int i = 1; i < 256; i++) {
        long dr = pc_palette[i][0] - rgb[0], dg = pc_palette[i][1] - rgb[1], db = pc_palette[i][2] - rgb[2];
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best) best = d, k = (uint8_t)i;
    }
    return k;
}

static uint8_t nearest(const uint8_t rgb[3]) {
    long best = 1L << 30;
    uint8_t k = 0;
    for (int i = 0; i < 256; i++) {
        long dr = pc_palette[i][0] - rgb[0], dg = pc_palette[i][1] - rgb[1], db = pc_palette[i][2] - rgb[2];
        long d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < best) best = d, k = (uint8_t)i;
    }
    return k;
}

static void match_inks(void) {
    if (inks_for == pc_palette_base) return;
    for (int k = 0; k < PC_INKS; k++)
        for (int c = 0; c < 7; c++) inks[k][c] = nearest(ink_rgb[k][c]);
    inks_for = pc_palette_base;
}

static const uint8_t *glyph(const pc_font *f, unsigned ch) {
    if (ch < f->first || ch > f->last) return NULL;
    uint32_t o = le32(f->data + 8 + 4 * (ch - f->first));
    return o ? f->data + o : NULL;
}

int pc_text_width(int font, const char *s) {
    const pc_font *f = &pc_fonts[font];
    int w = 0;
    if (!f->data) return 0;
    for (; *s; s++) {
        unsigned ch = (uint8_t)*s;
        if (ch < 32) continue;
        const uint8_t *g = glyph(f, ch);
        w += g ? g[0] + 1 : f->height / 2;
    }
    return w;
}

int pc_text(int font, int x, int y, const char *s, int ink) {
    const pc_font *f = &pc_fonts[font];
    if (!f->data) return x;
    match_inks();
    const uint8_t *colour = inks[ink % PC_INKS];
    for (; *s; s++) {
        unsigned ch = (uint8_t)*s;
        if (ch < 32) continue;
        const uint8_t *g = glyph(f, ch);
        if (!g) {
            x += f->height / 2;
            continue;
        }
        int gw = g[0], gh = g[1], gx = g[2], gy = g[3], n = 0, total = gw * gh;
        const uint8_t *p = g + 4;
        while (n < total) {
            unsigned b = *p++;
            n += (int)(b >> 3);
            if (n >= total) break;
            int px = x + gx + n % gw, py = y + gy + n / gw;
            if (px >= pc_clip.x0 && px < pc_clip.x1 && py >= pc_clip.y0 && py < pc_clip.y1)
                pc_dst[py][px] = colour[b & 7];
            n++;
        }
        x += gw + 1;
    }
    return x;
}
