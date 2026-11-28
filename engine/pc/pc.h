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

/* frank-war2 PC interface: the DOS game's look at 640 x 480, drawn from the
 * PC CD's files (MAINDAT, REZDAT, STRDAT, SFXDAT, SNDDAT in $W2_DOS). */
#ifndef W2_PC_H
#define W2_PC_H

#include <stdint.h>
#include <stddef.h>

#define PC_W 640
#define PC_H 480

/* ---- the PC CD's archives (dosdat.c) ---- */

enum { PC_MAIN, PC_REZ, PC_STR, PC_SFX, PC_SND, PC_FILES };

int pc_dat_open(void); /* 0, or -1 when MAINDAT is missing (the others are optional) */
void pc_dat_close(void);
/* entry k of a file, unpacked into a new buffer (free() it); NULL when absent */
uint8_t *pc_dat_load(int file, unsigned k, uint32_t *size);
/* where a stored (not packed) entry's bytes lie in its file, for streaming; 0 or -1 */
int pc_dat_span(int file, unsigned k, uint32_t *offset, uint32_t *size);
size_t pc_dat_read(int file, uint32_t offset, void *dst, size_t len);

/* ---- the picture (gfx.c) ---- */

/* the frame shown: palette indices; drawing goes to pc_dst (the frame, or a back buffer) */
extern uint8_t pc_frame[PC_H][PC_W];
extern uint8_t (*pc_dst)[PC_W];
/* the palette, 8-bit RGB; pc_palette_serial changes with every change, pc_palette_base only
 * when a palette is set (not with the cycling) */
extern uint8_t pc_palette[256][3];
extern uint32_t pc_palette_serial, pc_palette_base;
void pc_set_palette(const uint8_t *vga, int first, int count); /* 6-bit VGA values */
void pc_palette_cycle(void); /* once a game frame: the tileset's colour cycling */

/* a GRP sprite set held in memory */
typedef struct pc_grp {
    const uint8_t *data;
    uint32_t size;
    uint16_t frames, w, h;
    uint8_t raw; /* frames stored as w x h bytes, no transparency */
} pc_grp;

int pc_grp_init(pc_grp *g, const uint8_t *data, uint32_t size); /* 0 or -1 */

/* the clip rectangle for every drawing call (x1, y1 excluded) */
typedef struct pc_rect {
    int x0, y0, x1, y1;
} pc_rect;
extern pc_rect pc_clip;
void pc_clip_all(void);

/* frame f of g with its box's top left at (x, y); mirrored left to right; remap: NULL or 256 bytes */
void pc_blit(const pc_grp *g, int f, int x, int y, int mirror, const uint8_t *remap);
/* the same, only every other pixel (a checkerboard), for ghosts */
void pc_blit_dither(const pc_grp *g, int f, int x, int y, const uint8_t *remap);
void pc_fill(int x, int y, int w, int h, uint8_t c);
void pc_box(int x, int y, int w, int h, uint8_t c); /* an outline */
/* a plain bitmap entry (u16 w, u16 h, w*h bytes) at (x, y) */
void pc_bitmap(const uint8_t *bmp, int x, int y);
void pc_bitmap_remap(const uint8_t *bmp, int x, int y, const uint8_t *remap);
/* the player colours: the remap table of owner slot s */
const uint8_t *pc_player_remap(int slot);
uint8_t pc_nearest(int r, int g, int b); /* the palette entry nearest the colour */
/* another palette's colours as the nearest entries of the one shown (slot: the caller's table) */
const uint8_t *pc_remap_from(const uint8_t *vga, int slot);

/* fonts (MAINDAT 279..283) */
typedef struct pc_font {
    const uint8_t *data;
    uint8_t first, last, height;
} pc_font;
enum { PC_FONT_HUGE = 0, PC_FONT_LARGE = 1, PC_FONT_MEDIUM = 2, PC_FONT_GAME = 3, PC_FONT_SMALL = 4, PC_FONTS = 5 };
extern pc_font pc_fonts[PC_FONTS];
int pc_fonts_load(void);
/* text at (x, y) in colour set c; returns the pen's x */
enum { PC_INK_WHITE, PC_INK_YELLOW, PC_INK_GREY, PC_INK_RED, PC_INKS };
int pc_text(int font, int x, int y, const char *s, int ink);
int pc_text_width(int font, const char *s);

