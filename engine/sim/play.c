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

/* frank-war2 engine: the frames of a game: the start of play and one game
 * step every so many video frames (the
 * display update between ticks). */
#include "play.h"
#include "hooks.h"
#include "shown.h"
#include "tick.h"

#define SPEEDS 7

/* frames per tick by the game speed option */
static const uint8_t frames_per_tick[SPEEDS] = {6, 5, 4, 3, 2, 2, 1};
static uint8_t frame_counter = 1; /* 1 for the first game; it carries over to later games */

static void step_tick(void) {
    if (w2_game_paused()) return;
    w2_tick();
    w2_tick_done();
    w2_shown_pass(); /* the display update between ticks */
}

void w2_play_start(void) {
    w2_mask_counter = 1;
    step_tick(); /* tick 0 */
    w2_frame_shown();
    w2_minimap_force();
    step_tick(); /* tick 1 */
    w2_frame_shown();
}

int w2_play_frame(void) {
    if (--frame_counter) return 0;
    int speed = w2_game_speed();
    frame_counter = frames_per_tick[speed < 0 ? 0 : speed >= SPEEDS ? SPEEDS - 1 : speed];
    if (!w2_packet_turn()) return 0; /* the commands are not there yet: the next step retries */
    step_tick();
    return 1;
}
