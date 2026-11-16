/* frank-war2 engine: target points and building corners. */
#ifndef W2_CORNERS_H
#define W2_CORNERS_H

#include "state.h"

/* the unit's target point: its target cell, or a corner of its target building */
w2_point w2_target_point(const w2_unit *u);
/* the corner rules applied to the unit's target cell in place (target building only) */
void w2_corner_target(w2_unit *u);
/* the corner of a building of `type` at *at that the unit goes to for building
 * it; 0 if a shore building has no corner in the unit's region */
int w2_entry_corner(const w2_unit *u, w2_point *at, int type);

#endif
