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

/* frank-war2 engine front end on the Mac: the game in a window (SDL2): the
 * screens of engine/ui/flow.c, the map drawn by engine/ui. Keyboard and mouse:
 *. */
#include "render.h"
#include "host.h"
#include "map.h"
#include "mapload.h"
#include "play.h"
#include "view.h"
#include "ui.h"
#include "voices.h"
#include "music.h"
#include "flow.h"
#include "menus.h"
#include "panel.h"
#include "world.h"
#include "ids.h"
#include "tables.h"

#include <SDL.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>

/* W2_FRONT_SHOT=<frames>[,x,y]: run that many frames without a window, write the picture */
static int shot(const char *spec) {
    int frames = 0, vx = 0, vy = 0;
    sscanf(spec, "%d,%d,%d", &frames, &vx, &vy);
    /* W2_FRONT_INPUT: "frame:left x,y;frame:drag x0,y0,x1,y1;frame:right x,y;frame:key c,0" (screen
     * pixels; c a character code, 27 Escape) */
    const char *script = getenv("W2_FRONT_INPUT");
    w2_ui_send = w2_host_send;
    if (vx < 0 && w2_unit_list[w2_local_slot]) {
        const w2_unit *u = w2_unit_list[w2_local_slot];
        vx = (u->at.x - 10) * 16, vy = (u->at.y - 7) * 16;
        vx = vx < 0 ? 0 : vx, vy = vy < 0 ? 0 : vy;
    }
    int drag_to_x = -1, drag_to_y = -1;
    FILE *wav = getenv("W2_FRONT_WAV") ? fopen(getenv("W2_FRONT_WAV"), "wb") : NULL; /* the mix, 44100 Hz */
    long wav_samples = 0;
    if (wav) fwrite("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x44\xac\0\0\x88\x58\x01\0\2\0\x10\0data\0\0\0\0", 1, 44, wav);
    for (int i = 0; i < frames && w2_host_running(); i++) {
        w2_ui_input in = {0};
        in.mx = in.my = 100;
        if (drag_to_x >= 0) in.mx = drag_to_x, in.my = drag_to_y, in.left_up = 1, drag_to_x = -1;
        for (const char *p = script; p && *p;) {
            int at = 0, a = 0, b = 0, c = 0, d = 0;
            char what[8] = {0};
            if (sscanf(p, "%d:%7[a-z] %d,%d,%d,%d", &at, what, &a, &b, &c, &d) >= 4 && at == i) {
                in.mx = a, in.my = b;
                if (!strcmp(what, "left")) in.left_down = 1, drag_to_x = a, drag_to_y = b;
                if (!strcmp(what, "drag")) in.left_down = 1, drag_to_x = c, drag_to_y = d;
                if (!strcmp(what, "right")) in.right_down = 1;
                if (!strcmp(what, "key")) in.key = a, in.mx = 100, in.my = 100;
            }
            p = strchr(p, ';');
            if (p) p++;
        }
        w2_panel_tick();
        w2_ui_frame(&in, &vx, &vy);
        w2_play_frame();
        w2_sound_frame(vx, vy);
        if (wav) {
            int16_t pcm[735];
            w2_sound_mix(pcm, 735, 44100);
            fwrite(pcm, 2, 735, wav);
            wav_samples += 735;
        }
    }
    if (wav) {
        uint32_t data = (uint32_t)wav_samples * 2, riff = data + 36;
        fseek(wav, 4, SEEK_SET), fwrite(&riff, 4, 1, wav);
        fseek(wav, 40, SEEK_SET), fwrite(&data, 4, 1, wav);
        fclose(wav);
    }
    if (0) { /* centred above */
        const w2_unit *u = w2_unit_list[w2_local_slot];
        for (int o = 0; o < 8 && !(w2_type_flags[u->type] & TFB_BUILDING); o++)
            for (const w2_unit *b = w2_unit_list[(w2_local_slot + o) & 7]; b; b = b->next)
                if ((w2_type_flags[b->type] & TFB_BUILDING) && b->type != TYPE_GOLD_MINE) {
                    u = b;
                    break;
                }
        vx = (u->at.x - 10) * 16, vy = (u->at.y - 7) * 16;
        vx = vx < 0 ? 0 : vx, vy = vy < 0 ? 0 : vy;
    }
    w2_view_draw(vx, vy);
    w2_ui_draw(vx, vy, 160, 100);
    FILE *f = fopen(getenv("W2_FRONT_OUT") ? getenv("W2_FRONT_OUT") : "front.ppm", "wb");
    if (!f) return 7;
    fprintf(f, "P6 %d %d 255\n", W2_SCREEN_W, W2_SCREEN_H);
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) {
            unsigned c = w2_screen[y][x];
            unsigned char rgb[3] = {(unsigned char)((c & 31) << 3), (unsigned char)(((c >> 5) & 31) << 3),
                                    (unsigned char)(((c >> 10) & 31) << 3)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
    w2_host_finish();
    return 0;
}

#define SCALE 3

static void write_ppm(void) {
    FILE *f = fopen(getenv("W2_FRONT_OUT") ? getenv("W2_FRONT_OUT") : "front.ppm", "wb");
    if (!f) return;
    fprintf(f, "P6 %d %d 255\n", W2_SCREEN_W, W2_SCREEN_H);
    for (int y = 0; y < W2_SCREEN_H; y++)
        for (int x = 0; x < W2_SCREEN_W; x++) {
            unsigned c = w2_screen[y][x];
            unsigned char rgb[3] = {(unsigned char)((c & 31) << 3), (unsigned char)(((c >> 5) & 31) << 3),
                                    (unsigned char)(((c >> 10) & 31) << 3)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

/* W2_FRONT_FLOW=<frames>: the screens without a window; W2_FRONT_INPUT as for the shot, plus
 * "frame:key c,0" (13 Enter, 27 Escape, 266 F10), "frame:down"/"up"/"east"/"west" (arrows), "frame:move x,y" and
 * "frame:cheat bits,0" (a PK_CHEAT, for tests) */
static int flow_shot(int frames) {
    const char *script = getenv("W2_FRONT_INPUT");
    int mx = 160, my = 120, up = 0; /* the mouse stays where it was put; a click is released a frame later */
    FILE *wav = getenv("W2_FRONT_WAV") ? fopen(getenv("W2_FRONT_WAV"), "wb") : NULL; /* the mix with the music, 44100 Hz */
    long wav_samples = 0;
    if (wav) fwrite("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x44\xac\0\0\x88\x58\x01\0\2\0\x10\0data\0\0\0\0", 1, 44, wav);
    for (int i = 0; i < frames; i++) {
        w2_ui_input in = {0};
        in.mx = mx, in.my = my, in.left_up = up, up = 0;
        for (const char *p = script; p && *p;) {
            int at = 0, a = 0, b = 0;
            char what[8] = {0};
            int got = sscanf(p, "%d:%7[a-z] %d,%d", &at, what, &a, &b);
            if (got >= 2 && at == i) {
                if (!strcmp(what, "key")) in.key = a;
                if (!strcmp(what, "down")) in.scroll_y = 1;
                if (!strcmp(what, "up")) in.scroll_y = -1;
                if (!strcmp(what, "east")) in.scroll_x = 1;
                if (!strcmp(what, "west")) in.scroll_x = -1;
                if (!strcmp(what, "move")) in.mx = a, in.my = b;
                if (!strcmp(what, "left")) in.mx = a, in.my = b, in.left_down = 1;
                if (!strcmp(what, "right")) in.mx = a, in.my = b, in.right_down = 1;
                if (!strcmp(what, "save")) w2_flow_save(getenv("W2_FRONT_SAVE"), "test"); /* (testing) */
                if (!strcmp(what, "load")) w2_flow_load(getenv("W2_FRONT_SAVE"));
                if (!strcmp(what, "cheat")) { /* a PK_CHEAT with these bits (testing) */
                    uint8_t d[4] = {(uint8_t)a, (uint8_t)(a >> 8), (uint8_t)(a >> 16), (uint8_t)(a >> 24)};
                    w2_host_send(36, d, 4);
                }
            }
            p = strchr(p, ';');
            if (p) p++;
        }
        mx = in.mx, my = in.my, up = in.left_down;
        if (!w2_flow_frame(&in)) break;
        if (wav) {
            int16_t pcm[735];
            w2_sound_mix(pcm, 735, 44100);
            w2_music_follow(), w2_music_pump(), w2_music_mix(pcm, NULL, 735, 44100);
            fwrite(pcm, 2, 735, wav);
            wav_samples += 735;
        }
    }
    if (wav) {
        uint32_t data = (uint32_t)wav_samples * 2, riff = data + 36;
        fseek(wav, 4, SEEK_SET), fwrite(&riff, 4, 1, wav);
        fseek(wav, 40, SEEK_SET), fwrite(&data, 4, 1, wav);
        fclose(wav);
    }
    write_ppm();
    return 0;
}

static int audio_rate = 44100;

/* without REDDAT, the music: ripped CD tracks, as 16-bit mono at the device's rate */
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

static void music_start(int when, int race) {
    w2_music_song(when, race, 0, &music.first, &music.last, &music.loop);
    music_load(music.first);
}

/* called with the audio device locked: moves to the next track at the end of one */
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

int main(int argc, char **argv) {
    mkdir(getenv("W2_SAVES") ? getenv("W2_SAVES") : "saves", 0755); /* the memory cards */
    (void)argc, (void)argv;
    w2_ui_send = w2_host_send;
    w2_view_all = getenv("W2_FRONT_ALL") != NULL;
    if (getenv("W2_FRONT_SHOT")) { /* one test game (W2_GAME_*) */
        int r = w2_host_setup();
        if (r) return r;
        if (w2_view_load(w2_era)) {
            fprintf(stderr, "front: no art for era %d\n", w2_era);
            return 5;
        }
        if (!w2_sound_load(w2_side[w2_local_slot] & 1)) w2_host_sound = w2_sound_event;
        return shot(getenv("W2_FRONT_SHOT"));
    }
    int r = w2_host_open();
    if (r) return r;
    w2_host_sound = w2_sound_event;
    if (getenv("W2_FRONT_FLOW")) return flow_shot(atoi(getenv("W2_FRONT_FLOW")));
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) return 6;
    SDL_AudioSpec want = {0}, have;
    want.freq = 44100, want.format = AUDIO_S16SYS, want.channels = 1, want.samples = 1024, want.callback = mix;
    SDL_AudioDeviceID audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio) audio_rate = have.freq, SDL_PauseAudioDevice(audio, 0);
    SDL_Window *win = SDL_CreateWindow("frank-war2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       W2_SCREEN_W * SCALE, W2_SCREEN_H * SCALE, 0);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR1555, SDL_TEXTUREACCESS_STREAMING, W2_SCREEN_W,
                                         W2_SCREEN_H);
    SDL_ShowCursor(SDL_DISABLE);
    int quit = 0, song_seen = 0;
    w2_ui_input in = {0};
    while (!quit) {
        SDL_Event e;
        in.left_down = in.left_up = in.right_down = 0, in.scroll_x = in.scroll_y = 0, in.key = 0;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: quit = 1; break;
            case SDL_MOUSEMOTION: in.mx = e.motion.x / SCALE, in.my = e.motion.y / SCALE; break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_LEFT) in.left_down = 1;
                if (e.button.button == SDL_BUTTON_RIGHT) in.right_down = 1;
                if (e.button.button == SDL_BUTTON_MIDDLE) in.key = ' ';
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT) in.left_up = 1;
                break;
            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_F10: in.key = W2_KEY_MENU; break;
                case SDLK_ESCAPE: in.key = W2_KEY_ESC; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: in.key = W2_KEY_ENTER; break;
                case SDLK_TAB: in.key = '\t'; break;
                case SDLK_SPACE: in.key = ' '; break;
                case SDLK_BACKSPACE: in.key = 8; break;
                case SDLK_HOME: in.key = W2_KEY_HOME; break;
                case SDLK_F1: case SDLK_F3: in.key = W2_KEY_F1 + (e.key.keysym.sym == SDLK_F3 ? 2 : 0); break;
                case SDLK_F2: in.key = W2_KEY_F1 + 1; break;
                case SDLK_F12: w2_view_all = !w2_view_all; break;
                case SDLK_LEFT: in.scroll_x = -1; break;
                case SDLK_RIGHT: in.scroll_x = 1; break;
                case SDLK_UP: in.scroll_y = -1; break;
                case SDLK_DOWN: in.scroll_y = 1; break;
                default:
                    if (e.key.keysym.sym >= SDLK_a && e.key.keysym.sym <= SDLK_z) in.key = (int)e.key.keysym.sym;
                    break;
                }
                break;
            default: break;
            }
        }
        in.shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
        in.ctrl = (SDL_GetModState() & KMOD_CTRL) != 0;
        if (audio) SDL_LockAudioDevice(audio);
        if (!w2_flow_frame(&in)) quit = 1;
        int serial, when, race;
        w2_flow_song(&serial, &when, &race);
        if (w2_music_have()) w2_music_follow(), w2_music_pump();
        else {
            if (serial != song_seen) song_seen = serial, music_start(when, race);
            music_next();
        }
        if (audio) SDL_UnlockAudioDevice(audio);
        SDL_UpdateTexture(tex, NULL, w2_screen, W2_SCREEN_W * 2);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
    }
    if (audio) SDL_CloseAudioDevice(audio);
    SDL_Quit();
    return 0;
}
