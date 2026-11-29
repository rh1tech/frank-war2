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

/* frank-war2 PC interface: the menus' parts. A screen is a function that
 * places its parts; each frame it runs once to find what the mouse and keys
 * do (nothing drawn), and only when something it shows changed, once more
 * to draw into a back buffer, which is then copied to the screen in one go.
 * The buttons, check boxes and sliders are the PC CD's (REZDAT 0 human, 1
 * orc); the labels are the game's strings: the first byte the hotkey,
 * 0x04 .. 0x01 the highlighted letter. */
#include "pcmenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *buttons_data[2];
static uint8_t menu_pal[768]; /* the buttons' own colours: the menus' palette (REZDAT 14) */
static pc_grp buttons[2];
static int style;          /* 0 human, 1 orc */
static int drawing;        /* the draw pass */
static int hover, pressed = -1, activated = -1, hot_id;
static uint32_t sign, shown_sign;
static const pc_input *in;
static uint8_t (*back)[PC_W];
static void (*under)(void); /* draws what is under the dialogs (the game), or NULL */

/* frames of each button size: disabled, normal, pressed */
static const struct { uint8_t w, h, first; } sizes[PCM_SIZES] = {
    [PCM_SMALL] = {80, 20, 6}, [PCM_MENU] = {128, 20, 3}, [PCM_MEDIUM] = {106, 28, 9},
    [PCM_WIDE] = {164, 28, 12}, [PCM_LARGE] = {224, 28, 15},
};
enum { F_RADIO_OFF = 18, F_RADIO_ON = 19, F_CHECK_OFF = 23, F_CHECK_ON = 25, F_SLIDER = 43, F_KNOB = 40,
       F_LEFT = 34, F_RIGHT = 38 };

int pcm_load(void) {
    for (int r = 0; r < 2; r++) {
        if (buttons_data[r]) continue;
        uint32_t n;
        buttons_data[r] = pc_dat_load(PC_REZ, (unsigned)r, &n);
        if (!buttons_data[r] || pc_grp_init(&buttons[r], buttons_data[r], n)) return -1;
        buttons[r].raw = 1;
    }
    uint8_t *p = pc_dat_load(PC_REZ, 14, NULL);
    if (p) memcpy(menu_pal, p, sizeof menu_pal), free(p);
    if (!back) back = malloc((size_t)PC_W * PC_H);
    return back && !pc_cursors_load() ? 0 : -1;
}

void pcm_style(int race) { style = race & 1; }
int pcm_cursor_race(void) { return style; }

static uint32_t mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
void pcm_note(uint32_t v) { sign = mix(sign, v); }

/* ---- a frame ---- */

static int fresh; /* a new screen: the click or key that opened it ends before it counts */

int pcm_frame(const pc_input *input, void (*screen)(void)) {
    static pc_input quiet;
    in = input;
    if (fresh) {
        quiet = *input;
        quiet.left_down = quiet.left_up = quiet.right_down = 0, quiet.key = 0;
        in = &quiet, fresh = 0, pressed = -1;
    }
    drawing = 0, hover = -1, activated = -1, hot_id = 0, sign = 2166136261u;
    screen();
    if (in->left_up) pressed = -1;
    pcm_note((uint32_t)hover), pcm_note((uint32_t)pressed);
    return activated;
}

void pcm_under(void (*draw)(void)) { under = draw; }

void pcm_refresh(void) { shown_sign = 0, fresh = 1, pressed = -1; }

void pcm_draw(void (*screen)(void)) {
    if (sign == shown_sign || !back) return;
    shown_sign = sign;
    drawing = 1;
    pc_dst = back;
    pc_clip_all();
    if (under) under(), pc_clip_all();
    screen();
    pc_dst = pc_frame;
    drawing = 0;
    if (pc_before_view) pc_before_view(); /* the platform's moment: the copy then outruns the scan */
    memcpy(pc_frame, back, (size_t)PC_W * PC_H);
}

int pcm_drawing(void) { return drawing; }

/* the buttons' colours in the palette shown */
static const uint8_t *art_remap(void) { return pc_remap_from(menu_pal, 1); }

/* ---- parts ---- */

static int over(int x, int y, int w, int h) { return in->mx >= x && in->my >= y && in->mx < x + w && in->my < y + h; }

/* a label's hotkey: its first byte, a letter (lower case) or one of the function-key codes */
static int hotkey_of(const char *label) {
    int c = (unsigned char)label[0];
    if (c >= 'A' && c <= 'Z') return c + 32;
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) return c;
    switch (c) {
    case 0x0D: return 13;
    case 0x10: return 27;
    case 0x14: return PC_KEY_F1;
    case 0x18: return PC_KEY_F1 + 4;
    case 0x1A: return PC_KEY_F1 + 6;
    case 0x1B: return PC_KEY_F1 + 7;
    case 0x1C: return PC_KEY_F1 + 8;
    case 0x1D: return PC_KEY_F10;
    case 0x1E: return PC_KEY_F1 + 10;
    case 0x1F: return PC_KEY_F1 + 11;
    }
    return 0;
}

