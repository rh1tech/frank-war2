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
 * the desktop editions: the player's disc images into the game's folder, as
 * tools/disc_extract.py, dos_extract.py and rip_music.py do for the SD card:
 *   the PSX disc (MODE2/2352): every file of its root, as is   -> disc/
 *   the PC CD (MODE1/2352): MAINDAT, REZDAT, STRDAT, SFXDAT, SNDDAT -> dos/
 *     (Beyond the Dark Portal's files are kept over Tides of Darkness': they
 *     have both games' campaigns)
 *   the Tides of Darkness CD's audio tracks 2..17 -> music/ast1..16.wav, IMA
 *     ADPCM at 22050 Hz stereo, 2048-byte blocks
 * A .cue (one file, or a file per track), or a lone .bin, .img or .iso.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desk.h"

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#define fseek64 _fseeki64
#define ftell64 _ftelli64
#else
#include <sys/stat.h>
#define make_dir(p) mkdir(p, 0755)
#define fseek64 fseeko
#define ftell64 ftello
#endif

/* ---------------- the image: its tracks and sectors ---------------- */

enum { T_AUDIO, T_MODE1, T_MODE2, T_ISO }; /* T_ISO: 2048-byte sectors */

typedef struct {
    char file[1024];
    int no, type;
    long start, end; /* sectors in its file: [start, end) */
} track;

#define MAX_TRACKS 99
static track tracks[MAX_TRACKS];
static int ntracks;

static long file_sectors(const char *path, int type) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek64(f, 0, SEEK_END);
    long long n = (long long)ftell64(f);
    fclose(f);
    return (long)(n / (type == T_ISO ? 2048 : 2352));
}

static long msf(const char *s) {
    int m = 0, sec = 0, fr = 0;
    sscanf(s, "%d:%d:%d", &m, &sec, &fr);
    return ((long)m * 60 + sec) * 75 + fr;
}

static void dir_of(const char *path, char *out, size_t n) {
    snprintf(out, n, "%s", path);
    char *slash = strrchr(out, '/');
#ifdef _WIN32
    char *bs = strrchr(out, '\\');
    if (!slash || (bs && bs > slash)) slash = bs;
#endif
    if (slash) slash[1] = 0;
    else out[0] = 0;
}

static bool parse_cue(const char *cue) {
    FILE *f = fopen(cue, "r");
    if (!f) return false;
    char dir[1024], line[1200], file[1024] = "";
    dir_of(cue, dir, sizeof dir);
    ntracks = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (isspace((unsigned char)*p)) p++;
        if (!strncmp(p, "FILE", 4)) {
            char *q = strchr(p, '"'), *e = q ? strchr(q + 1, '"') : NULL;
            if (q && e) *e = 0, snprintf(file, sizeof file, "%s%s", dir, q + 1);
        } else if (!strncmp(p, "TRACK", 5) && ntracks < MAX_TRACKS) {
            int no = 0;
            char type[32] = "";
            sscanf(p + 5, "%d %31s", &no, type);
            track *t = &tracks[ntracks++];
            memset(t, 0, sizeof *t);
            snprintf(t->file, sizeof t->file, "%s", file);
            t->no = no, t->start = -1;
            t->type = !strncmp(type, "AUDIO", 5) ? T_AUDIO : !strncmp(type, "MODE2", 5) ? T_MODE2 : T_MODE1;
        } else if (!strncmp(p, "INDEX", 5) && ntracks) {
            int idx = -1;
            char at[32] = "";
            sscanf(p + 5, "%d %31s", &idx, at);
            if (idx == 1) tracks[ntracks - 1].start = msf(at);
        }
    }
    fclose(f);
    for (int i = 0; i < ntracks; i++) {
        track *t = &tracks[i];
        if (t->start < 0) t->start = 0;
        if (i + 1 < ntracks && !strcmp(tracks[i + 1].file, t->file)) t->end = tracks[i + 1].start;
        else t->end = file_sectors(t->file, t->type);
    }
    return ntracks > 0;
}

