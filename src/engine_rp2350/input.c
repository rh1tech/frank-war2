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

/*
 * the engine on the board: the USB keyboard and mouse as the
 * interface's input, and scripted input from the
 * development console for unattended tests.
 */
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "render.h"
#include "usbhid.h"

/* HID usage ids (keyboard page) */
enum { K_A = 0x04, K_Z = 0x1D, K_ENTER = 0x28, K_ESC = 0x29, K_TAB = 0x2B, K_SPACE = 0x2C, K_F1 = 0x3A, K_F2 = 0x3B,
       K_F3 = 0x3C, K_F10 = 0x43, K_F12 = 0x45, K_HOME = 0x4A,
       K_RIGHT = 0x4F, K_LEFT = 0x50, K_DOWN = 0x51, K_UP = 0x52, K_KP_ENTER = 0x58 };
#define SHIFT_BITS 0x22
#define CTRL_BITS 0x11

extern int w2_view_all;

static int mx = W2_SCREEN_W / 2, my = W2_SCREEN_H / 2, buttons, frame;
static char script[512];
static int script_base = -1;

void board_input_script(const char *s) {
    strncpy(script, s, sizeof script - 1);
    script[sizeof script - 1] = 0;
    script_base = frame;
}

static void scripted(w2_ui_input *in) {
    if (script_base < 0) return;
    int now = frame - script_base, last = 0;
    for (const char *p = script; p && *p;) {
        int at = 0, a = 0, b = 0, c = 0, d = 0;
        char what[8] = {0};
        if (sscanf(p, "%d:%7[a-z] %d,%d,%d,%d", &at, what, &a, &b, &c, &d) >= 2) {
            if (at > last) last = at;
            if (at == now) {
                if (!strcmp(what, "key")) in->key = a;
                if (!strcmp(what, "down")) in->scroll_y = 1;
                if (!strcmp(what, "up")) in->scroll_y = -1;
                if (!strcmp(what, "east")) in->scroll_x = 1;
                if (!strcmp(what, "west")) in->scroll_x = -1;
                if (!strcmp(what, "left")) mx = in->mx = a, my = in->my = b, in->left_down = in->left_up = 1;
                if (!strcmp(what, "right")) mx = in->mx = a, my = in->my = b, in->right_down = 1;
                if (!strcmp(what, "move")) mx = in->mx = a, my = in->my = b;
            }
        }
        p = strchr(p, ';');
        if (p) p++;
    }
    if (now > last) script_base = -1;
}

void board_input(w2_ui_input *in) {
    memset(in, 0, sizeof *in);
    frame++;
    uint8_t code;
    int down;
    usbhid_keyboard_state_t ks;
    usbhid_get_keyboard_state(&ks);
    in->shift = (ks.modifier & SHIFT_BITS) != 0;
    in->ctrl = (ks.modifier & CTRL_BITS) != 0;
    while (usbhid_get_key_action(&code, &down)) {
        if (!down) continue;
        if (code >= K_A && code <= K_Z) in->key = 'a' + (code - K_A);
        else if (code == K_ENTER || code == K_KP_ENTER) in->key = W2_KEY_ENTER;
        else if (code == K_ESC) in->key = W2_KEY_ESC;
        else if (code == K_TAB) in->key = '\t';
        else if (code == K_F10) in->key = W2_KEY_MENU;
        else if (code == K_SPACE) in->key = ' ';
        else if (code == 0x2A) in->key = 8; /* Backspace */
        else if (code >= K_F1 && code <= K_F3) in->key = W2_KEY_F1 + (code - K_F1);
        else if (code == K_HOME) in->key = W2_KEY_HOME;
        else if (code == K_F12) w2_view_all = !w2_view_all;
        else if (code == K_LEFT) in->scroll_x = -1;
        else if (code == K_RIGHT) in->scroll_x = 1;
        else if (code == K_UP) in->scroll_y = -1;
        else if (code == K_DOWN) in->scroll_y = 1;
    }
    usbhid_mouse_state_t ms;
    usbhid_get_mouse_state(&ms);
    mx += ms.dx, my += ms.dy;
    mx = mx < 0 ? 0 : mx >= W2_SCREEN_W ? W2_SCREEN_W - 1 : mx;
    my = my < 0 ? 0 : my >= W2_SCREEN_H ? W2_SCREEN_H - 1 : my;
    int now = ms.buttons & 7;
    if ((now & 4) && !(buttons & 4)) in->key = ' '; /* middle: Square */
    in->left_down = (now & 1) && !(buttons & 1);
    in->left_up = !(now & 1) && (buttons & 1);
    in->right_down = (now & 2) && !(buttons & 2);
    buttons = now;
    in->mx = mx, in->my = my;
    scripted(in);
}
