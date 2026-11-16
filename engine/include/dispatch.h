/* frank-war2 engine: each order's action routine and handler. */
#ifndef W2_DISPATCH_H
#define W2_DISPATCH_H

#include "state.h"

typedef void (*w2_action)(w2_unit *u);
/* the order's action routine, or NULL ("—") */
w2_action w2_order_action(int order);
/* run the current order's handler; 1 for "done" */
int w2_order_handler(w2_unit *u);

#endif
