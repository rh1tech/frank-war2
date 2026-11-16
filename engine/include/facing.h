/* frank-war2 engine: facings and the line stepper. */
#ifndef W2_FACING_H
#define W2_FACING_H

#include "state.h"

extern const int8_t w2_face_dx[8], w2_face_dy[8];

/* the facing of a step (sx, sy), each -1, 0 or +1 */
int w2_face_of_step(int sx, int sy);
/* facing from cell s toward cell d */
int w2_face_toward(w2_point s, w2_point d);
/* facing toward the unit's target (unit, or cell) */
int w2_face_target(const w2_unit *u);
/* broadside facing for the target facing t and current facing f */
int w2_face_broadside(int t, int f);


void w2_line_start(w2_line *l, w2_point s, w2_point d);
/* one step: *sx, *sy get the step, the return value its facing */
int w2_line_step(w2_line *l, int16_t *sx, int16_t *sy);

#endif
