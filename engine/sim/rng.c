/* frank-war2 engine: the game's random numbers.
 *
 * A 32-bit linear congruential generator; a draw advances it once and returns
 * bits 16..30 of the new state. */
#include "rng.h"

#define RNG_MUL 0x015A4E35u

static uint32_t state;
void (*w2_rng_hook)(unsigned site);

unsigned w2_rng(unsigned site) {
    if (w2_rng_hook) w2_rng_hook(site);
    state = state * RNG_MUL + 1u;
    return (state >> 16) & 0x7FFFu;
}

void w2_rng_seed(uint32_t s) { state = s; }

uint32_t w2_rng_state(void) { return state; }