/* ---- the map view (view.c) ---- */

#define PC_VIEW_X 176
#define PC_VIEW_Y 16
#define PC_VIEW_W 448
#define PC_VIEW_H 448

int pc_view_load(int era); /* the era's terrain and sprites; 0 or -1 */
int pc_view_map(unsigned map_id); /* after a map is loaded: its DOS tiles; 0 or -1 */
/* the view with its top left at map pixel (vx, vy) (simulation pixels) */
void pc_view_draw(int vx, int vy);
extern int pc_view_all; /* everything shown, no fog (testing) */
extern void (*pc_view_overlay)(void); /* drawn over each band of the view, clipped to it */
int pc_view_era(void);
uint8_t pc_view_cell_colour(int k); /* the minimap's colour of cell k */
const pc_grp *pc_view_sprite(int group);

/* ---- the game screen (game.c, hud.c) ---- */

typedef struct pc_input {
    int mx, my;                       /* the mouse */
    int left_down, left_up, left_held, right_down;
    int shift, ctrl, alt;
    int key;                          /* a key pressed: ASCII (letters lower case), 27, 13, PC_KEY_* */
    int arrow_x, arrow_y;             /* arrow keys held: -1, 0, 1 */
} pc_input;
#define PC_KEY_F1 0x101 /* F1..F12: 0x101..0x10C */
#define PC_KEY_F10 0x10A
#define PC_KEY_PAUSE 0x120

enum { PC_GAME_ON, PC_GAME_MENU, PC_GAME_WON, PC_GAME_LOST };
int pc_game_begin(void); /* a game the host has just set up; 0 or -1 */
int pc_game_frame(const pc_input *in); /* one video frame: PC_GAME_* */
void pc_game_draw(void);
void pc_game_view(int *vx, int *vy);
void pc_game_set_view(int vx, int vy);
int pc_cursor_shape(void);                 /* the cursor for this frame: 0..21, -1 none */
int pc_cursors_load(void);
extern int pc_menu_cursor;                 /* the shape outside the game (-1: the game's)*/
void pc_cursor_draw(uint8_t *rgb, int shape, int x, int y); /* into a 640 x 480 RGB picture, hot spot at (x, y) */
const uint8_t *pc_cursor_rgb(void); /* the cursors' own palette, 8-bit RGB */
void pc_hud_invalidate(void); /* the panels drawn again in full (after another screen) */
/* a cursor's pixels (w x h, 0 transparent, in pc_cursor_rgb's colours) and hot spot, or NULL */
const uint8_t *pc_cursor_bits(int shape, int *w, int *h, int *hx, int *hy);
int pc_strings_load(void);
int pc_flow_begin(void);                   /* the title (after the host has opened the data); 0 or -1 */
int pc_flow_frame(const pc_input *in);     /* one video frame of everything; 0: quit */
void pc_flow_test_result(int won);         /* testing: the game ends now */
extern uint32_t (*pc_clock_us)(void);      /* the platform's clock, for the timings (optional) */
extern void (*pc_idle)(void);              /* called during long loads (the board keeps its sound fed) */
extern void (*pc_before_view)(void);       /* the platform's wait before the view is drawn (optional) */
extern uint32_t pc_perf_us[6];             /* the last frame: game step, drawing; terrain, sprites, fog, panels */

/* ---- the board's settings (settings.c, F12) ---- */

typedef struct pc_settings_t {
    int output; /* 1 HDMI, 0 the I2S DAC */
    int volume; /* 0..10 */
    int sound;  /* effects on */
    int music;  /* music on */
    int mouse;  /* 1..10 */
} pc_settings_t;
extern pc_settings_t pc_settings;
extern void (*pc_settings_apply)(void); /* the platform takes them up (optional) */
extern void (*pc_restart)(void);        /* the platform's restart (optional) */
void pc_settings_load(void);            /* $W2_CONFIG (/war2/frank.cfg) */

/* ---- sounds (sounds.c) ---- */

int pc_sounds_load(int race); /* the race's voices and effects; 0 or -1 */
int pc_wav_decode(const uint8_t *d, uint32_t n, int16_t **pcm, int *len, int *rate);
int pc_wav_data(const uint8_t *d, uint32_t n, const uint8_t **data, int *len, int *rate, int *bits);

#endif
