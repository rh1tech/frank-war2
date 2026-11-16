/* frank-war2 engine: who can see a unit: the visibility mask and the masked
 * byte. */
#ifndef W2_SIGHT_H
#define W2_SIGHT_H

#include "state.h"

/* every slot */
void w2_visibility_pass(void);
/* for one record (units and the display's dead-building copies) */
void w2_mask_unit(w2_unit *u);
/* every slot (the show-map cheat clears every byte) */
void w2_masked_pass(void);

#endif
