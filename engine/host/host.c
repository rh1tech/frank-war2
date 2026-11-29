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

/* frank-war2 engine: the host. It opens the game's data, sets a game up and
 * plays it, and can write a trace of the simulation's state for tests.
 * There is no interface here: the hooks it would serve do nothing. */
#include "aistate.h"
#include "archive.h"
#include "commands.h"
#include "fog.h"
#include "hooks.h"
#include "host.h"
#include "ids.h"
#include "map.h"
#include "mapload.h"
#include "newgame.h"
#include "play.h"
#include "players.h"
#include "rng.h"
#include "setup.h"
#include "storage.h"
#include "voices.h"
#include "tables.h"
#include "tick.h"
#include "world.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIRST_CAMPAIGN_MAP 1046  /* Tides of Darkness, 28 maps */
#define FIRST_BTDP_MAP 1255      /* Beyond the Dark Portal, 24 maps */
#define TIDES_MISSIONS 28
#define CUSTOM_MAP0 1281
#define CH_NO_VICTORY 0x200u
#define MAX_SPEED 6
#define DEMO_SPEED 4 /* the default speed */
#define MODE_VICTORY 6
#define MODE_LOSS 7
#define MAP_RACE 2

/* ---- settings ---- */

static struct {
    int campaign, human, demo;
    unsigned map;
    int race, era, res;
    long ticks;
} cfg = {0, 0, 0, 0, MAP_RACE, -1, 0, 36000};

static const char *env(const char *name, const char *dflt) {
    const char *v = getenv(name);
    return v && *v ? v : dflt;
}

static void read_settings(void) {
    const char *race = env("W2_GAME_RACE", NULL), *era = env("W2_GAME_ERA", NULL), *res = env("W2_GAME_RES", NULL);
    long map = strtol(env("W2_GAME_MAP", "0"), NULL, 0);
    cfg.campaign = !strcmp(env("W2_GAME_MODE", "custom"), "campaign");
    cfg.human = cfg.campaign || atoi(env("W2_GAME_HUMAN", "0"));
    cfg.ticks = strtol(env("W2_GAME_TICKS", "36000"), NULL, 0);
    cfg.map = cfg.campaign || map >= 1000 ? (unsigned)map : CUSTOM_MAP0 + (unsigned)map;
    if (race) cfg.race = race[0] == 'o' ? 1 : 0;
    if (era) cfg.era = era[0] == 'f' ? 0 : era[0] == 'w' ? (era[1] == 'i' ? 1 : 2) : era[0] == 's' ? 3 : -1;
    if (res) cfg.res = res[0] == 'l' ? 1 : res[0] == 'm' ? 2 : res[0] == 'h' ? 3 : 0;
}

/* ---- the trace ---- */

static FILE *trace;
static long ticks_run;
static int over_mode;
static unsigned long rng_count[256];

static void count_rng(unsigned site) { rng_count[site & 0xFF]++; }

typedef struct {
    uint64_t h;
    FILE *dump; /* the text form too (W2_GAME_DUMP), or NULL */
} hasher;
static FILE *dump_f;
static long dump_from = -1, dump_to = -1;

static void h_bytes(hasher *s, const void *p, size_t n) {
    const uint8_t *b = p;
    while (n--) s->h = (s->h ^ *b++) * 0x100000001b3ULL;
}

static void h_printf(hasher *s, const char *fmt, ...) {
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof line) n = sizeof line - 1;
    h_bytes(s, line, (size_t)n);
    if (s->dump) fputs(line, s->dump);
}

static int slot_of(const w2_unit *u) { return u ? (int)(u - w2_units) : -1; }

static void hash_players(hasher *s) {
    h_printf(s, "R %08lx\n", (unsigned long)w2_rng_state());
    for (int p = 0; p < W2_PLAYER_SLOTS; p++)
        h_printf(s, "P %d %u %u ai%u %ld %ld %ld\n", p, w2_owner_type[p], w2_side[p], w2_ai_script[p], (long)w2_gold[p],
                 (long)w2_lumber[p], (long)w2_oil[p]);
}

