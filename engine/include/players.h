/* frank-war2 engine: per-player economy state. */
#ifndef W2_PLAYERS_H
#define W2_PLAYERS_H

#include <stdint.h>

#define W2_PL 16

/* every per-player array: X(type, name) */
#define W2_PLAYER_ARRAYS(X) \
    X(int32_t, w2_gold) \
    X(int32_t, w2_lumber) \
    X(int32_t, w2_oil) \
    X(int32_t, w2_gathered_gold) \
    X(int32_t, w2_gathered_lumber) \
    X(int32_t, w2_gathered_oil) \
    X(uint32_t, w2_allowed_units) \
    X(uint32_t, w2_spells_known) \
    X(uint32_t, w2_spells_allowed) \
    X(uint32_t, w2_spells_researching) \
    X(uint32_t, w2_tech_allowed) \
    X(uint32_t, w2_tech_researching) \
    X(uint8_t, w2_lvl_arrows) \
    X(uint8_t, w2_lvl_swords) \
    X(uint8_t, w2_lvl_horses) \
    X(uint8_t, w2_lvl_shields) \
    X(uint8_t, w2_lvl_boat_armor) \
    X(uint8_t, w2_lvl_boat_attack) \
    X(uint8_t, w2_lvl_boat_speed) \
    X(uint8_t, w2_lvl_catapult) \
    X(uint8_t, w2_lvl_ranger) \
    X(uint8_t, w2_lvl_longbow) \
    X(uint8_t, w2_lvl_scouts) \
    X(uint8_t, w2_lvl_marks)

#define W2_DECLARE_PLAYER_ARRAY(t, n) extern t n[W2_PL];
W2_PLAYER_ARRAYS(W2_DECLARE_PLAYER_ARRAY)

#endif
