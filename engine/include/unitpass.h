/* frank-war2 engine: the unit pass and the per-tick unit updates
 *. */
#ifndef W2_UNITPASS_H
#define W2_UNITPASS_H

#include "state.h"

/* the unit, missile, buildings and spells passes and
 * the priority sort; `reveal` is set on the fog's reset ticks */
void w2_run_units(int reveal);

void w2_force_anim(w2_unit *u, int kind);
/* a COL_PLAYER unit reveals its shape at its centre */
void w2_reveal_step(w2_unit *u);
/* "guard check" */
void w2_transport_guard_check(w2_unit *u);

void w2_convert(int owner, int from, int into, int allow_rescue);

#endif
