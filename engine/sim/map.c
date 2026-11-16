/* frank-war2 engine: the map state. */
#include "map.h"

uint16_t w2_map_size;
uint16_t *w2_cells, *w2_squares, *w2_regions;
uint8_t *w2_trav;
struct w2_unit **w2_ground_units, **w2_air_units;
uint8_t *w2_fog_local, *w2_fog_grey, *w2_fog_all;
