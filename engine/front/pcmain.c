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

/* frank-war2 PC interface on the Mac: the game in a 640 x 480 window (SDL2),
 * or headless pictures (W2_FRONT_SHOT, W2_FRONT_FLOW). */
#include "pc.h"
#include "host.h"
#include "flow.h"
#include "menus.h"
#include "voices.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static uint8_t shown[PC_H][PC_W][3]; /* the frame in RGB with the cursor */
static int mouse_x, mouse_y;

static void with_cursor(void) {
    for (int y = 0; y < PC_H; y++)
        for (int x = 0; x < PC_W; x++) memcpy(shown[y][x], pc_palette[pc_frame[y][x]], 3);
    pc_cursor_draw(&shown[0][0][0], pc_cursor_shape(), mouse_x, mouse_y);
}

static void write_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    with_cursor();
    fprintf(f, "P6 %d %d 255\n", PC_W, PC_H);
    for (int y = 0; y < PC_H; y++)
        fwrite(shown[y], 3, PC_W, f);
    fclose(f);
}

/* W2_FRONT_INPUT: "frame:what a,b[,c,d];..." with what = move, left, right, drag (a,b to c,d),
 * key (a: a code), shift/ctrl (held for that frame with the rest) */
static void scripted(int frame, pc_input *in, int *drag_to_x, int *drag_to_y, int *release) {
    const char *script = getenv("W2_FRONT_INPUT");
    in->left_down = in->left_up = in->right_down = 0, in->key = 0, in->shift = in->ctrl = 0;
    in->arrow_x = in->arrow_y = 0;
    if (*release) in->left_up = 1, in->left_held = 0, *release = 0;
    if (*drag_to_x >= 0) in->mx = *drag_to_x, in->my = *drag_to_y, *drag_to_x = -1, *release = 1;
    for (const char *p = script; p && *p;) {
        int at = 0, a = 0, b = 0, c = 0, d = 0;
        char what[8] = {0};
        if (sscanf(p, "%d:%7[a-z] %d,%d,%d,%d", &at, what, &a, &b, &c, &d) >= 2 && at == frame) {
            if (!strcmp(what, "move")) in->mx = a, in->my = b;
            if (!strcmp(what, "left")) in->mx = a, in->my = b, in->left_down = in->left_held = 1, *release = 1;
            if (!strcmp(what, "right")) in->mx = a, in->my = b, in->right_down = 1;
            if (!strcmp(what, "drag")) in->mx = a, in->my = b, in->left_down = in->left_held = 1, *drag_to_x = c, *drag_to_y = d;
            if (!strcmp(what, "key")) in->key = a;
            if (!strcmp(what, "shift")) in->shift = 1;
            if (!strcmp(what, "ctrl")) in->ctrl = 1;
            if (!strcmp(what, "win") || !strcmp(what, "lose")) pc_flow_test_result(what[0] == 'w');
        }
        p = strchr(p, ';');
        if (p) p++;
    }
}


/* W2_FRONT_SHOT=<frames>[,cx,cy]: a test game (W2_GAME_*) played that many frames with W2_FRONT_INPUT */
static int shot(int frames, int flow) {
    pc_input in = {0};
    in.mx = 400, in.my = 240;
    int dx = -1, dy = -1, release = 0;
    FILE *wav = getenv("W2_FRONT_WAV") ? fopen(getenv("W2_FRONT_WAV"), "wb") : NULL; /* the mix, 44100 Hz mono */
    long samples = 0;
    if (wav) fwrite("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x44\xac\0\0\x88\x58\x01\0\2\0\x10\0data\0\0\0\0", 1, 44, wav);
    for (int i = 0; i < frames; i++) {
        scripted(i, &in, &dx, &dy, &release);
        if (wav) {
            int16_t pcm[735];
            w2_sound_mix(pcm, 735, 44100);
            fwrite(pcm, 2, 735, wav), samples += 735;
        }
        if (flow) {
            if (!pc_flow_frame(&in)) break;
        } else {
            if (!w2_host_running() || pc_game_frame(&in) != PC_GAME_ON) break;
            pc_game_draw();
        }
    }
    if (wav) {
        uint32_t data = (uint32_t)samples * 2, riff = data + 36;
        fseek(wav, 4, SEEK_SET), fwrite(&riff, 4, 1, wav);
        fseek(wav, 40, SEEK_SET), fwrite(&data, 4, 1, wav);
        fclose(wav);
    }
    const char *at = strchr(getenv("W2_FRONT_SHOT"), ',');
    int cx, cy;
    if (!flow && at && sscanf(at, ",%d,%d", &cx, &cy) == 2) { /* the view centred on cell (cx, cy) */
        pc_game_set_view(cx * 32 + 16 - PC_VIEW_W / 2, cy * 32 + 16 - PC_VIEW_H / 2);
        pc_hud_invalidate();
        pc_game_draw();
    }
    mouse_x = in.mx, mouse_y = in.my;
    write_ppm(getenv("W2_FRONT_OUT") ? getenv("W2_FRONT_OUT") : "pc.ppm");
    return 0;
}

static int audio_rate = 44100;

/* the music: the CD's tracks (tools/rip_music.py), as 16-bit mono at the device's rate */
static struct {
    int first, last, loop, track;
    int16_t *pcm;
    Uint32 len, pos;
} music;

