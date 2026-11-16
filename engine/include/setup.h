/* frank-war2 engine: the player slots and the enemy table at set-up
 *. */
#ifndef W2_SETUP_H
#define W2_SETUP_H

/* custom game: the local slot, or -1 if the map has no slot for it
 * (race: 0 human, 1 orc, 2 the map's) */
int w2_setup_custom(int race, int opponents, int fixed_place);
void w2_setup_campaign(void);
void w2_setup_demo(void);
/* resources: 1 low, 2 medium, 3 high (0: the map's) */
void w2_setup_resources(int level);
/* last step */
void w2_drop_unused_slots(void);

void w2_setup_enemies(int demo);
/* the rescue types settle */
void w2_settle_rescue_owners(void);

#endif