static void hash_units(hasher *s) {
    for (int i = 0; i < W2_UNIT_SLOTS; i++) {
        const w2_unit *u = &w2_units[i];
        const w2_anim *a = &u->anim;
        if (u->sflags & SFB_FREE) continue;
        h_printf(s, "U %d t%u o%u px%d,%d m%d,%d hp%u mp%u a%u,%u s%u,%u,%u,%u uf%04x sf%04x af%04x sp%u,%d,%u,%u,%u fire%u atk%d", i,
                 u->type, u->owner, a->pix.x, a->pix.y, u->at.x, u->at.y, u->hp, u->mp, u->order, u->next_order, a->action,
                 a->frame, a->face, a->timer, u->uflags, u->sflags & ~SFB_SELECTED, u->ai_flags, u->invis_time,
                 u->haste_time, u->armor_time, u->rage_time, u->spells, u->reload, slot_of(u->attacker));
        uint32_t tf = w2_type_flags[u->type];
        if (tf & 0x1Fu) {
            const w2_target *t = &u->task.target;
            const w2_man *m = &u->role.man;
            h_printf(s, " tg%d,%d,%d,%d,%u bt%u,%d,%d man%u,%u,%u,%u", slot_of(t->goal_unit), t->goal.x, t->goal.y, t->steps,
                     t->retarget, t->build_type, t->build_at.x, t->build_at.y, m->counter, m->flags, m->cargo,
                     m->attack_timer);
        } else if (tf & TFB_BUILDING) {
            const w2_bldg *b = &u->task.bldg;
            const w2_work *w = &u->role.work;
            h_printf(s, " bl%u,%u,%u,%u w%u g%u amt%d hpr%d,%d", w->job, w->job_arg, w->progress, w->total, b->workers,
                     b->gold, b->built, b->hp_err, b->hp_step);
        }
        h_printf(s, " ai%d,%d,%u,%u,%u\n", u->ai.dest.x, u->ai.dest.y, u->ai.order, u->ai.flags, u->ai.wait);
    }
}

static void hash_missiles(hasher *s) {
    for (int i = 0; i < W2_MISSILE_SLOTS; i++) {
        const w2_missile *b = &w2_missiles[i];
        if (b->flags & 0x01) continue;
        h_printf(s, "B %d t%u f%02x a%u d%u life%d ud%d px%d,%d own%d tg%d,%d,%d\n", i, b->type, b->flags, b->order,
                 b->damage, b->life, b->data, b->anim.pix.x, b->anim.pix.y, slot_of(b->owner),
                 slot_of(b->target.goal_unit), b->target.goal.x, b->target.goal.y);
    }
}

static void write_end(const char *how) {
    fprintf(trace, "# rng");
    for (int i = 0; i < 256; i++)
        if (rng_count[i]) fprintf(trace, " %02x:%lu", i, rng_count[i]);
    fprintf(trace, "\n# end tick=%ld %s\n", ticks_run, how);
}

static int hashing = 1; /* the state snapshot of the trace; games for a player skip it unless traced */

void w2_tick_done(void) {
    if (!hashing) {
        ticks_run++;
        return;
    }
    hasher hs[6];
    size_t n = (size_t)w2_map_size * w2_map_size;
    FILE *d = dump_f && ticks_run >= dump_from && ticks_run <= dump_to ? dump_f : NULL;
    if (d) fprintf(d, "T %ld\n", ticks_run);
    for (int g = 0; g < 6; g++) hs[g].h = 0xcbf29ce484222325ULL, hs[g].dump = g < 3 ? d : NULL;
    hash_units(&hs[0]);
    hash_missiles(&hs[1]);
    hash_players(&hs[2]);
    h_bytes(&hs[3], w2_cells, n * 2), h_bytes(&hs[3], w2_squares, n * 2);
    h_bytes(&hs[4], w2_fog_local, n), h_bytes(&hs[4], w2_fog_grey, n), h_bytes(&hs[4], w2_fog_all, n);
    h_bytes(&hs[5], w2_trav, n), h_bytes(&hs[5], w2_regions, n * 2);
    uint64_t all = 0xcbf29ce484222325ULL;
    for (int g = 0; g < 6; g++) all = (all ^ hs[g].h) * 0x100000001b3ULL;
    fprintf(trace, "%ld %016llx u=%016llx b=%016llx p=%016llx m=%016llx f=%016llx a=%016llx\n", ticks_run,
            (unsigned long long)all, (unsigned long long)hs[0].h, (unsigned long long)hs[1].h,
            (unsigned long long)hs[2].h, (unsigned long long)hs[3].h, (unsigned long long)hs[4].h,
            (unsigned long long)hs[5].h);
    ticks_run++;
}

