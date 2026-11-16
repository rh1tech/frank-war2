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

/* frank-war2 engine front end: the PSX auto-build and auto-upgrade: the done marks, the
 * checks run from the simulation's hooks, the waiting list and dialog 27
 *. */
#include "autobuild.h"
#include "host.h"
#include "hud.h"
#include "ids.h"
#include "menus.h"
#include "tables.h"
#include "training.h"
#include "voices.h"
#include "world.h"

#include <stdio.h>
#include <string.h>

#define EN_ENABLED 0x01
#define EN_BUILDING 0x02
#define EN_HOLD 0x80
#define UFB_MAKING 0x0010
#define TFB_CORPSE 0x00002000u
#define DONE_BITS 16
#define SOFT_CLICK 34
#define CLICK 56

int w2_auto_inhibit;
static int failed;    /* the failure mask */
static w2_unit *root; /* the waiting list */

int w2_auto_short_bit(int code) {
    switch (code) {
    case SHORT_GOLD: return 1;
    case SHORT_LUMBER: return 2;
    case SHORT_OIL: return 4;
    case SHORT_FOOD: return 8;
    }
    return 0;
}

static int making(const w2_unit *u) { return (u->uflags & UFB_MAKING) != 0; }
static int is_train(int card, int i) { return w2_card_kind(card, i) == KIND_TRAIN; }
static int is_upgrade(int card, int i) { return w2_card_kind(card, i) >= KIND_SPELL; }
static int corpse(const w2_unit *u) { return (w2_type_flags[u->type] & TFB_CORPSE) != 0; }

static void mark(w2_unit *b, int parm) {
    int c = b->type;
    for (int i = 0, n = w2_card_size(c); i < n && i < DONE_BITS; i++)
        if (is_upgrade(c, i) && w2_card_parm(c, i) == parm) {
            b->task.bldg.upgrades_done |= (uint16_t)(1u << i);
            return;
        }
}

int w2_auto_all_done(w2_unit *b) {
    int c = b->type;
    for (int i = 0, n = w2_card_size(c); i < n && i < DONE_BITS; i++) {
        uint16_t m = (uint16_t)(1u << i);
        if (!is_upgrade(c, i) || !w2_card_possible(c, i) || (b->task.bldg.upgrades_done & m)) continue;
        if (w2_card_kind(c, i) == KIND_UPGRADE) return 0;
        int k = 0;
        for (; k < W2_UNIT_SLOTS; k++) {
            const w2_unit *u = &w2_units[k];
            if (!corpse(u) && u->owner == b->owner && u->type == b->type && (u->task.bldg.upgrades_done & m)) break;
        }
        if (k == W2_UNIT_SLOTS) return 0;
        b->task.bldg.upgrades_done |= m;
    }
    return 1;
}

int w2_auto_finale;

static void cheat(int what) {
    if (what == 0x40) w2_auto_finale = 1;
    int kind = what == 0x10 ? KIND_RESEARCH : what == 0x08 ? KIND_SPELL : -1;
    if (kind < 0) return;
    for (int k = 0; k < W2_UNIT_SLOTS; k++) {
        w2_unit *u = &w2_units[k];
        if (w2_owner_type[u->owner] != OWNER_HUMAN || corpse(u) || !(w2_type_flags[u->type] & TFB_BUILDING)) continue;
        for (int i = 0, n = w2_card_size(u->type); i < n && i < DONE_BITS; i++)
            if (w2_card_kind(u->type, i) == kind) u->task.bldg.upgrades_done |= (uint16_t)(1u << i);
    }
}

static void unlink_waiting(w2_unit *b) { /* (a building listed twice would make a cycle) */
    for (w2_unit **p = &root; *p; p = &(*p)->role.work.next_waiting)
        if (*p == b) {
            *p = b->role.work.next_waiting;
            return;
        }
}

static void wait_list(w2_unit *b) {
    w2_work *w = &b->role.work;
    if (w->waiting) return;
    w->waiting = (uint8_t)failed;
    unlink_waiting(b);
    w->next_waiting = root, root = b;
}

