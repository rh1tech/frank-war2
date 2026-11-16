/* frank-war2 engine: a map's PUD into the game. */
#ifndef W2_MAPLOAD_H
#define W2_MAPLOAD_H

#include <stdint.h>
#include <stddef.h>

extern uint8_t w2_era;          /* the tileset 0..3 */
extern char w2_map_desc[33];    /* the map's description (interface) */

/* PUD pass 1, then the default unit and upgrade tables where the map has none
 *. Sets w2_era from the map. 0, or -1 if the map is rejected. */
int w2_map_header(const uint8_t *pud, size_t len);

/* PUD pass 2: the map arrays, the unit records and the cell conversion by w2_era.
 * `one_peasant` is the custom-game option. 0, or -1. */
int w2_map_body(const uint8_t *pud, size_t len, int one_peasant);

#endif
