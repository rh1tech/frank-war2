/* frank-war2 engine: the players' command packets. */
#ifndef W2_COMMANDS_H
#define W2_COMMANDS_H

#include <stdint.h>

/* dispatch one command of `from` (the active slot is set by the caller);
 * data is the packet's data bytes */
void w2_command(int from, int type, const uint8_t *data, int len);

#endif
