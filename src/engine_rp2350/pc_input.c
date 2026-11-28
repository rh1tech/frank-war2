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
 * the PC interface on the board: the USB keyboard and mouse, and scripted
 * input from the development console (the Mac front end's W2_FRONT_INPUT
 * form) for unattended tests.
 */
#include <stdio.h>
#include <string.h>

#include "pc_board.h"
#include "usbhid.h"

/* HID usage ids (keyboard page) */
enum { K_A = 0x04, K_Z = 0x1D, K_1 = 0x1E, K_0 = 0x27, K_ENTER = 0x28, K_ESC = 0x29, K_BACKSPACE = 0x2A, K_TAB = 0x2B,
       K_SPACE = 0x2C, K_MINUS = 0x2D, K_EQUAL = 0x2E, K_F1 = 0x3A, K_F12 = 0x45, K_PAUSE = 0x48, K_RIGHT = 0x4F,
       K_LEFT = 0x50, K_DOWN = 0x51, K_UP = 0x52, K_KP_MINUS = 0x56, K_KP_PLUS = 0x57, K_KP_ENTER = 0x58 };
#define SHIFT_BITS 0x22
#define CTRL_BITS 0x11
#define ALT_BITS 0x44

static int mx = PC_W / 2, my = PC_H / 2, buttons, frame;
/* HID counts per screen pixel, in 1/16, by mouse speed 1..10 (5: one count, one pixel) */
static const uint8_t mouse_div16[11] = {0, 48, 40, 32, 24, 16, 13, 11, 9, 7, 5};
static int div16 = 16, acc_x, acc_y;

void board_mouse_speed(int speed) { div16 = mouse_div16[speed < 1 ? 1 : speed > 10 ? 10 : speed]; }
static char script[512];
static int script_base = -1, held_left, drag_x = -1, drag_y;

void board_input_script(const char *s) {
    strncpy(script, s, sizeof script - 1);
    script[sizeof script - 1] = 0;
    script_base = frame;
}

static void scripted(pc_input *in) {
    if (script_base < 0) return;
    int now = frame - script_base, last = 0;
    if (drag_x >= 0) mx = in->mx = drag_x, my = in->my = drag_y, in->left_held = 1, drag_x = -1, held_left = 1;
    else if (held_left) in->left_up = 1, in->left_held = 0, held_left = 0;
    for (const char *p = script; p && *p;) {
        int at = 0, a = 0, b = 0, c = 0, d = 0;
        char what[8] = {0};
        if (sscanf(p, "%d:%7[a-z] %d,%d,%d,%d", &at, what, &a, &b, &c, &d) >= 2) {
            if (at > last) last = at;
            if (at == now) {
                if (!strcmp(what, "key")) in->key = a;
                if (!strcmp(what, "move")) mx = in->mx = a, my = in->my = b;
                if (!strcmp(what, "left")) mx = in->mx = a, my = in->my = b, in->left_down = in->left_held = 1, held_left = 1;
                if (!strcmp(what, "right")) mx = in->mx = a, my = in->my = b, in->right_down = 1;
                if (!strcmp(what, "drag")) mx = in->mx = a, my = in->my = b, in->left_down = in->left_held = 1, drag_x = c, drag_y = d;
                if (!strcmp(what, "shift")) in->shift = 1;
                if (!strcmp(what, "ctrl")) in->ctrl = 1;
            }
        }
        p = strchr(p, ';');
        if (p) p++;
    }
    if (now > last + 1) script_base = -1;
}

static int pressed(const usbhid_keyboard_state_t *ks, uint8_t code) {
    for (int i = 0; i < 6; i++)
        if (ks->keycode[i] == code) return 1;
    return 0;
}

void board_pc_input(pc_input *in) {
    int held = in->left_held;
    memset(in, 0, sizeof *in);
    in->left_held = held;
    frame++;
    uint8_t code;
    int down;
    usbhid_keyboard_state_t ks;
    usbhid_get_keyboard_state(&ks);
    in->shift = (ks.modifier & SHIFT_BITS) != 0;
    in->ctrl = (ks.modifier & CTRL_BITS) != 0;
    in->alt = (ks.modifier & ALT_BITS) != 0;
    in->arrow_x = pressed(&ks, K_RIGHT) - pressed(&ks, K_LEFT);
    in->arrow_y = pressed(&ks, K_DOWN) - pressed(&ks, K_UP);
    while (usbhid_get_key_action(&code, &down)) {
        if (!down || in->key) continue;
        if (code >= K_A && code <= K_Z) in->key = 'a' + (code - K_A);
        else if (code >= K_1 && code < K_0) in->key = '1' + (code - K_1);
        else if (code == K_0) in->key = '0';
        else if (code == K_ENTER || code == K_KP_ENTER) in->key = 13;
        else if (code == K_ESC) in->key = 27;
        else if (code == K_TAB) in->key = '\t';
        else if (code == K_SPACE) in->key = ' ';
        else if (code == K_BACKSPACE) in->key = 8;
        else if (code == K_MINUS || code == K_KP_MINUS) in->key = '-';
        else if (code == K_EQUAL || code == K_KP_PLUS) in->key = '+';
        else if (code == K_PAUSE) in->key = PC_KEY_PAUSE;
        else if (code >= K_F1 && code <= K_F12) in->key = PC_KEY_F1 + (code - K_F1);
    }
    usbhid_mouse_state_t ms;
    usbhid_get_mouse_state(&ms);
    acc_x += ms.dx * 16, acc_y -= ms.dy * 16; /* the driver's y points up */
    mx += acc_x / div16, my += acc_y / div16;
    acc_x %= div16, acc_y %= div16;
    mx = mx < 0 ? 0 : mx >= PC_W ? PC_W - 1 : mx;
    my = my < 0 ? 0 : my >= PC_H ? PC_H - 1 : my;
    int now = ms.buttons & 7;
    in->left_down = (now & 1) && !(buttons & 1);
    in->left_up = !(now & 1) && (buttons & 1);
    in->left_held = (now & 1) != 0;
    in->right_down = (now & 2) && !(buttons & 2);
    buttons = now;
    in->mx = mx, in->my = my;
    scripted(in);
}
