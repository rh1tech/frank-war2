/* frank-war2 engine: revealing and re-fogging the mask maps. */
#ifndef W2_FOG_H
#define W2_FOG_H

#include <stdint.h>

extern uint8_t w2_fog_enabled;

/* reveal the n × n sight shape (n odd, 3..19) centred on cell (cx, cy) for player p */
void w2_reveal(int cx, int cy, int n, int p);
/* the periodic reset */
void w2_fog_reset(void);
/* turning fog off */
void w2_fog_disable(void);

#endif
