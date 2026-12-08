#ifndef CTR_MATCHING_OVERLAY_231_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_231_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

#define RB_MINE_POOL_TAKEN rb_minePoolTaken
#define RB_MINE_POOL_FREE  rb_minePoolFree
#define RB_MINE_POOL_ITEMS rb_minePoolItems

extern struct LinkedList rb_minePoolTaken asm("D231+0");
extern struct LinkedList rb_minePoolFree asm("D231+12");
extern struct WeaponSlot231 rb_minePoolItems[50] asm("D231+24");

#endif