/* a lone image: its .cue beside it, else one data track found by its sectors */
static bool open_image(const char *path) {
    const char *dot = strrchr(path, '.');
    if (dot && !SDL_strcasecmp(dot, ".cue")) return parse_cue(path);
    char cue[1100];
    snprintf(cue, sizeof cue, "%.*s.cue", dot ? (int)(dot - path) : (int)strlen(path), path);
    FILE *c = fopen(cue, "r");
    if (c) {
        fclose(c);
        if (parse_cue(cue)) return true;
    }
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t s[16];
    static const uint8_t sync[12] = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
    int type = T_ISO;
    if (fseek64(f, 16L * 2352, SEEK_SET) == 0 && fread(s, 1, 16, f) == 16 && !memcmp(s, sync, 12))
        type = s[15] == 2 ? T_MODE2 : T_MODE1;
    fclose(f);
    ntracks = 1;
    memset(&tracks[0], 0, sizeof tracks[0]);
    snprintf(tracks[0].file, sizeof tracks[0].file, "%s", path);
    tracks[0].no = 1, tracks[0].type = type, tracks[0].end = file_sectors(path, type);
    return tracks[0].end > 16;
}

static FILE *img;
static const track *img_track;

static bool sector(const track *t, long lba, uint8_t out[2048]) {
    if (img_track != t) {
        if (img) fclose(img);
        img = fopen(t->file, "rb"), img_track = img ? t : NULL;
        if (!img) return false;
    }
    long long at = t->type == T_ISO ? (long long)(t->start + lba) * 2048
                                    : (long long)(t->start + lba) * 2352 + (t->type == T_MODE2 ? 24 : 16);
    return fseek64(img, at, SEEK_SET) == 0 && fread(out, 1, 2048, img) == 2048;
}

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------------- ISO 9660 ---------------- */

typedef struct {
    char name[64];
    uint32_t lba, size;
    bool dir;
} entry;

/* the records of a directory; returns how many, at most max */
static int read_dir(const track *t, uint32_t lba, uint32_t size, entry *out, int max) {
    int n = 0;
    uint8_t s[2048];
    for (uint32_t k = 0; k < (size + 2047) / 2048; k++) {
        if (!sector(t, (long)(lba + k), s)) break;
        for (int i = 0; i < 2048 && n < max;) {
            int len = s[i];
            if (!len) break;
            int nl = s[i + 32];
            entry *e = &out[n];
            e->lba = le32(s + i + 2), e->size = le32(s + i + 10), e->dir = (s[i + 25] & 2) != 0;
            int j = 0;
            for (; j < nl && j < 63 && s[i + 33 + j] != ';'; j++) e->name[j] = (char)toupper(s[i + 33 + j]);
            e->name[j] = 0;
            if (!(nl == 1 && (s[i + 33] == 0 || s[i + 33] == 1))) n++;
            i += len;
        }
    }
    return n;
}

/* ---------------- the import, on its own thread ---------------- */

typedef struct {
    SDL_mutex *lock;
    char status[160], detail[160];
    double done, total; /* bytes */
    bool busy, error;
    volatile bool cancel; /* the window closed: stop at the next sector */
} progress;
static progress prog;

static void say(bool error, const char *status, const char *detail) {
    SDL_LockMutex(prog.lock);
    snprintf(prog.status, sizeof prog.status, "%s", status);
    snprintf(prog.detail, sizeof prog.detail, "%s", detail ? detail : "");
    prog.error = error;
    SDL_UnlockMutex(prog.lock);
}

static bool copy_file(const track *t, const entry *e, const char *dest) {
    char path[1200];
    desk_path(path, sizeof path, dest);
    FILE *o = fopen(path, "wb");
    if (!o) return false;
    uint8_t s[2048];
    uint32_t left = e->size;
    for (uint32_t k = 0; left; k++) {
        if (prog.cancel || !sector(t, (long)(e->lba + k), s)) {
            fclose(o);
            return false;
        }
        uint32_t n = left < 2048 ? left : 2048;
        if (fwrite(s, 1, n, o) != n) {
            fclose(o);
            return false;
        }
        left -= n, prog.done += n;
    }
    return fclose(o) == 0;
}