static void music_load(int track) {
    char path[1024];
    SDL_AudioSpec spec;
    Uint8 *buf;
    Uint32 len;
    SDL_free(music.pcm), music.pcm = NULL, music.len = music.pos = 0, music.track = track;
    if (track <= 0) return;
    snprintf(path, sizeof path, "%s/ast%d.wav", getenv("W2_MUSIC") ? getenv("W2_MUSIC") : "build/music", track - 1);
    if (!SDL_LoadWAV(path, &spec, &buf, &len)) return;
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

/* with the audio device locked: the next track at a track's end */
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

static void music_follow(void) {
    static int seen = -1;
    int serial, when, race;
    w2_flow_song(&serial, &when, &race);
    if (serial != seen) {
        seen = serial;
        w2_music_song(when, race, 0, &music.first, &music.last, &music.loop);
        music_load(music.first);
    }
    music_next();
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
    case SDLK_MINUS: return '-';
    case SDLK_EQUALS: case SDLK_PLUS: return '+';
    default: return 0;
    }
}

int main(void) {
    mkdir(getenv("W2_SAVES") ? getenv("W2_SAVES") : "saves", 0755);
    pc_view_all = getenv("W2_FRONT_ALL") != NULL;
    pc_settings_load();
    if (pc_dat_open()) {
        fprintf(stderr, "pc: no MAINDAT.WAR in %s\n", getenv("W2_DOS") ? getenv("W2_DOS") : "build/dos");
        return 5;
    }
    if (pc_fonts_load() || pc_strings_load()) fprintf(stderr, "pc: no fonts or strings\n");
    int flow = getenv("W2_GAME_MODE") == NULL; /* a test game when W2_GAME_* say which */
    if (flow) {
        int r = w2_host_open();
        if (r) return r;
        if (pc_flow_begin()) return 5;
    } else {
        int r = w2_host_setup();
        if (r) return r;
        if (pc_game_begin()) {
            fprintf(stderr, "pc: no art for this game\n");
            return 5;
        }
    }
    w2_host_sound = w2_sound_event;
    if (getenv("W2_FRONT_SHOT")) return shot(atoi(getenv("W2_FRONT_SHOT")), flow);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) return 6;
    SDL_AudioSpec want = {0}, have;
    want.freq = 44100, want.format = AUDIO_S16SYS, want.channels = 1, want.samples = 1024, want.callback = mix;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio) audio_rate = have.freq, SDL_PauseAudioDevice(audio, 0);
    SDL_Window *win = SDL_CreateWindow("FRANK War2 (PC)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, PC_W * 2, PC_H * 2,
                                       SDL_WINDOW_RESIZABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    SDL_RenderSetLogicalSize(ren, PC_W, PC_H);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, PC_W, PC_H);
    SDL_ShowCursor(SDL_DISABLE);
    pc_input in = {0};
    int quit = 0;
    while (!quit) {
        SDL_Event e;
        in.left_down = in.left_up = in.right_down = 0, in.key = 0;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: quit = 1; break;
            case SDL_MOUSEMOTION: in.mx = e.motion.x, in.my = e.motion.y; break;
            case SDL_MOUSEBUTTONDOWN:
                in.mx = e.button.x, in.my = e.button.y;
                if (e.button.button == SDL_BUTTON_LEFT) in.left_down = in.left_held = 1;
                if (e.button.button == SDL_BUTTON_RIGHT) in.right_down = 1;
                break;
            case SDL_MOUSEBUTTONUP:
                in.mx = e.button.x, in.my = e.button.y;
                if (e.button.button == SDL_BUTTON_LEFT) in.left_up = 1, in.left_held = 0;
                break;
            case SDL_KEYDOWN:
                if (!in.key) in.key = key_of(e.key.keysym.sym);
                break;
            default: break;
            }
        }
        in.mx = in.mx < 0 ? 0 : in.mx >= PC_W ? PC_W - 1 : in.mx;
        in.my = in.my < 0 ? 0 : in.my >= PC_H ? PC_H - 1 : in.my;
        const Uint8 *k = SDL_GetKeyboardState(NULL);
        in.arrow_x = k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT], in.arrow_y = k[SDL_SCANCODE_DOWN] - k[SDL_SCANCODE_UP];
        SDL_Keymod mod = SDL_GetModState();
        in.shift = (mod & KMOD_SHIFT) != 0, in.ctrl = (mod & KMOD_CTRL) != 0, in.alt = (mod & KMOD_ALT) != 0;
        if (audio) SDL_LockAudioDevice(audio);
        if (flow) {
            if (!pc_flow_frame(&in)) quit = 1;
        } else {
            int r = pc_game_frame(&in);
            pc_game_draw();
            if (r != PC_GAME_ON && r != PC_GAME_MENU) quit = 1;
        }
        music_follow();
        if (audio) SDL_UnlockAudioDevice(audio);
        mouse_x = in.mx, mouse_y = in.my;
        with_cursor();
        SDL_UpdateTexture(tex, NULL, shown, PC_W * 3);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
    if (audio) SDL_CloseAudioDevice(audio);
    SDL_Quit();
    return 0;
}
