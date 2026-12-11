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
 * the PC interface on the board: start-up and the frame loop. The game is
 * engine/ (the simulation, its data from the PSX disc's MAINDAT in
 * /war2/disc) with engine/pc's DOS-style screens drawn from the PC CD's files
 * in /war2/dos; this file and its neighbours are the FRANK board's side.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h" /* after ff.h: its types */
#include "frank/audio.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "frank/storage.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "psx_video.h"
#include "shell.h"
#if W2_CDC_XFER
#include "cdc_xfer.h"
#endif

#include "host.h"
#include "pc.h"
#include "pc_board.h"
#include "voices.h"

void *w2b_malloc(size_t n);
void w2b_free(void *p);
#define extern_free w2b_free

#define DISC_DIR "/war2/disc" /* the PSX disc's MAINDAT: the simulation's data */
#define DOS_DIR "/war2/dos"   /* the PC CD's files: everything shown and heard */

/* the view is drawn from when the scan has passed its last row: it stays ahead of the scan */
static bool view_drawn;
/* long loads: the sound goes on, and the welcome screen moves */
static void loading_idle(void) {
    frank_watchdog_feed();
    frank_crumb_tick();
    board_audio_fill();
    shell_tick();
}

static void before_view(void) {
    board_wait_below_view();
    board_palette_update(); /* with the picture it belongs to */
    view_drawn = true;
}

static void settings_apply(void) {
    board_audio_set(pc_settings.output != 0, pc_settings.volume, pc_settings.sound != 0, pc_settings.music != 0);
    board_mouse_speed(pc_settings.mouse);
}

static void restart(void) { frank_reboot_clean(false); }

static void core1_main(void) {
    psxv_start(); /* the scan-out and the HDMI audio packets run on this core's IRQs */
    for (;;) __wfe();
}

static uint32_t frame_us, worst_us, frames, sum_us; /* "~C perf~" */
static uint32_t busy_worst, busy_sum, late; /* the game step and drawing (no waits); refreshes missed */

/* "~C rec N~": the next N seconds of the mix as it goes out, into /war2/rec.wav */
extern void (*board_audio_tap)(const int16_t *left, const int16_t *right, int n);
static int16_t *rec_buf;
static uint32_t rec_len, rec_max;
static bool rec_done;

static void rec_tap(const int16_t *l, const int16_t *r, int n) {
    for (int i = 0; i < n && rec_len < rec_max; i++) rec_buf[2 * rec_len] = l[i], rec_buf[2 * rec_len + 1] = r[i], rec_len++;
    if (rec_len >= rec_max) board_audio_tap = NULL, rec_done = true;
}

