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
 * the PC edition on the desktop: the engine with engine/pc's DOS-style
 * interface in a window, its 640 x 480 8-bit frame through its palette with
 * the cursor laid over, 60 game steps a second, the sound and the CD music
 * through SDL. The files and saves are in the game's folder (desk.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desk.h"
#include "flow.h"
#include "host.h"
#include "menus.h"
#include "pc.h"
#include "voices.h"

static uint8_t shown[PC_H][PC_W][3]; /* the frame in RGB with the cursor */
static int audio_rate = 44100;

/* the music: the CD's tracks (the import), as 16-bit mono at the device's rate */
static struct {
    int first, last, loop, track;
    int16_t *pcm;
    Uint32 len, pos;
} music;

static void music_load(int track) {
    char path[1200], rel[32];
    SDL_AudioSpec spec;
    Uint8 *buf;
    Uint32 len;
    SDL_free(music.pcm), music.pcm = NULL, music.len = music.pos = 0, music.track = track;
    if (track <= 0) return;
    snprintf(rel, sizeof rel, "music/ast%d.wav", track - 1);
    if (!SDL_LoadWAV(desk_path(path, sizeof path, rel), &spec, &buf, &len)) return;
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, spec.format, spec.channels, spec.freq, AUDIO_S16SYS, 1, audio_rate) >= 0) {
        cvt.len = (int)len;
        cvt.buf = SDL_malloc((size_t)len * (size_t)(cvt.len_mult > 0 ? cvt.len_mult : 1));
        if (cvt.buf) {
            SDL_memcpy(cvt.buf, buf, len);
            if (SDL_ConvertAudio(&cvt) == 0) music.pcm = (int16_t *)(void *)cvt.buf, music.len = (Uint32)cvt.len_cvt / 2;
            else SDL_free(cvt.buf);
        }
    }
    SDL_FreeWAV(buf);
}

static void music_follow(void) {
    static int seen = -1;
    int serial, when, race;
    w2_flow_song(&serial, &when, &race);
    if (serial != seen) {
        seen = serial;
        w2_music_song(when, race, 0, &music.first, &music.last, &music.loop);
        music_load(music.first);
    }
    if (!music.pcm || music.pos < music.len) return;
    int next = music.track + 1;
    if (next > music.last) {
        if (!music.loop) {
            SDL_free(music.pcm), music.pcm = NULL;
            return;
        }
        next = music.first;
    }
    music_load(next);
}

static void mix(void *user, Uint8 *stream, int len) {
    (void)user;
    int16_t *out = (int16_t *)(void *)stream;
    int n = len / 2;
    w2_sound_mix(out, n, audio_rate);
    if (!pc_settings.sound) memset(out, 0, (size_t)n * 2);
    for (int i = 0; i < n && music.pcm && music.pos < music.len; i++) {
        int m = music.pcm[music.pos++] / 2 * w2_set_music / 0x3000;
        int v = out[i] + (pc_settings.music ? m : 0);
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    for (int i = 0; i < n; i++) out[i] = (int16_t)(out[i] * pc_settings.volume / 10);
}

static int key_of(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return (int)k;
    if (k >= SDLK_0 && k <= SDLK_9) return (int)k;
    if (k >= SDLK_F1 && k <= SDLK_F12) return PC_KEY_F1 + (int)(k - SDLK_F1);
    switch (k) {
    case SDLK_ESCAPE: return 27;
    case SDLK_RETURN: case SDLK_KP_ENTER: return 13;
    case SDLK_BACKSPACE: return 8;
    case SDLK_SPACE: return ' ';
    case SDLK_TAB: return '\t';
    case SDLK_PAUSE: return PC_KEY_PAUSE;
    case SDLK_MINUS: case SDLK_KP_MINUS: return '-';
    case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: return '+';
    default: return 0;
    }
}

/* the input since the last game step: clicks and keys wait for the next step */
static pc_input pending;
static int mx = PC_W / 2, my = PC_H / 2, held;

static void on_event(const SDL_Event *e, void *user) {
    (void)user;
    switch (e->type) {
    case SDL_MOUSEMOTION: mx = e->motion.x, my = e->motion.y; break;
    case SDL_MOUSEBUTTONDOWN:
        mx = e->button.x, my = e->button.y;
        if (e->button.button == SDL_BUTTON_LEFT) pending.left_down = 1, held = 1;
        if (e->button.button == SDL_BUTTON_RIGHT) pending.right_down = 1;
        break;
    case SDL_MOUSEBUTTONUP:
        mx = e->button.x, my = e->button.y;
        if (e->button.button == SDL_BUTTON_LEFT) pending.left_up = 1, held = 0;
        break;
    case SDL_KEYDOWN:
        if (!pending.key && !(e->key.keysym.mod & KMOD_GUI)) pending.key = key_of(e->key.keysym.sym);
        break;
    default: break;
    }
}

static void fatal(const char *msg) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FRANK War2 (PC)", msg, desk_window());
}

