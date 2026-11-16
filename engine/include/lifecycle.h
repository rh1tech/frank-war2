/* frank-war2 engine: creating, killing and freeing units, and putting men
 * back on the map. */
#ifndef W2_LIFECYCLE_H
#define W2_LIFECYCLE_H

#include "state.h"

/* why the last creation failed */
enum { CREATE_OK, CREATE_NO_SLOT, CREATE_BLOCKED };
extern int w2_create_error;

/* at pixel (px, py); NULL on failure */
w2_unit *w2_create_unit(int px, int py, int type, int owner);
/* "a trained unit": near the box of `size` at cell (x, y) */
w2_unit *w2_create_near(int x, int y, int type, int owner, w2_point size);
void w2_kill(w2_unit *u);
void w2_free_unit(w2_unit *u);
/* the cancel path; `if_incomplete` is the "already complete" test */
void w2_cancel_building(w2_unit *b, int if_incomplete);
/* "a worker leaving": 1 if placed; else the unit is killed */
int w2_put_outside(w2_unit *u, w2_point size);
/* "unloading" one rider; 1 if it got off */
int w2_unload_rider(w2_unit *t, w2_unit *u);

#endif
