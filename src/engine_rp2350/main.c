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
 * the engine on the board: start-up and the frame loop. The
 * game is engine/ (the simulation) with engine/ui's screens
 * and interface; this file and its neighbours are the FRANK board's side.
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

#include "board.h"
#include "flow.h"
#include "host.h"
#include "voices.h"
#include "render.h"

#define DATA_DIR "/war2/disc" /* the PSX disc's own files */

extern void w2_sound_event(int event, void *u, int a, int b, int c);

static void core1_main(void) {
    psxv_start(); /* the scanout and the HDMI audio packets run on this core's IRQs */
    for (;;) __wfe();
}

static int frame_us; /* the last frame's time (the "~C perf~" command) */
static bool released; /* "~C release~": the data files closed so they can be replaced; the game stops */

/* "~C ...~" on the development console: file transfers, scripted input */
/* a "~C ...~" line frank-sdk does not know itself (its own: ~C help~) */
static void on_cmd(const char *line) {
#if W2_CDC_XFER
    if (cdc_xfer_command(line)) return;
#endif
    if (!strcmp(line, "release")) {
        w2_host_close(), released = true;
        printf("released: the data files are closed and the game stopped; reset when done\n");
    } else if (!strncmp(line, "in ", 3)) {
        board_input_script(line + 3);
        printf("input script queued\n");
    } else if (!strcmp(line, "perf")) {
        extern volatile uint32_t board_audio_underruns;
        extern volatile uint32_t board_lines;
        { extern uint32_t board_music_us; printf("music %lu us in all\n", (unsigned long)board_music_us); }
        printf("sim %lu us, map %lu us, interface %lu us\n", (unsigned long)w2_flow_us[0], (unsigned long)w2_flow_us[1],
               (unsigned long)w2_flow_us[2]);
        printf("frame %d us, audio underruns %lu, vsyncs %lu, lines %lu, pixel %04x\n", frame_us,
               (unsigned long)board_audio_underruns, (unsigned long)board_vsyncs, (unsigned long)board_lines,
               w2_screen[120][160]);
        extern int board_scan_nonzero(void);
        extern volatile uint32_t board_audio_taken;
        extern uint32_t board_audio_level(void);
        printf("audio taken %lu, level %lu, time %lu ms\n", (unsigned long)board_audio_taken,
               (unsigned long)board_audio_level(), (unsigned long)(time_us_32() / 1000));
        int nz = 0;
        for (int y = 0; y < W2_SCREEN_H; y++)
            for (int x = 0; x < W2_SCREEN_W; x++) nz += w2_screen[y][x] != 0;
        printf("drawn pixels %d, shown pixels %d\n", nz, board_scan_nonzero());
        extern int32_t w2_arc_size(unsigned id);
        extern size_t w2_arc_read(unsigned id, uint32_t offset, void *dst, size_t len);
        uint8_t b[8] = {0};
        size_t got = w2_arc_read(1568, 0, b, 8);
        printf("entry 1568: size %ld, read %u: %02x %02x %02x %02x; 1561 size %ld\n", (long)w2_arc_size(1568),
               (unsigned)got, b[0], b[1], b[8 - 6], b[3], (long)w2_arc_size(1561));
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

/* The sound: the board's DAC (the picture plain DVI, which every monitor
 * shows), or HDMI when /war2/frank.cfg says "output=hdmi" (the PC edition's
 * F12 writes it) */
static void sound_output(void) {
    FILE *f = fopen("/war2/frank.cfg", "r");
    if (!f) return;
    char line[80];
    bool hdmi = false;
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "output=", 7)) hdmi = !strncmp(line + 7, "hdmi", 4);
    fclose(f);
    if (hdmi) board_audio_set(true, 10, true, true);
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
    static const char *const need[] = {"MAINDAT.WAR", "STRAMER.WAR"};
    FILINFO fi;
    char path[48];
    for (unsigned i = 0; i < sizeof need / sizeof need[0]; i++) {
        snprintf(path, sizeof path, DATA_DIR "/%s", need[i]);
        if (f_stat(path, &fi) != FR_OK) return false;
    }
    return true;
}

static void wait_until(bool (*ready)(void), const char *title, const char *hint) {
    if (ready()) return;
    shell_error(title, hint);
    for (;;) {
        const uint32_t until = time_us_32() + 1000000;
        while ((int32_t)(time_us_32() - until) < 0) any_key();
        disk_initialize(0);
        if (frank_sd_mount() == FR_OK && ready()) break;
    }
    shell_welcome();
}

static bool sd_ok(void) { return frank_sd_mount() == FR_OK; }

int main(void) {
    frank_init("FRANK War2", W2_VERSION); /* clocks, PSRAM and the heap came up before main */
    psxv_init();
    psxv_set_mode(640, 480);
    psxv_set_audio_sample_rate(44100);
    board_video_init();
    frank_launch_core1(core1_main);

    shell_welcome();
    shell_printf("FRANK War2 %s, the PSX edition.\n", W2_VERSION);
    frank_input_init();
    board_audio_init();
    wait_until(sd_ok, "NO SD CARD", "Insert a microSD card with the Warcraft II data in /war2.");
    wait_until(have_data, "NO GAME DATA", "Copy the PSX disc's MAINDAT.WAR and STRAMER.WAR to /war2/disc.");
    sound_output();
    setenv("W2_DATA", DATA_DIR, 1);
    setenv("W2_MUSIC", "/war2/music", 1);
    setenv("W2_SAVES", "/war2/save", 1); /* the memory cards */
    f_mkdir("/war2/save");
    if (w2_host_open()) fatal("GAME DATA", "MAINDAT.WAR cannot be read.");
    w2_ui_send = w2_host_send;
    w2_host_sound = w2_sound_event;
    w2_clock_us = time_us_32;
    shell_handover();
    Video_HoldBlack(false);
    frank_boot_ok(); /* the game runs: this boot counts as good */

    w2_ui_input in;
    for (;;) {
        uint32_t t0 = time_us_32();
        frank_crumb(1, 0); /* the game's frame loop */
        console();
        frank_input_poll();
        board_audio_dvi_check(); /* DEL at power-on: the sound to the DAC */
        if (released) continue;
        board_input(&in);
        if (!w2_flow_frame(&in)) frank_reboot_clean(false); /* Quit */
        board_audio_fill();
        frame_us = (int)(time_us_32() - t0);
        board_present();
    }
}