/* the label starts with a hotkey byte: a control code, or a letter when the label marks its
 * highlighted letter (0x04); "Continue" is all text */
static int has_hotkey_byte(const char *label) {
    unsigned c = (unsigned char)label[0];
    return c && (c < 32 || strchr(label, 4) != NULL);
}

/* a label as shown: the hotkey byte dropped, the highlighted letter in the light ink */
int pcm_label_width(int font, const char *label) {
    char s[96];
    int n = 0;
    for (const char *p = label + has_hotkey_byte(label); *p && n < 95; p++)
        if ((unsigned char)*p >= 32) s[n++] = *p;
    s[n] = 0;
    return pc_text_width(font, s);
}

void pcm_label(int font, int x, int y, const char *label, int ink, int light) {
    if (!drawing) return;
    int cur = ink;
    char one[2] = {0, 0};
    for (const char *p = label + has_hotkey_byte(label); *p; p++) {
        unsigned c = (unsigned char)*p;
        if (c == 4) cur = light;
        else if (c < 32) cur = ink;
        else one[0] = (char)c, x = pc_text(font, x, y, one, cur);
    }
}

void pcm_text(int font, int x, int y, const char *s, int ink, int align) {
    pcm_note((uint32_t)x), pcm_note((uint32_t)y);
    for (const char *p = s; *p; p++) pcm_note((unsigned char)*p);
    if (!drawing) return;
    int w = align ? pc_text_width(font, s) : 0;
    pc_text(font, x - (align > 0 ? w / 2 : align < 0 ? w : 0), y, s, ink);
}

int pcm_button(int id, int x, int y, int size, const char *label, int enabled) {
    int w = sizes[size].w, h = sizes[size].h;
    int on = enabled && over(x, y, w, h);
    if (on) hover = id;
    if (on && in->left_down) pressed = id;
    int act = 0;
    if (enabled && in->left_up && pressed == id && on) act = 1;
    int k = hotkey_of(label);
    if (enabled && k && in->key == k && !hot_id) act = 1, hot_id = id;
    if (act) activated = id;
    pcm_note((uint32_t)id * 7 + (uint32_t)enabled);
    if (drawing) {
        int frame = sizes[size].first + (!enabled ? 0 : pressed == id && on ? 2 : 1);
        pc_blit(&buttons[style], frame, x, y, 0, art_remap());
        int font = h >= 28 ? PC_FONT_MEDIUM : PC_FONT_GAME, dy = pressed == id && on ? 1 : 0;
        int tw = pcm_label_width(font, label);
        pcm_label(font, x + (w - tw) / 2 + dy, y + (h - pc_fonts[font].height) / 2 + dy, label,
                  enabled ? PC_INK_YELLOW : PC_INK_GREY, enabled ? PC_INK_WHITE : PC_INK_GREY);
    }
    return act;
}

int pcm_check(int id, int x, int y, const char *label, int *value) {
    int on = over(x, y, 20 + pcm_label_width(PC_FONT_GAME, label), 18);
    if (on) hover = id;
    if (on && in->left_down) pressed = id;
    int act = in->left_up && pressed == id && on;
    if (act) *value = !*value, activated = id;
    pcm_note((uint32_t)*value * 31 + (uint32_t)id);
    if (drawing) {
        pc_blit(&buttons[style], *value ? F_CHECK_ON : F_CHECK_OFF, x, y, 0, art_remap());
        pcm_label(PC_FONT_GAME, x + 24, y + 2, label, PC_INK_YELLOW, PC_INK_WHITE);
    }
    return act;
}

/* a slider 0..max over the bar's 172 pixels; returns 1 when moved */
int pcm_slider(int id, int x, int y, int *value, int max) {
    int on = over(x, y, 172, 19);
    if (on && in->left_down) pressed = id;
    int moved = 0;
    if (pressed == id && in->left_held) {
        int v = (in->mx - x - 18) * max / (172 - 36);
        v = v < 0 ? 0 : v > max ? max : v;
        if (v != *value) *value = v, moved = 1;
    }
    pcm_note((uint32_t)*value * 13 + (uint32_t)id);
    if (drawing) {
        pc_blit(&buttons[style], F_SLIDER, x - 20, y, 0, art_remap());
        pc_blit(&buttons[style], F_KNOB, x + 18 + (172 - 36) * *value / (max ? max : 1) - 8, y + 1, 0, art_remap());
    }
    return moved;
}