/* ---- the command stream ---- */

typedef struct {
    long tick;
    int player, type, len;
    uint8_t data[128];
} command;
static command *cmds;
static int ncmds, next_cmd;

static int hexval(int c) { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; }

static void load_commands(const char *path) {
    FILE *f = path ? fopen(path, "r") : NULL;
    char line[1024];
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        command c;
        int used = 0;
        if (line[0] != 'C' || sscanf(line, "C %ld %d %d %n", &c.tick, &c.player, &c.type, &used) < 3) continue;
        c.len = 0;
        for (const char *h = line + used; h[0] > ' ' && h[1] > ' ' && c.len < (int)sizeof c.data; h += 2)
            c.data[c.len++] = (uint8_t)(hexval(h[0]) << 4 | hexval(h[1]));
        cmds = realloc(cmds, sizeof *cmds * (size_t)(ncmds + 1));
        cmds[ncmds++] = c;
    }
    fclose(f);
}

/* the local interface's packets, oldest first */
#define QUEUE 64
static command queue[QUEUE];
static int q_head, q_count;

void w2_host_send(int type, const uint8_t *data, int len) {
    if (q_count == QUEUE || len > (int)sizeof queue[0].data) return;
    command *c = &queue[(q_head + q_count++) % QUEUE];
    c->type = type, c->len = len, c->player = w2_local_slot;
    memcpy(c->data, data, (size_t)len);
}

int w2_packet_turn(void) {
    w2_in_commands = 1;
    for (int p = 0; p < 8; p++) {
        if (w2_owner_type[p] != OWNER_HUMAN) continue;
        w2_active_slot = (uint8_t)p;
        const command *c;
        if (next_cmd < ncmds && cmds[next_cmd].player == p && cmds[next_cmd].tick <= ticks_run) {
            c = &cmds[next_cmd++];
        } else if (p == w2_local_slot && q_count) {
            c = &queue[q_head];
            q_head = (q_head + 1) % QUEUE, q_count--;
        } else {
            continue;
        }
        fprintf(trace, "C %ld %d %d ", ticks_run, c->player, c->type);
        for (int i = 0; i < c->len; i++) fprintf(trace, "%02x", c->data[i]);
        fprintf(trace, "\n");
        w2_command(p, c->type, c->data, c->len);
    }
    w2_active_slot = w2_local_slot;
    w2_in_commands = 0;
    return 1;
}

/* ---- the game's hooks ---- */

static uint8_t *pud;
static size_t pud_len;
static int paused, speed = MAX_SPEED;

int w2_mission_index(void) {
    if (!cfg.campaign) return -1;
    return cfg.map >= FIRST_BTDP_MAP ? TIDES_MISSIONS + (int)(cfg.map - FIRST_BTDP_MAP) : (int)(cfg.map - FIRST_CAMPAIGN_MAP);
}

int w2_load_map_header(void) {
    int32_t n = w2_arc_size(cfg.map);
    if (n <= 0) return -1;
    free(pud);
    pud = malloc((size_t)n);
    pud_len = w2_arc_read(cfg.map, 0, pud, (size_t)n);
    return w2_map_header(pud, pud_len);
}

static int opponents, one_peasant, custom_era = -1; /* the next custom game's options */

