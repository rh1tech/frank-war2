/* frank-war2 engine front end: which sprite group draws a unit, chosen when
 * the simulation asks. */
#include "hooks.h"
#include "ids.h"
#include "tables.h"
#include "world.h"

#define TF_TANKER 0x00000200u
#define ATTACK_KIND 4
enum { LUMBER_GROUP = 110, GOLD_GROUP = 112, OIL_GROUP = 114 };

void w2_regroup(struct w2_unit *u) {
    uint32_t tf = w2_type_flags[u->type];
    int race = u->type & 1, loaded = (u->role.man.flags & MANB_LOADED) != 0;
    if ((tf & TFB_WORKER) && loaded && u->anim.action != ATTACK_KIND)
        u->group = (uint8_t)(((u->role.man.flags & MANB_GOLD) ? GOLD_GROUP : LUMBER_GROUP) + race);
    else if ((tf & TF_TANKER) && loaded)
        u->group = (uint8_t)(OIL_GROUP + race);
    else if ((u->sflags & SFB_FOUNDATION) && !(u->sflags & SFB_COMPLETED))
        u->group = (uint8_t)w2_build_group[u->type];
    else
        u->group = u->type;
}