static void upgrade_check(w2_unit *b) {
    w2_bldg *g = &b->task.bldg;
    if (!g->auto_upgrade) return;
    if (g->auto_upgrade > 1) {
        g->auto_upgrade--;
        return;
    }
    int c = b->card, n = w2_card_size(c), k = g->next_upgrade_btn, next = -1, same = -1;
    for (int left = n; left > 0 && next < 0; left--, k++) {
        if (k >= n) k = 0;
        if (!is_upgrade(c, k) || !w2_card_test(b, c, k)) continue;
        if (w2_card_loc(c, k) == g->last_upgrade - 1) {
            if (same < 0) same = k;
        } else {
            next = k;
        }
    }
    if (next < 0) next = same;
    if (next < 0) return;
    failed = w2_auto_inhibit = g->quiet;
    if (w2_card_press(b, c, next)) {
        g->last_upgrade = (uint8_t)(w2_card_loc(c, next) + 1);
        g->next_upgrade_btn = (uint8_t)(next + 1);
        g->auto_upgrade = 30;
        g->quiet = 0;
    } else {
        g->quiet = (uint8_t)failed;
    }
    w2_auto_inhibit = 0;
}

static int start_failed;

/* start: the first form (Accept) lists a failure, the retry form does not */
static int start(w2_unit *b, int retry) {
    w2_work *w = &b->role.work;
    start_failed = 0;
    if (w->paused) return 0;
    int c = b->type, n = w2_card_size(c);
    for (int i = 0; i < n; i++) {
        int loc = w2_card_loc(c, i);
        if (!is_train(c, i) || !w2_card_test(b, c, i) || loc >= 8 || !w->auto_count[loc]) continue;
        if (w2_card_press(b, c, i)) {
            w->auto_bits |= EN_BUILDING;
            return 1;
        }
        start_failed = 1;
    }
    if (start_failed && !retry) wait_list(b);
    return 0;
}

static void poll(void) {
    w2_unit *last = NULL;
    for (w2_unit *u = root; u; last = u, u = u->role.work.next_waiting) {
        w2_work *w = &u->role.work;
        if (w->waiting) {
            failed = w2_auto_inhibit = w->waiting;
            if (start(u, 1)) w->waiting = 0;
            else w->waiting = (uint8_t)failed;
            w2_auto_inhibit = 0;
        } else if (last) {
            last->role.work.next_waiting = w->next_waiting;
        } else {
            root = w->next_waiting;
        }
    }
}

static void upgrade_done(w2_unit *b) {
    if (w2_auto_all_done(b)) b->task.bldg.auto_upgrade = 0;
    if (b->role.work.auto_bits) start(b, 1);
}

static w2_unit *listed; /* the building whose list was made last */
static void make_list(w2_unit *b);

static void trained(w2_unit *b) {
    w2_work *w = &b->role.work;
    w->auto_bits &= (uint16_t)~EN_BUILDING;
    failed = 0;
    upgrade_check(b);
    if (b == listed) make_list(b);
    int c = b->type, n = w2_card_size(c), k = 0;
    for (int i = 0; i < n; i++)
        if (is_train(c, i) && w2_card_parm(c, i) == w->job_arg) {
            int loc = w2_card_loc(c, i);
            if (loc < 8 && w->auto_count[loc] > 0) w->auto_count[loc]--;
            k = i + 1;
            break;
        }
    int fail = 0;
    for (int left = n + 1; left > 0 && n; left--, k++) {
        if (k >= n) k = 0;
        int loc = w2_card_loc(c, k);
        if (!is_train(c, k) || !w2_card_test(b, c, k) || loc >= 8 || !w->auto_count[loc]) continue;
        if (w2_card_press(b, c, k)) {
            w->auto_bits |= EN_BUILDING;
            return;
        }
        fail = 1;
    }
    if (fail) wait_list(b);
    else w->auto_bits = 0;
}

static void convert(int from, int into) { /* on the selected unit */
    w2_unit *s = w2_ui_first();
    if (!s) return;
    int c = s->type, n = w2_card_size(c), t = 0, i = 0;
    for (; i < n; i++)
        if (is_train(c, i)) {
            if (s->role.work.auto_on[t] && w2_card_parm(c, i) == from) break;
            t++;
        }
    if (i == n) return;
    s->role.work.auto_on[t] = 0;
    for (i = 0, t = 0; i < n; i++)
        if (is_train(c, i)) {
            if (w2_card_parm(c, i) == into) {
                s->role.work.auto_on[t] = 1;
                break;
            }
            t++;
        }
}