void w2_host_custom(int n, int peasant, int era) { opponents = n, one_peasant = peasant, custom_era = era; }

int w2_load_map_body(void) { return w2_map_body(pud, pud_len, cfg.campaign || !cfg.human ? 0 : one_peasant); }
int w2_map_era(void) { return cfg.campaign || cfg.era < 0 ? w2_era : cfg.era; }

/* the players' set-up (a test game: every slot a computer) */
void w2_setup_players(void) {
    if (cfg.demo) {
        w2_setup_demo();
        w2_drop_unused_slots();
        w2_setup_enemies(1);
        return;
    }
    if (cfg.campaign) {
        w2_setup_campaign();
    } else {
        w2_setup_custom(cfg.race, cfg.human ? opponents : 8, 0);
        w2_setup_resources(cfg.res);
    }
    w2_drop_unused_slots();
    w2_setup_enemies(0);
    if (cfg.human) return;
    w2_cheats |= CH_NO_VICTORY;
    w2_owner_type[w2_local_slot] = OWNER_COMPUTER;
    for (int i = 0; i < W2_PLAYER_SLOTS - 1; i++)
        for (int j = 0; j < W2_PLAYER_SLOTS - 1; j++)
            w2_enemy[i][j] = i != j && w2_owner_type[i] == OWNER_COMPUTER && w2_owner_type[j] == OWNER_COMPUTER;
}

void w2_minimap_update(void) {
    if (w2_minimap_due(0)) w2_minimap_drawn(); /* the view never scrolls here */
}

int w2_game_paused(void) { return paused; }
int w2_game_speed(void) { return speed; }
void w2_cmd_pause(int on) { paused = on; }
void w2_cmd_speed(int s) { speed = s; }
int w2_demo_mode(void) { return cfg.demo; }
void w2_game_won(void) { over_mode = MODE_VICTORY; }
void w2_game_lost(void) { over_mode = MODE_LOSS; }
void w2_fatal_action(struct w2_unit *u) {
    fprintf(stderr, "engine: an action for type %d\n", u->type);
    exit(5);
}

/* the front end's sound (engine/ui/sound.c), when there is one */
void (*w2_host_sound)(int event, void *u, int a, int b, int c);
static void ev(int event, void *u, int a, int b, int c) {
    if (w2_host_sound) w2_host_sound(event, u, a, b, c);
}

/* the front end's auto-build and auto-upgrade (engine/ui/autobuild.c), when there is one */
void (*w2_host_auto)(int event, void *b, int x, int y);
static void au(int event, void *b, int x, int y) {
    if (w2_host_auto) w2_host_auto(event, b, x, y);
}

