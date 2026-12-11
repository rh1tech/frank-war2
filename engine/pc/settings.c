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

/* frank-war2 PC interface: the board's settings window (F12, as frank-war1's):
 * sound output (HDMI or the I2S DAC), volume, sound effects, music, mouse
 * speed, restart; kept in frank.cfg next to the saved games' folder. Drawn as
 * one of the game's dialogs over whatever is on screen; the game waits. */
#include "pcmenu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the I2S DAC by default: with the sound off HDMI the picture is plain DVI,
 * which every monitor shows (a board without a DAC plays on HDMI anyway) */
pc_settings_t pc_settings = {0, 10, 1, 1, 5};
static const pc_settings_t defaults = {0, 10, 1, 1, 5};
void (*pc_settings_apply)(void);
void (*pc_restart)(void);
int pc_settings_no_output;

static void path(char *out, size_t n) {
    const char *d = getenv("W2_CONFIG");
    snprintf(out, n, "%s", d ? d : "/war2/frank.cfg");
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void pc_settings_load(void) {
    char p[256], line[80];
    path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            int v;
            if (!strncmp(line, "output=", 7)) pc_settings.output = strncmp(line + 7, "i2s", 3) != 0;
            if (sscanf(line, "volume=%d", &v) == 1) pc_settings.volume = clampi(v, 0, 10);
            if (sscanf(line, "sound=%d", &v) == 1) pc_settings.sound = v != 0;
            if (sscanf(line, "music=%d", &v) == 1) pc_settings.music = v != 0;
            if (sscanf(line, "mouse=%d", &v) == 1) pc_settings.mouse = clampi(v, 1, 10);
        }
        fclose(f);
    }
    if (pc_settings_apply) pc_settings_apply();
}

static void save(void) {
    char p[256];
    path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "# FRANK War2 settings (F12)\noutput=%s\nvolume=%d\nsound=%d\nmusic=%d\nmouse=%d\n",
            pc_settings.output ? "hdmi" : "i2s", pc_settings.volume, pc_settings.sound, pc_settings.music,
            pc_settings.mouse);
    fclose(f);
}

void pc_settings_save(void) { save(); }

/* ---- the window ---- */

static pc_settings_t before;
static int confirming, closed, centre_x = 320;

void pc_settings_open(int cx) {
    before = pc_settings, confirming = 0, closed = 0, centre_x = cx;
}

int pc_settings_closed(void) { return closed; }

static void changed(void) {
    if (pc_settings_apply) pc_settings_apply();
}

static void close_window(void) {
    if (memcmp(&before, &pc_settings, sizeof before)) save();
    closed = 1;
}

void pc_settings_screen(void) {
    static const char *const outputs[2] = {"I2S DAC", "HDMI"}, *const onoff[2] = {"Off", "On"};
    char s[32];
    int cx = centre_x, x = cx - 160, w = 200, vx = cx - 30;
    pcm_dialog(PCM_DLG_BIG, cx, 240);
    pcm_text(PC_FONT_MEDIUM, cx, 76, "Settings", PC_INK_YELLOW, 1);
    if (confirming) {
        pcm_text(PC_FONT_GAME, cx, 200, "Restart the board?", PC_INK_YELLOW, 1);
        if (pcm_button(30, cx - 116, 240, PCM_MEDIUM, "y\x04" "Y\x01" "es", 1) && pc_restart) close_window(), pc_restart();
        if (pcm_button(31, cx + 10, 240, PCM_MEDIUM, "n\x04N\x01o", 1) || pcm_button(32, -500, -500, PCM_SMALL, "\x10", 1))
            confirming = 0;
        return;
    }
    if (!pc_settings_no_output) {
        pcm_text(PC_FONT_GAME, x, 112, "Sound output", PC_INK_YELLOW, 0);
        if (pcm_choice(1, vx, 108, w, outputs[pc_settings.output], &pc_settings.output, 2)) changed();
    }
    pcm_text(PC_FONT_GAME, x, 148, "Volume", PC_INK_YELLOW, 0);
    if (pcm_slider(3, vx + 20, 146, &pc_settings.volume, 10)) changed();
    snprintf(s, sizeof s, "%d%%", pc_settings.volume * 10);
    pcm_text(PC_FONT_SMALL, vx + 196, 152, s, PC_INK_WHITE, 0);
    pcm_text(PC_FONT_GAME, x, 184, "Sound effects", PC_INK_YELLOW, 0);
    if (pcm_choice(4, vx, 180, w, onoff[pc_settings.sound], &pc_settings.sound, 2)) changed();
    pcm_text(PC_FONT_GAME, x, 220, "Music", PC_INK_YELLOW, 0);
    if (pcm_choice(6, vx, 216, w, onoff[pc_settings.music], &pc_settings.music, 2)) changed();
    pcm_text(PC_FONT_GAME, x, 256, "Mouse speed", PC_INK_YELLOW, 0);
    int m = pc_settings.mouse - 1;
    if (pcm_slider(8, vx + 20, 254, &m, 9)) pc_settings.mouse = m + 1, changed();
    snprintf(s, sizeof s, "%d", pc_settings.mouse);
    pcm_text(PC_FONT_SMALL, vx + 196, 260, s, PC_INK_WHITE, 0);
    if (pcm_button(10, cx - 160, 300, PCM_SMALL, "d\x04" "D\x01" "efaults", 1)) pc_settings = defaults, changed();
    if (pc_restart && pcm_button(11, cx - 40, 300, PCM_SMALL, "r\x04" "R\x01" "estart", 1)) confirming = 1;
    if (pcm_button(12, cx + 80, 300, PCM_SMALL, "\x10" "Return", 1) || pcm_button(13, -500, -500, PCM_SMALL, "\x1F", 1))
        close_window();
    pcm_text(PC_FONT_SMALL, cx, 340, "F12 or Esc: close", PC_INK_GREY, 1);
}
