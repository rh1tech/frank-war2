/* frank-war2 engine: the game-wide state the systems share. */
#include "world.h"

/* scalars: X(type, name, initial value) */
#define SCALARS(X)                                                                                                     \
    X(uint8_t, w2_local_slot, 0xFF) X(uint8_t, w2_active_slot, 0) X(uint8_t, w2_in_commands, 0)                        \
    X(uint32_t, w2_cheats, 0) X(uint8_t, w2_custom_game, 0) X(uint8_t, w2_multiplayer, 0) X(uint16_t, w2_map_entry, 0)  \
    X(uint16_t, w2_action_type, 0)                                                                                     \
    X(w2_unit *, w2_units, NULL) X(w2_missile *, w2_missiles, NULL)
#define DEFINE_SCALAR(t, n, v) t n = v;
SCALARS(DEFINE_SCALAR)

/* per slot: X(type, name) */
#define PER_SLOT(X) X(uint8_t, w2_owner_type) X(uint8_t, w2_side) X(w2_unit *, w2_unit_list)
#define DEFINE_PER_SLOT(t, n) t n[W2_PLAYER_SLOTS];
PER_SLOT(DEFINE_PER_SLOT)

uint8_t w2_enemy[W2_PLAYER_SLOTS][W2_PLAYER_SLOTS];
w2_unit *w2_selected[W2_SELECT_PLAYERS][W2_SELECT_MAX];