/* IMA ADPCM, as ffmpeg's adpcm_ima_wav writes it for rip_music.py */
static const int16_t steps[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t index_step[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

#define BLOCK 2048
#define PER_BLOCK 2041 /* frames: one in the header, 255 groups of 8 */
#define RATE 22050

typedef struct {
    int pred, index;
} adpcm;

static int encode(adpcm *a, int sample) {
    int diff = sample - a->pred, nib = 0, step = steps[a->index], vp = step >> 3;
    if (diff < 0) nib = 8, diff = -diff;
    if (diff >= step) nib |= 4, diff -= step, vp += step;
    step >>= 1;
    if (diff >= step) nib |= 2, diff -= step, vp += step;
    step >>= 1;
    if (diff >= step) nib |= 1, vp += step;
    a->pred += nib & 8 ? -vp : vp;
    a->pred = a->pred > 32767 ? 32767 : a->pred < -32768 ? -32768 : a->pred;
    a->index += index_step[nib];
    a->index = a->index < 0 ? 0 : a->index > 88 ? 88 : a->index;
    return nib;
}

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v), put16(p + 2, v >> 16); }

/* one block from PER_BLOCK stereo frames */
static void encode_block(adpcm a[2], const int16_t (*fr)[2], uint8_t out[BLOCK]) {
    for (int c = 0; c < 2; c++) {
        a[c].pred = fr[0][c];
        put16(out + 4 * c, (uint16_t)fr[0][c]);
        out[4 * c + 2] = (uint8_t)a[c].index, out[4 * c + 3] = 0;
    }
    uint8_t *p = out + 8;
    for (int g = 0; g < 255; g++)
        for (int c = 0; c < 2; c++, p += 4)
            for (int k = 0; k < 8; k += 2) {
                int lo = encode(&a[c], fr[1 + g * 8 + k][c]), hi = encode(&a[c], fr[1 + g * 8 + k + 1][c]);
                p[k / 2] = (uint8_t)(lo | hi << 4);
            }
}

static bool rip_track(const track *t, const char *dest) {
    char path[1200];
    desk_path(path, sizeof path, dest);
    FILE *o = fopen(path, "wb");
    FILE *in = fopen(t->file, "rb");
    if (!o || !in) {
        if (o) fclose(o);
        if (in) fclose(in);
        return false;
    }
    uint8_t head[60] = {0};
    fwrite(head, 1, sizeof head, o); /* written at the end */
    static int16_t frames[PER_BLOCK][2];
    static uint8_t sec[2352], block[BLOCK];
    adpcm a[2] = {{0, 0}, {0, 0}};
    int have = 0;
    uint32_t blocks = 0, total = 0;
    fseek64(in, (long long)t->start * 2352, SEEK_SET);
    for (long s = t->start; s < t->end; s++) {
        if (prog.cancel || fread(sec, 1, 2352, in) != 2352) break;
        prog.done += 2352;
        for (int i = 0; i < 2352; i += 8) { /* two 44.1 kHz frames -> one at 22.05 kHz */
            for (int c = 0; c < 2; c++) {
                int v0 = (int16_t)(sec[i + 2 * c] | sec[i + 2 * c + 1] << 8);
                int v1 = (int16_t)(sec[i + 4 + 2 * c] | sec[i + 4 + 2 * c + 1] << 8);
                frames[have][c] = (int16_t)((v0 + v1) / 2);
            }
            total++;
            if (++have == PER_BLOCK) encode_block(a, (const int16_t (*)[2])frames, block), fwrite(block, 1, BLOCK, o), blocks++, have = 0;
        }
    }
    if (have) { /* the last block, padded with silence */
        memset(frames[have], 0, sizeof frames[0] * (size_t)(PER_BLOCK - have));
        encode_block(a, (const int16_t (*)[2])frames, block), fwrite(block, 1, BLOCK, o), blocks++;
    }
    fclose(in);
    uint32_t data = blocks * BLOCK;
    memcpy(head, "RIFF", 4), put32(head + 4, 52 + data), memcpy(head + 8, "WAVEfmt ", 8);
    put32(head + 16, 20), put16(head + 20, 0x11), put16(head + 22, 2), put32(head + 24, RATE);
    put32(head + 28, (uint32_t)((uint64_t)RATE * BLOCK / PER_BLOCK)), put16(head + 32, BLOCK), put16(head + 34, 4);
    put16(head + 36, 2), put16(head + 38, PER_BLOCK);
    memcpy(head + 40, "fact", 4), put32(head + 44, 4), put32(head + 48, total);
    memcpy(head + 52, "data", 4), put32(head + 56, data);
    fseek64(o, 0, SEEK_SET);
    fwrite(head, 1, sizeof head, o);
    return fclose(o) == 0;
}