/* no interface */
void w2_anim_sound(int sound, struct w2_unit *u) { (void)sound, ev(W2_SND_ANIM, u, 0, 0, 0); }
void w2_auto_build_poll(void) { au(W2_AUTO_POLL, NULL, 0, 0); }
void w2_auto_train_convert(struct w2_unit *b, int from, int into) { au(W2_AUTO_CONVERT, b, from, into); }
void w2_auto_train_done(struct w2_unit *b) { au(W2_AUTO_TRAIN_DONE, b, 0, 0); }
void w2_auto_upgrade(struct w2_unit *b) { au(W2_AUTO_UPGRADE, b, 0, 0); }
void w2_auto_upgrade_done(struct w2_unit *b) { au(W2_AUTO_UPGRADE_DONE, b, 0, 0); }
void w2_capture_shown(struct w2_unit *u) { (void)u; }
void w2_cheat_shown(uint32_t what, int from) { au(W2_AUTO_CHEAT, NULL, (int)what, from); }
void w2_cmd_chat(const uint8_t *data, int len) { (void)data, (void)len; }
void w2_cmd_left(int player, int type) { (void)player, (void)type; }
void w2_cost_failed(int short_of) { au(W2_AUTO_COST, NULL, short_of, 0); }
void w2_count_shown(const struct w2_unit *u, unsigned before, int d) { (void)u, (void)before, (void)d; }
static int demo_over;
void w2_demo_over(void) { demo_over = 1; }
void w2_display_masks(void) {}
void w2_display_start(void) {}
void w2_foundation_shown(struct w2_unit *b) { (void)b; }
void w2_frame_shown(void) {}
void w2_game_reset_shown(void) {}
void w2_hit_alert(struct w2_unit *t) { ev(W2_SND_HIT, t, 0, 0, 0); }
void w2_interface_start(void) {}
void w2_local_unselected(struct w2_unit *u) { (void)u; }
void w2_map_start_view(int x, int y) { (void)x, (void)y; }
void w2_mark_upgrade_done(struct w2_unit *b, int parm) { au(W2_AUTO_MARK, b, parm, 0); }
void w2_missile_redraw(struct w2_missile *m) { (void)m; }
void w2_missile_sound(struct w2_missile *m) { ev(W2_SND_MISSILE, m, 0, 0, 0); }
void w2_net_reset(void) {}
void w2_panel_refresh(void) {}
void w2_redraw(struct w2_unit *u) { (void)u; }
void w2_rubble_erased(struct w2_unit *u) { (void)u; }
void w2_rubble_shown(struct w2_unit *u) { (void)u; }
void w2_say(const struct w2_unit *u, int what, int code) { (void)u, (void)what, (void)code; }
void w2_selection_colors(void) {}
void w2_sound_ack(struct w2_unit *u) { ev(W2_SND_ACK, u, 0, 0, 0); }
void w2_sound_attack(struct w2_unit *u) { ev(W2_SND_ATTACK, u, 0, 0, 0); }
void w2_sound_build(struct w2_unit *b) { ev(W2_SND_BUILD, b, 0, 0, 0); }
void w2_sound_build_done(struct w2_unit *w) { ev(W2_SND_BUILD_DONE, w, 0, 0, 0); }
void w2_sound_building_killed(struct w2_unit *u) { ev(W2_SND_BUILDING_KILLED, u, 0, 0, 0); }
void w2_sound_capture(struct w2_unit *u) { ev(W2_SND_CAPTURE, u, 0, 0, 0); }
void w2_sound_dock(struct w2_unit *u) { ev(W2_SND_DOCK, u, 0, 0, 0); }
void w2_sound_explode(int x, int y) { ev(W2_SND_EXPLODE, NULL, x, y, 0); }
void w2_sound_harvest(struct w2_unit *u) { ev(W2_SND_HARVEST, u, 0, 0, 0); }
void w2_sound_man_killed(struct w2_unit *u) { ev(W2_SND_MAN_KILLED, u, 0, 0, 0); }
void w2_sound_rescue(struct w2_unit *u) { ev(W2_SND_RESCUE, u, 0, 0, 0); }
void w2_sound_tower(struct w2_unit *u) { ev(W2_SND_TOWER, u, 0, 0, 0); }
void w2_sound_trained(int type) { ev(W2_SND_TRAINED, NULL, type, 0, 0); }
void w2_spell_sound(struct w2_unit *u, int order) { ev(W2_SND_SPELL, u, order, 0, 0); }
void w2_spell_sound_at(int px, int py, int order) { ev(W2_SND_SPELL_AT, NULL, px, py, order); }
void w2_unit_unlisted(struct w2_unit *u) { (void)u; }
void w2_units_shown_reset(void) {}
void w2_victory_multiplayer(void) {}
void w2_view_center(int x, int y) { (void)x, (void)y; }

/* ---- the data and the game ---- */

/* the archives are read by offset: unbuffered, so that a seek never goes back over a read-ahead (on
 * the board's FAT file system a backward seek walks the file's clusters from its start) */
static FILE *open_archive(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) setvbuf(f, NULL, _IONBF, 0);
    return f;
}

static size_t read_file(void *file, uint32_t offset, void *dst, size_t len) {
    if (fseek((FILE *)file, (long)offset, SEEK_SET)) return 0;
    return fread(dst, 1, len, (FILE *)file);
}



