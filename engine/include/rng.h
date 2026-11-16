/* frank-war2 engine: the game's random numbers. */
#ifndef W2_RNG_H
#define W2_RNG_H

#include <stdint.h>

/* the next number, 0..32767; `site` names the caller for the trace hook only */
unsigned w2_rng(unsigned site);
void w2_rng_seed(uint32_t state);
uint32_t w2_rng_state(void);

/* called with `site` on every draw when set (the trace counts draws per site) */
extern void (*w2_rng_hook)(unsigned site);

#endif
