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

/* frank-war2 engine: what the simulation asks of the host and the interface. */
#ifndef W2_HOOKS_H
#define W2_HOOKS_H

#include <stdint.h>
#include "state.h"


struct w2_unit;
/* the unit has a living, visible attacker (one that is dead, dying or
 * hidden is forgotten: the attacker field is cleared) */
int w2_valid_attacker(struct w2_unit *u);
/* the order's "can retarget" flag */

/* animation opcodes acting on the current unit */
void w2_anim_sound(int sound, struct w2_unit *u); /* SOUND: play it (no state effect) */

/* the commands' effects outside the simulation */
void w2_cmd_speed(int speed);
void w2_cmd_pause(int on);
void w2_cmd_chat(const uint8_t *data, int len);
void w2_cmd_left(int player, int type);                         /* abort / player left: the message (the slot becomes none) */

/* take a unit off the priority list (freeing, owner change) */
void w2_unit_unlisted(struct w2_unit *u);
/* the order API's calls into parts not replaced yet */
typedef void (*w2_action)(struct w2_unit *u);
void w2_regroup(struct w2_unit *u);                /* the sprite group (drawing) */
/* the harvest handlers' calls into parts not replaced yet */
void w2_redraw(struct w2_unit *u);          /* drawing only */
void w2_sound_harvest(struct w2_unit *u);   /* sound only */
/* the strategy AI's side of combat */
/* the action routines' calls into parts not replaced yet */
void w2_fatal_action(struct w2_unit *u);          /* an action given to a unit that cannot take it */
/* the attack cycle */
void w2_sound_tower(struct w2_unit *u);
void w2_sound_attack(struct w2_unit *u);
void w2_sound_explode(int x, int y);
/* missiles */
void w2_missile_sound(struct w2_missile *m);  /* an impact effect's sound */
void w2_missile_redraw(struct w2_missile *m); /* drawing: the selection marker hid */

void w2_hit_alert(struct w2_unit *target);       /* the under-attack flag and alarm */
/* an own counter changed (from `before` by d): the interface may refresh */
void w2_count_shown(const struct w2_unit *u, unsigned before, int d);

/* handlers.c */
void w2_rubble_shown(struct w2_unit *u);           /* drawing: dead buildings */
void w2_sound_rescue(struct w2_unit *u);
/* messages for the local player (no state effect) */
enum { W2_SAY_CANT_PLACE, W2_SAY_COST, W2_SAY_CANT_CREATE, W2_SAY_NO_LUMBER, W2_SAY_NO_GOLD, W2_SAY_NO_EXIT };
void w2_say(const struct w2_unit *u, int what, int code);

/* movestep.c */
void w2_sound_dock(struct w2_unit *u);

/* lifecycle.c */
void w2_panel_refresh(void);                   /* the status panel is out of date (interface) */
void w2_foundation_shown(struct w2_unit *b);   /* drawing: dead buildings under a foundation */
void w2_rubble_erased(struct w2_unit *u);      /* drawing: a hidden dying building */
void w2_sound_man_killed(struct w2_unit *u);
void w2_sound_building_killed(struct w2_unit *u);

/* unitpass.c */
void w2_auto_upgrade(struct w2_unit *b);       /* the auto-upgrade check (interface) */
void w2_auto_train_convert(struct w2_unit *b, int from, int into);
void w2_sound_build(struct w2_unit *b);
void w2_sound_build_done(struct w2_unit *worker);
void w2_sound_capture(struct w2_unit *u);
void w2_capture_shown(struct w2_unit *u);      /* drawing: the flash and the circle's colour cycle */

/* casting.c */
void w2_spell_sound(struct w2_unit *u, int order);   /* sound only */
void w2_spell_sound_at(int px, int py, int order);
void w2_view_center(int x, int y);                   /* the local view (interface; counts as a scroll) */

/* training.c */
void w2_cost_failed(int short_of);                 /* the auto-build message mask (interface) */
void w2_sound_trained(int type);
void w2_sound_ack(struct w2_unit *u);            /* a unit acknowledges an order (sound only) */
void w2_mark_upgrade_done(struct w2_unit *b, int parm); /* the building's done marks */
void w2_auto_upgrade_done(struct w2_unit *b);
void w2_auto_train_done(struct w2_unit *b);

/* victory.c */
int w2_demo_mode(void);
void w2_game_won(void);
void w2_game_lost(void);
void w2_demo_over(void);                           /* back to the title (not simulation) */
void w2_victory_multiplayer(void);                 /* the multiplayer check (not used) */
void w2_selection_colors(void);                    /* drawing: H8's new enemy */

/* aiplan.c */

/* newgame.c */
int w2_mission_index(void);       /* the campaign mission, or -1 for a custom or network game */
void w2_game_reset_shown(void);   /* the interface's own: saved score, statistics, scroll */
int w2_load_map_header(void);     /* PUD pass 1; 0, or -1 */
void w2_setup_players(void);
int w2_map_era(void);             /* the tileset of the map being loaded, after the custom options */
void w2_map_start_view(int x, int y); /* the local start location (the view) */
void w2_display_start(void);      /* drawing: tile pictures, the map view, colour cycles */
void w2_units_shown_reset(void);  /* drawing: the dead-building list */
int w2_load_map_body(void);       /* PUD pass 2 and the cell conversion; 0, or -1 */
void w2_interface_start(void);    /* interface: view, song, sounds, panels, fonts */

/* play.c */
int w2_game_paused(void);         /* the pause state (a command, or the interface's menu) */
int w2_game_speed(void);          /* the game speed option 0..6 (the default in the demo) */
int w2_packet_turn(void);         /* one packet turn; 0 if the commands are not there yet */
void w2_tick_done(void);          /* after each tick (the trace's snapshot) */
void w2_frame_shown(void);        /* the interface's frame update during the start of play */

/* tick.c */
void w2_auto_build_poll(void);
void w2_display_masks(void);                   /* with the display's dead-building copies */
void w2_minimap_update(void);                  /* the minimap (calls w2_minimap_due/_drawn) */

/* setup.c */
void w2_net_reset(void);                       /* the network layer (the engine seeds the RNG) */

/* group.c */
void w2_local_unselected(struct w2_unit *u);   /* the local interface lost a selected unit */

/* cheats.c */
/* the interface's side of a cheat: 0x01 redraw, 0x08/0x10 the buttons' done marks, 0x40 the
 * finale, the message bits, and 1u << 31 / 0 for "cheat on" / "cheat off" */
void w2_cheat_shown(uint32_t what, int from);

#endif