int w2_host_running(void) { return !over_mode && ticks_run < cfg.ticks; }

static int opened, language;
static FILE *files[5];

/* the data set of a language (0 English, 1 German, 2 French, 3 Spanish, 4 Italian) */
static FILE *open_set(const char *kind, char *path, size_t size) {
    static const char *const sets[5] = {"AMER", "GERM", "FREN", "SPAN", "ITAL"};
    snprintf(path, size, "%s/%s%s.WAR", env("W2_DATA", "build/disc"), kind, sets[language % 5]);
    FILE *f = open_archive(path);
    if (!f && language) {
        snprintf(path, size, "%s/%sAMER.WAR", env("W2_DATA", "build/disc"), kind);
        f = open_archive(path);
    }
    return f;
}

int w2_host_open(void) {
    char path[1024];
    if (opened) return 0;
    snprintf(path, sizeof path, "%s/MAINDAT.WAR", env("W2_DATA", "build/disc"));
    FILE *maindat = open_archive(path);
    if (!maindat || w2_arc_open(maindat, read_file)) {
        fprintf(stderr, "engine: cannot open %s\n", path);
        return 3;
    }
    files[0] = maindat;
    FILE *strings = open_set("STR", path, sizeof path); /* the interface's texts; optional */
    if (strings && w2_arc_open(strings, read_file)) fclose(strings), strings = NULL;
    files[1] = strings;
    FILE *speech = open_set("SND", path, sizeof path); /* the spoken briefings; optional */
    if (speech && w2_arc_open(speech, read_file)) fclose(speech), speech = NULL;
    files[2] = speech;
    snprintf(path, sizeof path, "%s/MUDDAT.CUD", env("W2_FILMS", env("W2_DATA", "build/disc")));
    FILE *films = open_archive(path); /* the films; optional */
    if (films && w2_arc_open(films, read_file)) fclose(films), films = NULL;
    files[3] = films;
    snprintf(path, sizeof path, "%s/REDDAT.WAR", env("W2_FILMS", env("W2_DATA", "build/disc")));
    FILE *music = open_archive(path); /* the music, beside the films; optional */
    if (music && w2_arc_open(music, read_file)) fclose(music), music = NULL;
    files[4] = music;
    opened = 1;
    return 0;
}

void w2_host_close(void) {
    w2_arc_close_all();
    for (int i = 0; i < 5; i++)
        if (files[i]) fclose(files[i]), files[i] = NULL;
    opened = 0;
}

int w2_host_language(int code) {
    if (code == language && opened) return 0;
    w2_host_close();
    language = code;
    return w2_host_open();
}

/* a test game set up from cfg */
static int start_game(void) {
    w2_storage_reset();
    over_mode = 0, ticks_run = 0, paused = 0, speed = MAX_SPEED, q_head = q_count = 0;
    fprintf(trace, "# engine mode=%s map=%u human=%d\n", cfg.campaign ? "campaign" : "custom", cfg.map, cfg.human);
    w2_fog_enabled = 1;
    w2_custom_game = (uint8_t)!cfg.campaign;
    w2_rng_hook = count_rng;
    if (w2_new_game()) {
        fprintf(stderr, "engine: map %u rejected\n", cfg.map);
        return 4;
    }
    w2_play_start();
    w2_packet_turn(); /* the first packet turn, before the main loop */
    return 0;
}

int w2_host_setup(void) {
    int r = w2_host_open();
    if (r) return r;
    read_settings();
    trace = fopen(env("W2_GAME_TRACE", "engine.trace"), "w");
    if (!trace) return 3;
    load_commands(env("W2_GAME_CMDS", NULL));
    const char *range = env("W2_GAME_DUMP", NULL);
    if (range) {
        char dp[1024];
        if (sscanf(range, "%ld-%ld", &dump_from, &dump_to) == 1) dump_to = dump_from;
        snprintf(dp, sizeof dp, "%s.dump", env("W2_GAME_TRACE", "engine.trace"));
        dump_f = fopen(dp, "w");
    }
    return start_game();
}

