/* frank-war2 engine: unit slots and the per-owner lists. */
#ifndef W2_SLOTS_H
#define W2_SLOTS_H

#include "state.h"

#define W2_FREE_OWNER 14

/* every slot free, the free list 599 .. 0 */
void w2_slots_init(void);
/* a slot for a new unit of `owner`, zeroed but for its link, or NULL */
w2_unit *w2_slot_alloc(int owner);
void w2_slot_free(w2_unit *u);
void w2_change_owner(w2_unit *u, int owner);
/* the current per-player unit limit */
int w2_unit_limit(void);

#endif