static void rec_write(void) {
    rec_done = false;
    FIL f;
    UINT put;
    if (f_open(&f, "/war2/rec.wav", FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return;
    uint32_t data = rec_len * 4, rate = BOARD_AUDIO_RATE, riff = data + 36, bps = rate * 4;
    uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0};
    memcpy(h + 4, &riff, 4), memcpy(h + 24, &rate, 4), memcpy(h + 28, &bps, 4);
    h[32] = 4, h[34] = 16;
    memcpy(h + 36, "data", 4), memcpy(h + 40, &data, 4);
    f_write(&f, h, 44, &put);
    f_write(&f, rec_buf, data, &put);
    f_close(&f);
    printf("rec: %lu frames in /war2/rec.wav\n", (unsigned long)rec_len);
}
static bool released;

/* a "~C ...~" line frank-sdk does not know itself (its own: ~C help~) */
static void on_cmd(const char *line) {
#if W2_CDC_XFER
    if (cdc_xfer_command(line)) return;
#endif
    if (!strcmp(line, "release")) {
        w2_host_close(), pc_dat_close(), released = true;
        printf("released: the data files are closed and the game stopped; reset when done\n");
    } else if (!strncmp(line, "in ", 3)) {
        board_input_script(line + 3);
        printf("input script queued\n");
    } else if (!strcmp(line, "tone")) { /* the mixer's test: 2 s of 440 Hz at 22050 Hz */
        static int16_t *tone;
        if (!tone) tone = w2b_malloc(220500 * sizeof *tone);
        for (int i = 0; tone && i < 220500; i++) {
            int ph = (int)((int64_t)i * 200 * 256 / 22050) & 255; /* a triangle: enough for a frequency check */
            tone[i] = (int16_t)((ph < 128 ? ph : 255 - ph) * 200 - 12800);
        }
        if (tone) w2_sound_play_pcm(tone, 220500, 2048);
        printf("tone\n");
    } else if (!strcmp(line, "music off") || !strcmp(line, "music on")) {
        extern int w2_set_music;
        w2_set_music = line[7] == 'n' ? 0x1800 : 0;
        printf("music %s\n", line + 6);
    } else if (!strncmp(line, "rec ", 4)) {
        int secs = atoi(line + 4);
        extern void w2b_free(void *p);
        board_audio_tap = NULL;
        rec_max = (uint32_t)(secs > 0 && secs <= 20 ? secs : 10) * BOARD_AUDIO_RATE, rec_len = 0;
        w2b_free(rec_buf);
        rec_buf = w2b_malloc(rec_max * 4);
        if (rec_buf) board_audio_tap = rec_tap, printf("recording\n");
    } else if (!strcmp(line, "maxblock")) { /* the largest block the PSRAM heap still gives ("mem" is frank-sdk's) */
        size_t lo = 0, hi = 8u << 20;
        while (hi - lo > 4096) {
            size_t mid = (lo + hi) / 2;
            void *p = w2b_malloc(mid);
            if (p) extern_free(p), lo = mid;
            else hi = mid;
        }
        printf("PSRAM: largest free block %lu KB\n", (unsigned long)(lo / 1024));
    } else if (!strcmp(line, "win") || !strcmp(line, "lose")) { /* the running game ends now (tests) */
        pc_flow_test_result(line[0] == 'w');
        printf("%s\n", line);
    } else if (!strcmp(line, "viewall")) { /* everything drawn, no fog (load tests) */
        pc_view_all = !pc_view_all;
        printf("view all %s\n", pc_view_all ? "on" : "off");
    } else if (!strcmp(line, "perf")) {
        extern volatile uint32_t board_audio_underruns;
        printf("frame %lu us (mean %lu, worst %lu over %lu frames); game %lu us, draw %lu us \n",
               (unsigned long)frame_us, (unsigned long)(frames ? sum_us / frames : 0), (unsigned long)worst_us,
               (unsigned long)frames, (unsigned long)pc_perf_us[0], (unsigned long)pc_perf_us[1]);
        printf("busy (game + drawing): mean %lu us, worst %lu us; late frames %lu\n",
               (unsigned long)(frames ? busy_sum / frames : 0), (unsigned long)busy_worst, (unsigned long)late);
        busy_worst = busy_sum = late = 0;
        printf("draw: terrain %lu, sprites %lu, fog %lu, panels %lu us\n", (unsigned long)pc_perf_us[2],
               (unsigned long)pc_perf_us[3], (unsigned long)pc_perf_us[4], (unsigned long)pc_perf_us[5]);
        extern volatile uint32_t board_audio_taken;
        printf("audio taken %lu at %lu ms\n", (unsigned long)board_audio_taken, (unsigned long)(time_us_32() / 1000));
        printf("audio underruns %lu, vsyncs %lu, lines %lu\n", (unsigned long)board_audio_underruns,
               (unsigned long)board_vsyncs, (unsigned long)board_lines);
        frames = sum_us = worst_us = 0;
    } else {
        printf("unknown command: %s\n", line);
    }
}

/* the console, the watchdog, the stall watcher's count: every pass of every loop */
static void console(void) {
    frank_console_poll(NULL, on_cmd);
    frank_watchdog_feed();
    frank_crumb_tick();
}

static bool any_key(void) {
    console();
    frank_input_poll();
    frank_key_t ev;
    bool hit = false;
    while (frank_input_key(&ev))
        if (ev.down) hit = true;
    shell_tick();
    return hit;
}

static void __attribute__((noreturn)) fatal(const char *what, const char *detail) {
    shell_error(what, detail);
    shell_printf("Press a key to restart.\n");
    while (!any_key()) tight_loop_contents();
    frank_reboot_clean(false);
}

static bool have_data(void) {
    static const char *const need[] = {DISC_DIR "/MAINDAT.WAR", DOS_DIR "/MAINDAT.WAR", DOS_DIR "/STRDAT.WAR",
                                       DOS_DIR "/REZDAT.WAR"};
    FILINFO fi;
    for (unsigned i = 0; i < sizeof need / sizeof need[0]; i++)
        if (f_stat(need[i], &fi) != FR_OK) return false;
    return true;
}

static void wait_until(bool (*ready)(void), const char *title, const char *hint) {
    if (ready()) return;
    shell_error(title, hint);
    for (;;) {
        const uint32_t until = time_us_32() + 1000000;
        while ((int32_t)(time_us_32() - until) < 0) any_key();
        /* a card first, by one quick probe: the mount's retries wait seconds, the screen still */
        const bool card = !(disk_initialize(0) & STA_NOINIT); /* 13 ms without a card */
        if (card && frank_sd_mount() == FR_OK && ready()) break;
    }
    shell_welcome();
}

static bool sd_ok(void) { return !(disk_initialize(0) & STA_NOINIT) && frank_sd_mount() == FR_OK; }

int main(void) {
    frank_init("FRANK War2 PC", W2_VERSION); /* clocks, PSRAM and the heap came up before main */
    psxv_init();
    psxv_set_mode(640, 480);
    psxv_set_audio_sample_rate(BOARD_AUDIO_RATE); /* 48 kHz: what every HDMI sink takes */
    board_video_init();
    frank_launch_core1(core1_main);

    shell_welcome();
    shell_printf("Warcraft II, the PC edition at 640x480.\n");
    frank_input_init();
    board_audio_init();
    wait_until(sd_ok, "NO SD CARD", "Insert a microSD card with the Warcraft II data in /war2.");
    wait_until(have_data, "NO GAME DATA",
               "Copy the PSX disc's MAINDAT.WAR to /war2/disc and the PC CD's MAINDAT, REZDAT, STRDAT, SFXDAT "
               "(and SNDDAT) to /war2/dos.");
    setenv("W2_DATA", DISC_DIR, 1);
    setenv("W2_FILMS", "/war2/none", 1); /* no films, no REDDAT: the CD tracks */
    setenv("W2_DOS", DOS_DIR, 1);
    setenv("W2_MUSIC", "/war2/music", 1);
    setenv("W2_SAVES", "/war2/save/pc", 1);
    f_mkdir("/war2/save");
    f_mkdir("/war2/save/pc");
    if (w2_host_open()) fatal("GAME DATA", "/war2/disc/MAINDAT.WAR cannot be read.");
    if (pc_dat_open() || pc_fonts_load() || pc_strings_load()) fatal("GAME DATA", "/war2/dos cannot be read.");
    w2_host_sound = w2_sound_event;
    pc_clock_us = time_us_32;
    pc_before_view = before_view;
    pc_idle = loading_idle;
    pc_settings_apply = settings_apply;
    pc_restart = restart;
    setenv("W2_CONFIG", "/war2/frank.cfg", 1);
    pc_settings_load();
    if (pc_flow_begin()) fatal("GAME DATA", "The PC CD's art cannot be read.");
    shell_highlight("Starting Warcraft II...\n");
    while (shell_shown_ms() < 3500) any_key(), board_audio_fill(); /* the welcome stays a moment */
    shell_handover();
    Video_HoldBlack(false);
    frank_boot_ok(); /* the game runs: this boot counts as good */

    pc_input in = {0};
    for (;;) {
        frank_crumb(1, 0); /* the game's frame loop */
        console();
        frank_input_poll();
        if (board_audio_dvi_check() && pc_settings.output) { /* DEL at power-on: the sound off HDMI, saved */
            pc_settings.output = 0;
            settings_apply();
            pc_settings_save();
        }
        if (released) continue;
        if (rec_done) rec_write();
        board_pc_input(&in);
        uint32_t t0 = time_us_32();
        if (!pc_flow_frame(&in)) frank_reboot_clean(false); /* Quit */
        board_cursor(pc_cursor_shape(), in.mx, in.my);
        board_audio_fill();
        frame_us = time_us_32() - t0;
        {
            static uint32_t last_vsync;
            uint32_t busy = pc_perf_us[0] + pc_perf_us[1], v = board_vsyncs;
            if (view_drawn) {
                busy_sum += busy;
                if (busy > busy_worst) busy_worst = busy;
                if (last_vsync && v - last_vsync > 1) late++;
            }
            last_vsync = v;
        }
        sum_us += frame_us, frames++;
        if (frame_us > worst_us) worst_us = frame_us;
        board_present();
        if (!view_drawn) board_wait_vsync(); /* the screens without the view: paced by the frame */
        view_drawn = false;
    }
}