/* a choice among n: arrows either side of its text; returns 1 when changed */
int pcm_choice(int id, int x, int y, int w, const char *text, int *value, int n) {
    int changed = 0;
    if (over(x, y, 20, 20)) hover = id;
    if (over(x + w - 20, y, 20, 20)) hover = id + 1;
    if (in->left_down && over(x, y, 20, 20)) *value = (*value + n - 1) % n, changed = 1;
    if (in->left_down && over(x + w - 20, y, 20, 20)) *value = (*value + 1) % n, changed = 1;
    pcm_note((uint32_t)*value * 17 + (uint32_t)id);
    for (const char *p = text; *p; p++) pcm_note((unsigned char)*p);
    if (drawing) {
        pc_blit(&buttons[style], F_LEFT, x, y, 0, art_remap());
        pc_blit(&buttons[style], F_RIGHT, x + w - 20, y, 0, art_remap());
        int tw = pc_text_width(PC_FONT_GAME, text);
        pc_text(PC_FONT_GAME, x + (w - tw) / 2, y + 3, text, PC_INK_WHITE);
    }
    return changed;
}

/* ---- art ---- */

/* the last picture and dialog background, kept: a redraw (the mouse over a button) needs no
 * reading */
static struct {
    int file;
    unsigned k;
    uint8_t *data;
} kept[2] = {{-1, 0, NULL}, {-1, 0, NULL}};

static const uint8_t *keep(int slot, int file, unsigned k) {
    if (kept[slot].file != file || kept[slot].k != k || !kept[slot].data) {
        free(kept[slot].data);
        kept[slot].data = pc_dat_load(file, k, NULL), kept[slot].file = file, kept[slot].k = k;
    }
    return kept[slot].data;
}

/* the kept pictures let go (a game needs the memory) */
void pcm_forget(void) {
    for (int i = 0; i < 2; i++) free(kept[i].data), kept[i].data = NULL, kept[i].file = -1;
}

static uint8_t picture_pal[768];
static int picture_pal_file = -1;
static unsigned picture_pal_k;

/* a full-screen picture (an entry of a file) and its palette (another) */
void pcm_picture(int file, unsigned k, int pal_file, unsigned pal) {
    pcm_note(0x5000u + (unsigned)file * 1000u + k);
    if (!drawing) return;
    if (picture_pal_file != pal_file || picture_pal_k != pal) {
        uint8_t *p = pc_dat_load(pal_file, pal, NULL);
        if (p) memcpy(picture_pal, p, sizeof picture_pal), free(p), picture_pal_file = pal_file, picture_pal_k = pal;
    }
    if (picture_pal_file == pal_file && picture_pal_k == pal) pc_set_palette(picture_pal, 0, 256);
    const uint8_t *b = keep(0, file, k);
    if (b) pc_bitmap(b, 0, 0);
    else pc_fill(0, 0, PC_W, PC_H, 0); /* no memory for it: at least nothing stale */
}

/* the last picture's palette at level/256 of its brightness (a fade), shown at once */
void pcm_fade(int level) {
    if (picture_pal_file < 0) return;
    uint8_t p[768];
    level = level < 0 ? 0 : level > 256 ? 256 : level;
    for (int i = 0; i < 768; i++) p[i] = (uint8_t)((picture_pal[i] & 63) * level / 256);
    pc_set_palette(p, 0, 256);
}

/* a dialog's background, centred on (cx, cy): REZDAT 3..12 by size and race */
void pcm_dialog(int kind, int cx, int cy) {
    static const uint16_t first[5] = {3, 5, 7, 9, 11};
    pcm_note(0x6000u + (unsigned)kind);
    if (!drawing) return;
    const uint8_t *b = keep(1, PC_REZ, first[kind % 5] + (unsigned)style);
    if (!b) return;
    int w = b[0] | b[1] << 8, h = b[2] | b[3] << 8;
    pc_bitmap_remap(b, cx - w / 2, cy - h / 2, art_remap()); /* over a picture with its own palette too */
}

/* a word-wrapped text in a w-wide column from (x, y), lines `skip` and on; returns the line count */
int pcm_wrapped(int font, int x, int y, int w, const char *s, int ink, int skip, int max_lines) {
    char line[160];
    int lines = 0, lh = pc_fonts[font].height + 2;
    while (*s) {
        int n = 0, last_space = -1;
        while (s[n] && s[n] != '\n' && n < 159) {
            line[n] = s[n];
            line[n + 1] = 0;
            if (s[n] == ' ') last_space = n;
            if (pc_text_width(font, line) > w && last_space > 0) {
                n = last_space;
                break;
            }
            n++;
        }
        line[n] = 0;
        if (lines >= skip && lines - skip < max_lines) {
            pcm_text(font, x, y + (lines - skip) * lh, line, ink, 0);
        }
        lines++;
        s += n;
        if (*s == ' ' || *s == '\n') s++;
    }
    return lines;
}
