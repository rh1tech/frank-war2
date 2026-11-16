/* frank-war2 engine: the map state. */
#ifndef W2_MAP_H
#define W2_MAP_H

#include <stdint.h>

struct w2_unit;

#define W2_MAP_CAP 128 /* every array has room for W2_MAP_CAP² cells, row stride = the map size */

/* the map is square; the one size is both width and height */
extern uint16_t w2_map_size;

/* per-cell arrays (set up before a map loads) */
extern uint16_t *w2_cells;   /* cell map: matrix number, wall damage */
extern uint16_t *w2_squares; /* square map: terrain and occupancy bits */
extern uint16_t *w2_regions; /* region map */
extern uint8_t *w2_trav;     /* traversal scratch map */
extern struct w2_unit **w2_ground_units, **w2_air_units;
extern uint8_t *w2_fog_local, *w2_fog_grey, *w2_fog_all; /* mask maps */

#endif