void w2_auto_event(int event, void *p, int x, int y) {
    w2_unit *b = p;
    switch (event) {
    case W2_AUTO_POLL: poll(); break;
    case W2_AUTO_UPGRADE: upgrade_check(b); break;
    case W2_AUTO_UPGRADE_DONE: upgrade_done(b); break;
    case W2_AUTO_TRAIN_DONE: trained(b); break;
    case W2_AUTO_CONVERT: convert(x, y); break;
    case W2_AUTO_MARK: mark(b, x); break;
    case W2_AUTO_COST: {
        int bit = w2_auto_short_bit(x);
        if (!(w2_auto_inhibit & bit)) failed |= bit;
        break;
    }
    case W2_AUTO_CHEAT: cheat(x); break;
    }
}

/* ---- dialog 27 ---- */

static w2_unit *dlg_unit; /* the building the dialog last opened for */
static int dlg_on, reopen, sel;
static int8_t copy_count[8];
static uint8_t copy_paused, copy_waiting;
static uint16_t copy_enable;
static char lines[8][32];
static int line_loc[8], nlines;

static void add_line(const w2_unit *b, int type, int loc) {
    if (nlines >= 8) return;
    const char *name = w2_hud_type_name(type);
    int count = loc < 8 ? b->role.work.auto_count[loc] : 0;
    if (count == -1) snprintf(lines[nlines], sizeof lines[nlines], "%-25.25sC", name);
    else if (!count) snprintf(lines[nlines], sizeof lines[nlines], "%-25.25s--", name);
    else snprintf(lines[nlines], sizeof lines[nlines], "%-25.25s%02d", name, count);
    line_loc[nlines++] = loc;
}

static void make_list(w2_unit *b) {
    int c = b->type, n = w2_card_size(c), t = 0;
    listed = b, nlines = 0;
    for (int i = 0; i < n; i++) {
        if (!is_train(c, i)) continue;
        int on = w2_card_test(b, c, i);
        if (t < 8) b->role.work.auto_on[t] = (uint8_t)on;
        if (on) add_line(b, w2_card_parm(c, i), w2_card_loc(c, i));
        t++;
    }
}

static void update_list(w2_unit *b) {
    int c = b->type, n = w2_card_size(c), t = 0;
    nlines = 0;
    for (int i = 0; i < n; i++) {
        if (!is_train(c, i)) continue;
        if (t < 8 && b->role.work.auto_on[t]) add_line(b, w2_card_parm(c, i), w2_card_loc(c, i));
        t++;
    }
}

static void show(w2_unit *b) {
    if (sel >= nlines) sel = nlines ? nlines - 1 : 0;
    w2_dialog_list(lines, nlines, sel, b->role.work.paused || b->role.work.waiting);
}

void w2_auto_open(w2_unit *b, int again) {
    w2_work *w = &b->role.work;
    if (!again || b != dlg_unit) {
        dlg_unit = b;
        if (!w->auto_bits) make_list(b);
    }
    update_list(b);
    memcpy(copy_count, w->auto_count, sizeof copy_count);
    copy_paused = w->paused, copy_enable = w->auto_bits, copy_waiting = w->waiting;
    dlg_on = 1, reopen = 0, sel = 0;
    w2_dialog_open(W2_DLG_AUTO);
    show(b);
}

int w2_auto_unit_open(w2_unit **b) {
    if (!reopen) return 0;
    reopen = 0, *b = dlg_unit;
    return 1;
}

static int close_dialog(void) {
    dlg_on = 0;
    w2_dialog_close();
    return W2_DLG_RESUME;
}

