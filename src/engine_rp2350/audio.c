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

/*
 * the engine on the board: audio. A ring of 44.1 kHz stereo
 * frames, topped up on the game thread from the engine's mixer
 * (w2_sound_mix) and drained by the HDMI audio packets (the HSTX IRQ); or
 * the frames go to frank-sdk's analog output instead (the board's I2S DAC or
 * codec, or PWM: frank_audio, its own ring).
 */
#include <stdio.h>
#include <string.h>

#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "frank/audio.h"
#include "frank/video.h"
#include "hstx_data_island_queue.h"

#include "board.h"
#include "voices.h"

#ifndef BOARD_AUDIO_RATE
#define BOARD_AUDIO_RATE 44100
#endif
#define RATE BOARD_AUDIO_RATE
#define RING 4096    /* frames, a power of two (~93 ms) */
#define TARGET 2048  /* the level a top-up fills to (~46 ms) */

static uint32_t ring[RING]; /* L | R << 16 */
static volatile uint32_t wr, rd;
static volatile bool use_i2s; /* the analog output (frank_audio), not HDMI */
static bool analog_ok;        /* the board has one */
static int volume_10 = 10, effects_on = 1, music_on = 1;

/* the output (HDMI or the I2S DAC), the volume 0..10 and what is heard (the settings window) */
void board_audio_set(bool hdmi, int volume, bool effects, bool music) {
    use_i2s = !hdmi, volume_10 = volume < 0 ? 0 : volume > 10 ? 10 : volume, effects_on = effects, music_on = music;
    /* the HDMI link only while the sound goes to it, else plain DVI, which
     * every monitor shows (frank-sdk; DEL at power-on keeps it DVI) */
    frank_video_set_dvi(use_i2s && analog_ok);
}
volatile uint32_t board_audio_underruns, board_audio_taken;
uint32_t board_music_us; /* the music's decoding time, summed ("perf") */
uint32_t board_audio_level(void) { return wr - rd; }
/* a copy of every frame mixed (the console's "rec"): NULL when off */
void (*board_audio_tap)(const int16_t *left, const int16_t *right, int n);

static inline uint32_t take(void) {
    uint32_t r = rd;
    if (r == wr) {
        board_audio_underruns++;
        return 0;
    }
    board_audio_taken++;
    uint32_t v = ring[r & (RING - 1)];
    rd = r + 1;
    return v;
}

static void __not_in_flash_func(hdmi_source)(uint32_t frames[4]) {
    for (int i = 0; i < 4; i++) frames[i] = use_i2s ? 0 : take();
}

void board_audio_init(void) {
    int out = frank_audio_init(FRANK_AUDIO_AUTO, RATE);
    /* HDMI is frank_audio's last choice (a board with no DAC or PWM: FN), and
     * its HDMI ring is frank_video's, which nothing drains here: the sound
     * then stays on this file's own ring */
    analog_ok = out >= 0 && out != FRANK_AUDIO_HDMI;
    printf("audio: HDMI%s%s at %d Hz\n", analog_ok ? ", " : "", analog_ok ? frank_audio_name() : "", RATE);
    hstx_di_queue_set_audio_source(hdmi_source);
    /* the board's DAC by default (the PC edition's settings may say HDMI),
     * the picture plain DVI with it */
    use_i2s = analog_ok;
    frank_video_set_dvi(use_i2s);
}

bool board_audio_has_analog(void) { return analog_ok; }

/* DEL held at power-on (frank-sdk: plain DVI this boot, no HDMI sound): the
 * sound to the board's DAC. True when it moved off HDMI (the PC edition
 * saves its setting) */
bool board_audio_dvi_check(void) {
    static bool done;
    if (done || !frank_video_dvi_forced()) return false;
    done = true;
    if (use_i2s || !analog_ok) return false;
    use_i2s = true;
    printf("audio: DEL at power-on: %s\n", frank_audio_name());
    return true;
}

void board_audio_fill(void) {
    static int16_t mono[256];
    for (;;) {
        const bool analog = use_i2s && analog_ok;
        uint32_t level = wr - rd;
        if (!analog && level >= TARGET) return;
        uint32_t n = analog ? frank_audio_free() : TARGET - level;
        if (!n) return;
        if (n > 256) n = 256;
        w2_sound_mix(mono, (int)n, RATE);
        if (!effects_on) memset(mono, 0, n * sizeof *mono);
        static int16_t right[256];
        memcpy(right, mono, n * sizeof *mono);
        uint32_t m0 = time_us_32();
        if (music_on) board_music_mix(mono, right, (int)n);
        board_music_us += time_us_32() - m0;
        if (volume_10 < 10)
            for (uint32_t i = 0; i < n; i++) mono[i] = (int16_t)(mono[i] * volume_10 / 10), right[i] = (int16_t)(right[i] * volume_10 / 10);
        if (board_audio_tap) board_audio_tap(mono, right, (int)n);
        if (analog) {
            static uint32_t frames[256];
            for (uint32_t i = 0; i < n; i++) frames[i] = (uint16_t)mono[i] | (uint32_t)(uint16_t)right[i] << 16;
            frank_audio_write(frames, n);
            continue;
        }
        uint32_t w = wr;
        for (uint32_t i = 0; i < n; i++) ring[(w + i) & (RING - 1)] = (uint16_t)mono[i] | (uint32_t)(uint16_t)right[i] << 16;
        __dmb();
        wr = w + n;
    }
}
