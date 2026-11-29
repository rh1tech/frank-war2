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

/* the desktop editions: the window, the clock, the game's folder (desk.h) */
#include "desk.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font6x8.h"

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0755)
#endif

static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int tex_w, tex_h;
static Uint32 tex_format;

static void set_env(const char *name, const char *value) {
#ifdef _WIN32
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

bool desk_open(const char *title, int w, int h) {
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0"); /* sharp pixels */
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS)) return false;
    /* the largest whole multiple that fits the screen's usable area */
    SDL_Rect area;
    int scale = 2;
    if (!SDL_GetDisplayUsableBounds(0, &area)) {
        scale = 1;
        while ((scale + 1) * w <= area.w - 40 && (scale + 1) * h <= area.h - 60) scale++;
    }
    win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w * scale, h * scale,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) return false;
    SDL_SetWindowMinimumSize(win, w, h);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) return false;
    desk_set_size(w, h);
    SDL_ShowCursor(SDL_DISABLE); /* the game draws its own */
    desk_platform_menu();
    return true;
}

void desk_close(void) {
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    tex = NULL, ren = NULL, win = NULL;
    SDL_Quit();
}

SDL_Window *desk_window(void) { return win; }
SDL_Renderer *desk_renderer(void) { return ren; }

void desk_set_size(int w, int h) {
    SDL_RenderSetLogicalSize(ren, w, h); /* mouse events come in these units too */
}

void desk_present(const void *pixels, int pitch, Uint32 format) {
    int w, h;
    SDL_RenderGetLogicalSize(ren, &w, &h);
    if (!tex || tex_w != w || tex_h != h || tex_format != format) {
        if (tex) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(ren, format, SDL_TEXTUREACCESS_STREAMING, w, h);
        tex_w = w, tex_h = h, tex_format = format;
    }
    SDL_UpdateTexture(tex, NULL, pixels, pitch);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

void desk_toggle_fullscreen(void) {
    bool full = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_SetWindowFullscreen(win, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
}

bool desk_events(void (*on_event)(const SDL_Event *e, void *user), void *user) {
    SDL_Event e;
    bool run = true;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) run = false;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            SDL_Keycode k = e.key.keysym.sym;
            SDL_Keymod m = e.key.keysym.mod;
            if (k == SDLK_F11 || ((m & KMOD_GUI) && k == SDLK_f) ||
                ((m & (KMOD_GUI | KMOD_ALT)) && (k == SDLK_RETURN || k == SDLK_KP_ENTER))) {
                desk_toggle_fullscreen();
                continue;
            }
#ifndef __APPLE__
            if ((m & KMOD_ALT) && k == SDLK_F4) run = false;
#endif
        }
        if (on_event) on_event(&e, user);
    }
    return run;
}

static Uint64 last, step_ticks, acc;

int desk_steps(void) {
    Uint64 now = SDL_GetPerformanceCounter();
    if (!last) {
        last = now, step_ticks = SDL_GetPerformanceFrequency() / DESK_FPS;
        return 1;
    }
    acc += now - last, last = now;
    int n = 0;
    while (acc >= step_ticks && n < 4) acc -= step_ticks, n++;
    if (acc >= step_ticks) acc = 0; /* a long stall (a load, the window dragged): no catching up */
    return n;
}

uint32_t desk_clock_us(void) {
    return (uint32_t)(SDL_GetPerformanceCounter() * 1000000 / SDL_GetPerformanceFrequency());
}

static char home[1024];

/* Windows: one kind of separator in a path, its backslash (elsewhere a
 * backslash is a letter of a name) */
static void native_separators(char *p) {
#ifdef _WIN32
    for (; *p; p++)
        if (*p == '/') *p = '\\';
#else
    (void)p;
#endif
}

const char *desk_home(void) {
    if (!home[0] && getenv("FRANK_WAR2_HOME")) { /* another folder (tests, a portable copy) */
        const char *h = getenv("FRANK_WAR2_HOME");
        size_t n = strlen(h);
        snprintf(home, sizeof home, "%s%s", h, n && (h[n - 1] == '/' || h[n - 1] == '\\') ? "" : "/");
    }
    if (!home[0]) {
        char *p = SDL_GetPrefPath("rh1tech", "FRANK War2");
        if (p) {
            snprintf(home, sizeof home, "%s", p);
            SDL_free(p);
        } else {
            snprintf(home, sizeof home, "./");
        }
    }
    native_separators(home);
    return home;
}

const char *desk_path(char *out, size_t n, const char *rel) {
    snprintf(out, n, "%s%s", desk_home(), rel);
    native_separators(out);
    return out;
}

static void mkdirs(const char *rel) {
    char p[1100];
    desk_path(p, sizeof p, rel);
    make_dir(p);
}

void desk_setenv(desk_edition ed) {
    char p[1100];
    set_env("W2_DATA", desk_path(p, sizeof p, "disc"));
    set_env("W2_DOS", desk_path(p, sizeof p, "dos"));
    set_env("W2_MUSIC", desk_path(p, sizeof p, "music"));
    set_env("W2_CONFIG", desk_path(p, sizeof p, "frank.cfg"));
    mkdirs("save");
    if (ed == DESK_PC) {
        mkdirs("save/pc");
        set_env("W2_SAVES", desk_path(p, sizeof p, "save/pc"));
        set_env("W2_FILMS", desk_path(p, sizeof p, "none")); /* the PC game: no PSX films or music */
    } else {
        set_env("W2_SAVES", desk_path(p, sizeof p, "save"));
    }
#ifdef _WIN32
    set_env("W2_GAME_TRACE", "NUL");
#else
    set_env("W2_GAME_TRACE", "/dev/null");
#endif
}

static bool have(const char *rel) {
    char p[1100];
    FILE *f = fopen(desk_path(p, sizeof p, rel), "rb");
    if (f) fclose(f);
    return f != NULL;
}

bool desk_have_files(desk_edition ed) {
    if (!have("disc/MAINDAT.WAR")) return false;
    if (ed == DESK_PSX) return have("disc/STRAMER.WAR");
    return have("dos/MAINDAT.WAR") && have("dos/REZDAT.WAR") && have("dos/STRDAT.WAR");
}

void desk_text(uint8_t *rgb, int x0, int y0, int scale, const char *s, uint32_t colour) {
    const uint8_t r = (uint8_t)(colour >> 16), g = (uint8_t)(colour >> 8), b = (uint8_t)colour;
    for (int x = x0; *s; s++, x += 6 * scale) {
        unsigned c = (unsigned char)*s;
        const uint8_t *glyph = font6x8[(c >= 32 && c < 127) ? c - 32 : '?' - 32];
        for (int row = 0; row < 8; row++)
            for (int col = 0; col < 6; col++) {
                if (!(glyph[row] & (0x80 >> col))) continue;
                for (int dy = 0; dy < scale; dy++)
                    for (int dx = 0; dx < scale; dx++) {
                        int px = x + col * scale + dx, py = y0 + row * scale + dy;
                        if (px < 0 || px >= 640 || py < 0 || py >= 480) continue;
                        uint8_t *d = rgb + ((size_t)py * 640 + (size_t)px) * 3;
                        d[0] = r, d[1] = g, d[2] = b;
                    }
            }
    }
}

int desk_text_width(const char *s, int scale) { return (int)strlen(s) * 6 * scale; }