static const char *const pc_files[] = {"MAINDAT.WAR", "REZDAT.WAR", "STRDAT.WAR", "SFXDAT.SUD", "SNDDAT.WAR"};

/* the PC CD's files, found anywhere on it (depth-first, as dos_extract.py) */
static int find_pc(const track *t, uint32_t lba, uint32_t size, int depth, entry found[5]) {
    entry *list = malloc(sizeof(entry) * 512);
    if (!list) return 0;
    int n = read_dir(t, lba, size, list, 512), got = 0;
    for (int i = 0; i < n; i++) {
        if (list[i].dir) {
            if (depth < 8) got += find_pc(t, list[i].lba, list[i].size, depth + 1, found);
            continue;
        }
        for (int k = 0; k < 5; k++)
            if (!strcmp(list[i].name, pc_files[k]) && !found[k].lba) found[k] = list[i], got++;
    }
    free(list);
    return got;
}

static void read_text(const char *rel, char *out, size_t n) {
    char p[1200];
    out[0] = 0;
    FILE *f = fopen(desk_path(p, sizeof p, rel), "r");
    if (!f) return;
    if (!fgets(out, (int)n, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
}

static void write_text(const char *rel, const char *s) {
    char p[1200];
    FILE *f = fopen(desk_path(p, sizeof p, rel), "w");
    if (f) fputs(s, f), fputc('\n', f), fclose(f);
}

static bool have_rel(const char *rel);
static char dropped[1024];

static int import_thread(void *unused) {
    (void)unused;
    char mk[1200];
    make_dir(desk_home());
    if (!open_image(dropped)) {
        say(true, "That is not a disc image this game can read.", "A .cue with its .bin or .img, or a .bin, .img or .iso.");
        goto out;
    }
    const track *data = NULL;
    for (int i = 0; i < ntracks && !data; i++)
        if (tracks[i].type != T_AUDIO) data = &tracks[i];
    uint8_t pvd[2048];
    if (!data || !sector(data, 16, pvd) || memcmp(pvd + 1, "CD001", 5)) {
        say(true, "No ISO 9660 data track in this image.", dropped);
        goto out;
    }
    char vol[33];
    memcpy(vol, pvd + 40, 32), vol[32] = 0;
    for (int i = 31; i >= 0 && vol[i] == ' '; i--) vol[i] = 0;
    uint32_t root_lba = le32(pvd + 156 + 2), root_size = le32(pvd + 156 + 10);

    if (data->type == T_MODE2) { /* the PSX disc */
        static entry list[512];
        int n = read_dir(data, root_lba, root_size, list, 512);
        bool psx = false;
        prog.total = 0, prog.done = 0;
        for (int i = 0; i < n; i++) {
            if (!strcmp(list[i].name, "MAINDAT.WAR")) psx = true;
            if (!list[i].dir) prog.total += list[i].size;
        }
        if (!psx) {
            say(true, "This PlayStation disc is not Warcraft II: The Dark Saga.", dropped);
            goto out;
        }
        make_dir(desk_path(mk, sizeof mk, "disc"));
        for (int i = 0; i < n; i++) {
            if (list[i].dir || !strcmp(list[i].name, "ZZZZZZ.ZZZ")) continue;
            char rel[128];
            snprintf(rel, sizeof rel, "disc/%s", list[i].name);
            say(false, "Copying the PSX disc's files...", list[i].name);
            if (!copy_file(data, &list[i], rel)) {
                say(true, "A file could not be copied.", list[i].name);
                goto out;
            }
        }
        say(false, "The PSX disc is in.", "");
        goto out;
    }

    /* a PC CD */
    entry found[5];
    memset(found, 0, sizeof found);
    find_pc(data, root_lba, root_size, 0, found);
    if (!found[0].lba || !found[1].lba || !found[2].lba) {
        say(true, "This CD is not Warcraft II for the PC.", dropped);
        goto out;
    }
    const bool expansion = !strcmp(vol, "WARCRAFT2_X");
    char source[64];
    read_text("dos/SOURCE", source, sizeof source);
    const bool keep_data = !expansion && !strcmp(source, "WARCRAFT2_X") && desk_have_files(DESK_PC);
    const bool music = !strcmp(vol, "WARCRAFT2");
    prog.total = 0, prog.done = 0;
    if (!keep_data)
        for (int k = 0; k < 5; k++) prog.total += found[k].size;
    if (music)
        for (int i = 0; i < ntracks; i++)
            if (tracks[i].type == T_AUDIO) prog.total += (double)(tracks[i].end - tracks[i].start) * 2352;
    if (!keep_data) {
        make_dir(desk_path(mk, sizeof mk, "dos"));
        for (int k = 0; k < 5; k++) {
            if (!found[k].lba) continue;
            char rel[64];
            snprintf(rel, sizeof rel, "dos/%s", pc_files[k]);
            say(false, expansion ? "Copying Beyond the Dark Portal's files..." : "Copying the PC CD's files...", pc_files[k]);
            if (!copy_file(data, &found[k], rel)) {
                say(true, "A file could not be copied.", pc_files[k]);
                goto out;
            }
        }
        write_text("dos/SOURCE", vol);
    }
    if (music) {
        make_dir(desk_path(mk, sizeof mk, "music"));
        for (int i = 0; i < ntracks; i++) {
            if (tracks[i].type != T_AUDIO || tracks[i].no < 2) continue;
            char rel[64], what[64];
            snprintf(rel, sizeof rel, "music/ast%d.wav", tracks[i].no - 1);
            snprintf(what, sizeof what, "CD track %d", tracks[i].no);
            say(false, "Taking the CD's music...", what);
            if (!rip_track(&tracks[i], rel)) {
                say(true, "A music track could not be written.", what);
                goto out;
            }
        }
    }
    if (keep_data) say(false, "The music is in.", "Beyond the Dark Portal's files are kept: they have both campaigns.");
    else if (music) say(false, "The PC CD and its music are in.", "");
    else if (have_rel("music/ast1.wav")) say(false, "Beyond the Dark Portal is in.", "");
    else say(false, "Beyond the Dark Portal is in.", "For the music, drag the Tides of Darkness CD here too.");
out:
    if (img) fclose(img), img = NULL, img_track = NULL;
    prog.busy = false;
    return 0;
}

/* ---------------- the screen ---------------- */

#define W 640
#define H 480
#define C_TEXT 0xE4E4F4u
#define C_HI 0xF0C868u
#define C_DIM 0x969CC8u
#define C_OK 0x78D878u
#define C_ERR 0xFF4840u

static uint8_t screen[H][W][3];

static void fill(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h && j < H; j++)
        for (int i = x; i < x + w && i < W; i++)
            screen[j][i][0] = (uint8_t)(c >> 16), screen[j][i][1] = (uint8_t)(c >> 8), screen[j][i][2] = (uint8_t)c;
}

static void centre(int y, int scale, const char *s, uint32_t c) {
    desk_text(&screen[0][0][0], (W - desk_text_width(s, scale)) / 2, y, scale, s, c);
}

static int need_line(int y, bool ok, bool optional, const char *what, const char *note) {
    desk_text(&screen[0][0][0], 40, y, 2, ok ? "[x]" : "[ ]", ok ? C_OK : optional ? C_DIM : C_HI);
    desk_text(&screen[0][0][0], 96, y, 2, what, ok ? C_TEXT : optional ? C_DIM : C_HI);
    desk_text(&screen[0][0][0], 96, y + 18, 1, note, C_DIM);
    return y + 36;
}

static bool have_rel(const char *rel) {
    char p[1200];
    FILE *f = fopen(desk_path(p, sizeof p, rel), "rb");
    if (f) fclose(f);
    return f != NULL;
}

static void draw(desk_edition ed) {
    memset(screen, 0, sizeof screen);
    fill(0, 0, W, 2, C_HI);
    centre(24, 4, "FRANK War2", C_HI);
    centre(64, 2, ed == DESK_PSX ? "Warcraft II - the PSX edition" : "Warcraft II - the PC edition", C_TEXT);
    int y = 112;
    y = need_line(y, have_rel("disc/MAINDAT.WAR"), false, "The PSX disc",
                  "WarCraft II: The Dark Saga (USA, SLUS-00480) for the PlayStation");
    if (ed == DESK_PC) {
        y = need_line(y, have_rel("dos/REZDAT.WAR"), false, "The PC CD",
                      "Warcraft II: Beyond the Dark Portal (both campaigns), or Tides of Darkness");
        y = need_line(y, have_rel("music/ast1.wav"), true, "The music (optional)",
                      "The audio tracks of the Tides of Darkness CD");
    } else {
        y = need_line(y, have_rel("disc/REDDAT.WAR"), true, "Films and music",
                      "On the PSX disc itself: they come with it");
    }
    y += 8;
    SDL_LockMutex(prog.lock);
    if (prog.busy) {
        centre(y, 2, prog.status, C_TEXT);
        centre(y + 22, 1, prog.detail, C_DIM);
        const int bw = 480, bx = (W - bw) / 2, by = y + 40;
        fill(bx - 2, by - 2, bw + 4, 16, C_DIM), fill(bx, by, bw, 12, 0x101018u);
        int done = prog.total > 0 ? (int)(bw * (prog.done / prog.total)) : 0;
        fill(bx, by, done > bw ? bw : done, 12, C_HI);
    } else {
        if (prog.status[0]) {
            centre(y, 2, prog.status, prog.error ? C_ERR : C_OK);
            centre(y + 22, 1, prog.detail, C_DIM);
        }
        const bool ready = desk_have_files(ed);
        centre(y + 46, 2, "Drag a disc image (.cue) onto this window.", C_TEXT);
        if (ready) centre(y + 74, 2, "Press Enter to play.", C_HI);
    }
    SDL_UnlockMutex(prog.lock);
    char p[1200];
    snprintf(p, sizeof p, "Your files go to: %s", desk_home());
    if (strlen(p) > 102) memmove(p + 21, p + strlen(p) - 81, 82), memcpy(p + 18, "...", 3);
    desk_text(&screen[0][0][0], 16, H - 66, 1, p, C_DIM);
    fill(16, H - 52, W - 32, 1, 0x30304Au);
    centre(H - 44, 1, "FRANK War2 " W2_VERSION "  (c) 2026 Mikhail Matveev, rh1.tech  -  github.com/rh1tech/frank-war2", C_TEXT);
    centre(H - 31, 1, "Free software under the GNU GPL 3.0. Warcraft II (c) 1995-1997 Blizzard Entertainment.", C_DIM);
    centre(H - 18, 1, "An unofficial fan project, not affiliated with Blizzard. No game data is included.", C_DIM);
}

typedef struct {
    bool enter, drop;
} screen_input;

static void on_event(const SDL_Event *e, void *user) {
    screen_input *in = user;
    if (e->type == SDL_KEYDOWN && (e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER))
        in->enter = true;
    if (e->type == SDL_DROPFILE) {
        if (!prog.busy) snprintf(dropped, sizeof dropped, "%s", e->drop.file), in->drop = true;
        SDL_free(e->drop.file);
    }
}

static bool queued, importing;

bool desk_importing(void) { return importing && !prog.busy; }

void desk_import_file(const char *path) {
    snprintf(dropped, sizeof dropped, "%s", path);
    queued = true;
}

bool desk_import_screen(desk_edition ed) {
    if (!prog.lock) prog.lock = SDL_CreateMutex();
    int old_w, old_h;
    SDL_RenderGetLogicalSize(desk_renderer(), &old_w, &old_h);
    desk_set_size(W, H);
    SDL_ShowCursor(SDL_ENABLE);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    importing = true;
    bool play = false;
    for (;;) {
        screen_input in = {false, queued};
        queued = false;
        if (!desk_events(on_event, &in)) break;
        if (in.drop) {
            prog.busy = true, prog.error = false, prog.done = 0, prog.total = 1;
            say(false, "Reading the disc image...", dropped);
            SDL_DetachThread(SDL_CreateThread(import_thread, "import", NULL));
        }
        if (in.enter && !prog.busy && desk_have_files(ed)) {
            play = true;
            break;
        }
        draw(ed);
        desk_present(screen, W * 3, SDL_PIXELFORMAT_RGB24);
    }
    importing = false;
    prog.cancel = true; /* closed during an import: it stops at its next sector */
    while (prog.busy) SDL_Delay(10);
    prog.cancel = false;
    SDL_ShowCursor(SDL_DISABLE);
    desk_set_size(old_w, old_h);
    return play;
}
