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
 * the engine on the board: audio. A ring of 44.1 kHz stereo
 * frames, topped up on the game thread from the engine's mixer
 * (w2_sound_mix) and drained by the HDMI audio packets (the HSTX IRQ) or
 * the I2S DAC (its DMA IRQ).
 */
#include <string.h>

#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "audio.h"
#include "hstx_data_island_queue.h"

#include "board.h"
#include "voices.h"

#ifndef BOARD_AUDIO_RATE
#define BOARD_AUDIO_RATE 44100
#endif
#define RATE BOARD_AUDIO_RATE
#define RING 4096    /* frames, a power of two (~93 ms) */
#define TARGET 2048  /* the level a top-up fills to (~46 ms) */
#define DMA_FRAMES 441

static uint32_t ring[RING]; /* L | R << 16 */
static volatile uint32_t wr, rd;
static volatile bool use_i2s;
static int volume_10 = 10, effects_on = 1, music_on = 1;

/* the output (HDMI or the I2S DAC), the volume 0..10 and what is heard (the settings window) */
void board_audio_set(bool hdmi, int volume, bool effects, bool music) {
    use_i2s = !hdmi, volume_10 = volume < 0 ? 0 : volume > 10 ? 10 : volume, effects_on = effects, music_on = music;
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

static void __not_in_flash_func(i2s_fill)(int idx, uint32_t *buf, uint32_t frames) {
    (void)idx;
    for (uint32_t i = 0; i < frames; i++) buf[i] = use_i2s ? take() : 0;
}

void board_audio_init(void) {
    static i2s_config_t cfg;
    cfg.sample_freq = RATE;
    cfg.channel_count = 2;
    cfg.data_pin = PICO_AUDIO_I2S_DATA_PIN;
    cfg.clock_pin_base = PICO_AUDIO_I2S_CLOCK_PIN_BASE;
    cfg.pio = pio0;
    cfg.dma_trans_count = DMA_FRAMES;
    cfg.volume = 0;
    i2s_init(&cfg);
    i2s_set_fill_callback(i2s_fill);
    i2s_start();
    hstx_di_queue_set_audio_source(hdmi_source);
}

void board_audio_fill(void) {
    static int16_t mono[256];
    for (;;) {
        uint32_t level = wr - rd;
        if (level >= TARGET) return;
        uint32_t n = TARGET - level;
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
        uint32_t w = wr;
        for (uint32_t i = 0; i < n; i++) ring[(w + i) & (RING - 1)] = (uint16_t)mono[i] | (uint32_t)(uint16_t)right[i] << 16;
        __dmb();
        wr = w + n;
    }
}
