/* frank-war2 engine: the computer players' building sites and ground
 * reservations. */
#ifndef W2_SITES_H
#define W2_SITES_H

#include "state.h"

#include <stdint.h>

extern uint8_t w2_big_hall; /* "big town hall" (set) */

/* the worker's nearest own town hall, or NULL */
w2_unit *w2_find_home(const w2_unit *worker);
/* a site for building `type`; 1 and *at set if found */
int w2_find_site(const w2_unit *worker, w2_point *at, int type);
/* a site for a new town hall by a gold mine */
int w2_find_new_hall_site(const w2_unit *worker, w2_point *at, int type);
/* the ground mark primitive */
void w2_ground_mark(int x, int y, int size);
/* a computer building was created: its reservations */
void w2_reserve_around(const w2_unit *b);

#endif