int w2_host_game(int campaign, unsigned map, int race, int res) {
    int r = w2_host_open();
    if (r) return r;
    if (!trace) trace = fopen(env("W2_GAME_TRACE", "/dev/null"), "w");
    if (!trace) return 3;
    hashing = strcmp(env("W2_GAME_TRACE", "/dev/null"), "/dev/null") != 0;
    cfg.demo = 0, demo_over = 0;
    cfg.campaign = campaign, cfg.human = 1, cfg.map = map, cfg.race = race, cfg.era = campaign ? -1 : custom_era;
    cfg.res = res;
    cfg.ticks = 0x7FFFFFFF;
    return start_game();
}

/* the host's part of a saved game */
typedef struct host_state {
    int campaign, human, race, era, res, over_mode, paused, speed, q_head, q_count, opponents, one_peasant, custom_era;
    unsigned map;
    long ticks, ticks_run;
    command queue[QUEUE];
} host_state;

size_t w2_host_state(void *out, size_t max) {
    if (out && max >= sizeof(host_state)) {
        host_state *s = out;
        memset(s, 0, sizeof *s);
        s->campaign = cfg.campaign, s->human = cfg.human, s->race = cfg.race, s->era = cfg.era, s->res = cfg.res;
        s->map = cfg.map, s->ticks = cfg.ticks, s->ticks_run = ticks_run, s->over_mode = over_mode;
        s->paused = paused, s->speed = speed, s->q_head = q_head, s->q_count = q_count;
        s->opponents = opponents, s->one_peasant = one_peasant, s->custom_era = custom_era;
        memcpy(s->queue, queue, sizeof queue);
    }
    return sizeof(host_state);
}

int w2_host_restore(const void *in, size_t len) {
    if (len != sizeof(host_state) || w2_host_open()) return -1;
    const host_state *s = in;
    cfg.campaign = s->campaign, cfg.human = s->human, cfg.race = s->race, cfg.era = s->era, cfg.res = s->res;
    cfg.map = s->map, cfg.ticks = s->ticks, ticks_run = s->ticks_run, over_mode = s->over_mode;
    paused = s->paused, speed = s->speed, q_head = s->q_head, q_count = s->q_count;
    opponents = s->opponents, one_peasant = s->one_peasant, custom_era = s->custom_era;
    memcpy(queue, s->queue, sizeof queue);
    if (!trace) trace = fopen(env("W2_GAME_TRACE", "/dev/null"), "w");
    hashing = strcmp(env("W2_GAME_TRACE", "/dev/null"), "/dev/null") != 0;
    w2_rng_hook = count_rng; /* a code address: not part of the restored data */
    return trace ? 0 : -1;
}

/* an attract-mode game on map */
int w2_host_demo(unsigned map) {
    int r = w2_host_open();
    if (r) return r;
    if (!trace) trace = fopen(env("W2_GAME_TRACE", "/dev/null"), "w");
    if (!trace) return 3;
    hashing = 0, demo_over = 0;
    cfg.demo = 1, cfg.campaign = 0, cfg.human = 0, cfg.map = map, cfg.race = MAP_RACE, cfg.era = -1, cfg.res = 0;
    cfg.ticks = 0x7FFFFFFF;
    r = start_game();
    speed = DEMO_SPEED;
    return r;
}

int w2_host_demo_over(void) { return demo_over; }

unsigned w2_host_map(void) { return cfg.map; }

int w2_host_result(void) { return over_mode == MODE_VICTORY ? 1 : over_mode == MODE_LOSS ? -1 : 0; }

void w2_host_finish(void) {
    char how[32];
    if (over_mode) snprintf(how, sizeof how, "mode=%d", over_mode);
    else snprintf(how, sizeof how, "limit");
    write_end(how);
    fclose(trace);
}

#ifndef W2_HOST_NO_MAIN
int main(void) {
    int r = w2_host_setup();
    if (r) return r;
    while (w2_host_running()) w2_play_frame();
    w2_host_finish();
    return 0;
}
#endif
