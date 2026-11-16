/* frank-war2 engine: missiles. */
#ifndef W2_MISSILES_H
#define W2_MISSILES_H

#include "state.h"

#define W2_MISSILE_TYPES 30

int w2_missile_splash(int type);
int w2_missile_no_armor(int type);
int w2_missile_min_range(int type);

/* the lowest free slot, cleared; NULL if none */
w2_missile *w2_missile_slot(void);
/* a unit's missile at its target;: a tower's */
w2_missile *w2_fire(w2_unit *u);
void w2_fire_tower(w2_unit *u, w2_unit *target);
/* effects; slots 0 and 1 at game start */
w2_missile *w2_effect_at(int x, int y, int type);
void w2_effect_explosion(const w2_unit *u);
void w2_effect_on(const w2_unit *u, int type);
w2_missile *w2_building_fire(int type);

void w2_area_damage(const w2_missile *m, int with_flyers);
/* spell missiles */
void w2_cast_blizzard(w2_unit *u, int shards);
void w2_cast_rot(w2_unit *u, int waves);
void w2_cast_fireball(w2_unit *u);
void w2_cast_fireshield(w2_unit *u);
void w2_cast_whirlwind(w2_unit *u);
/* the dispatch of the missile's current action */
void w2_missile_dispatch(w2_missile *m);

#endif
