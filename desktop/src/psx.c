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
 * the PSX edition on the desktop: the engine (engine/sim, engine/ui) in a
 * window, its 320 x 240 frame scaled, 60 game steps a second, the sound and
 * music through SDL. The files and saves are in the game's folder (desk.h).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desk.h"
#include "flow.h"
#include "host.h"
#include "menus.h"
#include "music.h"
#include "render.h"
#include "ui.h"
#include "voices.h"

extern int w2_view_all;

static int audio_rate = 44100;

/* without REDDAT on the disc, the music: ripped CD tracks, as 16-bit mono at the device's rate */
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

static void music_next(void) {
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
    w2_music_mix(out, NULL, n, audio_rate); /* REDDAT; else the ripped tracks below */
    for (int i = 0; i < n && music.pcm && music.pos < music.len; i++) {
        int v = out[i] + music.pcm[music.pos++] / 2 * w2_set_music / 0x3000;
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}

/* the input since the last game step: clicks and keys wait for the next step */
static w2_ui_input pending;
static int mx = W2_SCREEN_W / 2, my = W2_SCREEN_H / 2;

static void on_event(const SDL_Event *e, void *user) {
    (void)user;
    w2_ui_input *in = &pending;
    switch (e->type) {
    case SDL_MOUSEMOTION: mx = e->motion.x, my = e->motion.y; break;
    case SDL_MOUSEBUTTONDOWN:
        mx = e->button.x, my = e->button.y;
        if (e->button.button == SDL_BUTTON_LEFT) in->left_down = 1;
        if (e->button.button == SDL_BUTTON_RIGHT) in->right_down = 1;
        if (e->button.button == SDL_BUTTON_MIDDLE && !in->key) in->key = ' '; /* Square */
        break;
    case SDL_MOUSEBUTTONUP:
        mx = e->button.x, my = e->button.y;
        if (e->button.button == SDL_BUTTON_LEFT) in->left_up = 1;
        break;
    case SDL_KEYDOWN: {
        SDL_Keycode k = e->key.keysym.sym;
        int key = 0;
        switch (k) {
        case SDLK_F10: key = W2_KEY_MENU; break;
        case SDLK_ESCAPE: key = W2_KEY_ESC; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: key = W2_KEY_ENTER; break;
        case SDLK_TAB: key = '\t'; break;
        case SDLK_SPACE: key = ' '; break;
        case SDLK_BACKSPACE: key = 8; break;
        case SDLK_HOME: key = W2_KEY_HOME; break;
        case SDLK_F1: case SDLK_F2: case SDLK_F3: key = W2_KEY_F1 + (int)(k - SDLK_F1); break;
        case SDLK_F12: w2_view_all = !w2_view_all; break;
        case SDLK_LEFT: in->scroll_x = -1; break;
        case SDLK_RIGHT: in->scroll_x = 1; break;
        case SDLK_UP: in->scroll_y = -1; break;
        case SDLK_DOWN: in->scroll_y = 1; break;
        default:
            if (k >= SDLK_a && k <= SDLK_z && !(e->key.keysym.mod & KMOD_GUI)) key = (int)k;
            break;
        }
        if (key && !in->key) in->key = key;
        break;
    }
    default: break;
    }
}

int main(int argc, char **argv) {
    if (!desk_open("FRANK War2", W2_SCREEN_W, W2_SCREEN_H)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FRANK War2", SDL_GetError(), NULL);
        return 1;
    }
    desk_setenv(DESK_PSX);
    bool image = argc > 1 && strncmp(argv[1], "-psn", 4); /* a disc image to import (Finder's own argument is -psn_...) */
    if (image) desk_import_file(argv[1]);
    if ((image || !desk_have_files(DESK_PSX)) && !desk_import_screen(DESK_PSX)) {
        desk_close();
        return 0;
    }
    if (w2_host_open()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FRANK War2",
                                 "MAINDAT.WAR cannot be read. Drag the PSX disc image onto the window again.", desk_window());
        desk_import_screen(DESK_PSX);
        desk_close();
        return 1;
    }
    w2_ui_send = w2_host_send;
    w2_host_sound = w2_sound_event;
    w2_clock_us = desk_clock_us;

    SDL_AudioSpec want = {0}, have;
    want.freq = 44100, want.format = AUDIO_S16SYS, want.channels = 1, want.samples = 1024, want.callback = mix;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio) audio_rate = have.freq, SDL_PauseAudioDevice(audio, 0);

    int song_seen = 0;
    bool run = true;
    while (run) {
        run = desk_events(on_event, NULL);
        for (int steps = desk_steps(); steps > 0 && run; steps--) {
            w2_ui_input in = pending;
            memset(&pending, 0, sizeof pending);
            in.mx = mx < 0 ? 0 : mx >= W2_SCREEN_W ? W2_SCREEN_W - 1 : mx;
            in.my = my < 0 ? 0 : my >= W2_SCREEN_H ? W2_SCREEN_H - 1 : my;
            SDL_Keymod mod = SDL_GetModState();
            in.shift = (mod & KMOD_SHIFT) != 0, in.ctrl = (mod & KMOD_CTRL) != 0;
            if (audio) SDL_LockAudioDevice(audio);
            if (!w2_flow_frame(&in)) run = false;
            int serial, when, race;
            w2_flow_song(&serial, &when, &race);
            if (w2_music_have()) w2_music_follow(), w2_music_pump();
            else {
                if (serial != song_seen) {
                    song_seen = serial;
                    w2_music_song(when, race, 0, &music.first, &music.last, &music.loop);
                    music_load(music.first);
                }
                music_next();
            }
            if (audio) SDL_UnlockAudioDevice(audio);
        }
        desk_present(w2_screen, W2_SCREEN_W * 2, SDL_PIXELFORMAT_BGR555);
    }
    if (audio) SDL_CloseAudioDevice(audio);
    w2_host_close();
    desk_close();
    return 0;
}