int w2_auto_frame(const w2_ui_input *in) {
    w2_unit *b = dlg_unit;
    if (!dlg_on || !b) return W2_DLG_NONE;
    if (w2_ui_first() != b || (b->sflags & SFB_NEAR_DEAD)) return close_dialog(); /* the building died */
    w2_work *w = &b->role.work;
    if (making(b)) update_list(b);
    else make_list(b);
    static int last_mx = -1, last_my = -1;
    int row = w2_dialog_list_row(in->mx, in->my);
    if ((in->mx != last_mx || in->my != last_my) && row >= 0 && row < nlines) sel = row;
    last_mx = in->mx, last_my = in->my;
    if (in->key == W2_KEY_MENU) { /* Start: the pause menu over it */
        dlg_on = 0, reopen = 1;
        w2_dialog_close();
        return W2_DLG_PAUSE_OVER;
    }
    if (in->scroll_y > 0 && sel + 1 < nlines) sel++, w2_sound_play(SOFT_CLICK);
    if (in->scroll_y < 0 && sel > 0) sel--, w2_sound_play(SOFT_CLICK);
    if (in->scroll_x && sel < nlines) {
        int loc = line_loc[sel];
        if (in->scroll_x < 0 && w->auto_count[loc] > -1) w->auto_count[loc]--, w2_sound_play(SOFT_CLICK);
        if (in->scroll_x > 0 && w->auto_count[loc] < 99) w->auto_count[loc]++, w2_sound_play(SOFT_CLICK);
    }
    if (in->key == W2_KEY_ENTER || (in->left_down && row >= 0)) { /* Cross: Accept */
        if (start(b, 0)) w->auto_bits |= EN_ENABLED;
        else w->auto_bits |= (uint16_t)start_failed;
        return close_dialog();
    }
    if (in->key == ' ') { /* Square: Clear All */
        w2_sound_play(CLICK);
        memset(w->auto_count, 0, sizeof w->auto_count);
        if (w->auto_bits && !making(b)) w->auto_bits = 0;
        w->paused = w->waiting = 0;
    }
    if ((in->key == W2_KEY_F1 || in->key == 'h') && !w->waiting) { /* Circle: Hold */
        w2_sound_play(CLICK);
        w->auto_bits ^= EN_HOLD;
        w->paused = (w->auto_bits & EN_HOLD) != 0;
    }
    if (in->key == W2_KEY_ESC || in->right_down) { /* Triangle: Cancel */
        w2_sound_play(CLICK);
        memcpy(w->auto_count, copy_count, sizeof copy_count);
        w->paused = copy_paused, w->auto_bits = copy_enable;
        if (copy_waiting) wait_list(b);
        return close_dialog();
    }
    update_list(b);
    show(b);
    return W2_DLG_STAY;
}

/* ---- the interface's part of a saved game ---- */

static int index_of(const w2_unit *u) { return u ? (int)(u - w2_units) : -1; }
static w2_unit *unit_of(int k) { return k >= 0 && k < W2_UNIT_SLOTS ? &w2_units[k] : NULL; }

void w2_auto_state(int out[4]) {
    out[0] = index_of(root), out[1] = index_of(listed), out[2] = index_of(dlg_unit), out[3] = failed;
}

void w2_auto_restore(const int in[4]) {
    w2_host_auto = w2_auto_event;
    root = unit_of(in[0]), listed = unit_of(in[1]), dlg_unit = unit_of(in[2]), failed = in[3];
    w2_auto_inhibit = 0, dlg_on = reopen = 0, w2_auto_finale = 0;
}

/* ---- game start ---- */

void w2_auto_start(void) {
    w2_host_auto = w2_auto_event;
    root = listed = dlg_unit = NULL, w2_auto_finale = 0;
    failed = w2_auto_inhibit = 0, dlg_on = reopen = 0;
    for (int k = 0; k < W2_UNIT_SLOTS; k++) {
        w2_unit *u = &w2_units[k];
        if (u->type == 88 || u->type == 89) u->task.bldg.upgrades_done |= 0x02;
        if (u->type == 90 || u->type == 91) u->task.bldg.upgrades_done |= 0x06;
    }
    for (int k = 0; k < W2_UNIT_SLOTS; k++) {
        w2_unit *u = &w2_units[k];
        if (u->owner == w2_local_slot && !corpse(u) && (w2_type_flags[u->type] & TFB_BUILDING))
            u->role.work.next_waiting = root, root = u;
    }
}
