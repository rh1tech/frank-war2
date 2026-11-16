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

/* frank-war2 engine front end: the PSX auto-build and auto-upgrade, and dialog 27
 *. */
#ifndef W2_AUTOBUILD_H
#define W2_AUTOBUILD_H

#include "state.h"
#include "ui.h"

extern int w2_auto_inhibit;              /* the failures that stay silent */
extern int w2_auto_finale;               /* the finale cheat came: the flow's to act on */
int w2_auto_short_bit(int code);         /* a cost check's SHORT_ code as a failure-mask bit */
int w2_auto_all_done(w2_unit *b);
void w2_auto_start(void);                /* a new game: the done marks, the waiting list, the hooks */
void w2_auto_event(int event, void *b, int x, int y); /* the host's hooks (host.h) */
void w2_auto_open(w2_unit *b, int again);             /* auto_build p: open dialog 27 */
int w2_auto_frame(const w2_ui_input *in);             /* dialog 27's input: a W2_DLG_ code */
int w2_auto_unit_open(w2_unit **b);                   /* the building of a dialog 27 the pause menu interrupted */
void w2_auto_state(int out[4]);                       /* for a saved game */
void w2_auto_restore(const int in[4]);

/* panel.c: the cards, u posed as the selection */
int w2_card_size(int card);
int w2_card_loc(int card, int i);
int w2_card_kind(int card, int i); /* a make button's kind, else -1 */
int w2_card_parm(int card, int i);
int w2_card_possible(int card, int i);
int w2_card_test(w2_unit *u, int card, int i);
int w2_card_press(w2_unit *u, int card, int i); /* 1 if a make button sent its packet */

#endif