int main(int argc, char **argv) {
    if (!desk_open("FRANK War2 (PC)", PC_W, PC_H)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FRANK War2 (PC)", SDL_GetError(), NULL);
        return 1;
    }
    desk_setenv(DESK_PC);
    bool image = argc > 1 && strncmp(argv[1], "-psn", 4); /* a disc image to import (Finder's own argument is -psn_...) */
    if (image) desk_import_file(argv[1]);
    if ((image || !desk_have_files(DESK_PC)) && !desk_import_screen(DESK_PC)) {
        desk_close();
        return 0;
    }
    pc_settings_load();
    if (pc_dat_open() || pc_fonts_load() || pc_strings_load()) {
        fatal("The PC CD's files cannot be read. Drag the PC CD's image onto the window again.");
        desk_import_screen(DESK_PC);
        desk_close();
        return 1;
    }
    if (w2_host_open()) {
        fatal("MAINDAT.WAR of the PSX disc cannot be read. Drag the PSX disc image onto the window again.");
        desk_import_screen(DESK_PC);
        desk_close();
        return 1;
    }
    w2_host_sound = w2_sound_event;
    pc_clock_us = desk_clock_us;
    pc_settings_no_output = 1; /* the computer's own sound output */
    if (pc_flow_begin()) {
        fatal("The PC CD's art cannot be read.");
        desk_close();
        return 1;
    }

    SDL_AudioSpec want = {0}, have;
    want.freq = 44100, want.format = AUDIO_S16SYS, want.channels = 1, want.samples = 1024, want.callback = mix;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio) audio_rate = have.freq, SDL_PauseAudioDevice(audio, 0);

    bool run = true;
    pc_input in = {0};
    while (run) {
        run = desk_events(on_event, NULL);
        for (int steps = desk_steps(); steps > 0 && run; steps--) {
            in.left_down = pending.left_down, in.left_up = pending.left_up, in.right_down = pending.right_down;
            in.key = pending.key;
            memset(&pending, 0, sizeof pending);
            in.left_held = held || in.left_down;
            in.mx = mx < 0 ? 0 : mx >= PC_W ? PC_W - 1 : mx;
            in.my = my < 0 ? 0 : my >= PC_H ? PC_H - 1 : my;
            const Uint8 *k = SDL_GetKeyboardState(NULL);
            in.arrow_x = k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT];
            in.arrow_y = k[SDL_SCANCODE_DOWN] - k[SDL_SCANCODE_UP];
            SDL_Keymod mod = SDL_GetModState();
            in.shift = (mod & KMOD_SHIFT) != 0, in.ctrl = (mod & KMOD_CTRL) != 0, in.alt = (mod & KMOD_ALT) != 0;
            if (audio) SDL_LockAudioDevice(audio);
            if (!pc_flow_frame(&in)) run = false;
            music_follow();
            if (audio) SDL_UnlockAudioDevice(audio);
        }
        for (int y = 0; y < PC_H; y++)
            for (int x = 0; x < PC_W; x++) memcpy(shown[y][x], pc_palette[pc_frame[y][x]], 3);
        pc_cursor_draw(&shown[0][0][0], pc_cursor_shape(), mx < 0 ? 0 : mx >= PC_W ? PC_W - 1 : mx,
                       my < 0 ? 0 : my >= PC_H ? PC_H - 1 : my);
        desk_present(shown, PC_W * 3, SDL_PIXELFORMAT_RGB24);
    }
    if (audio) SDL_CloseAudioDevice(audio);
    pc_dat_close();
    w2_host_close();
    desk_close();
    return 0;
}
