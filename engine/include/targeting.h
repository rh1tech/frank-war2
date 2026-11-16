/* frank-war2 engine: who can hit whom, target searches and the reactions to
 * an attack. */
#ifndef W2_TARGETING_H
#define W2_TARGETING_H

#include "hooks.h"
#include "state.h"

int w2_attack_range(const w2_unit *u);       /* with the longbow bonus */
int w2_can_hit(const w2_unit *a, const w2_unit *t);
w2_unit *w2_find_target(w2_unit *a, int in_range_only);
int w2_react_to_attacker(w2_unit *u);        /* 1 if it gave an order */
void w2_retarget(w2_unit *u, w2_action action);
void w2_note_attacker(w2_unit *u, w2_unit *attacker);

#endif
