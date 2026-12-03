#ifndef CTR_MATCHING_MAIN_DRAW_CB_RETAIL_SYMBOLS_H
#define CTR_MATCHING_MAIN_DRAW_CB_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

// NOTE(aalhendi): The tracker load is gp-relative before the frame setup.
#undef GAME_TRACKER
#define GAME_TRACKER ctr_mainDrawCbGameTracker

extern struct GameTracker *ctr_mainDrawCbGameTracker;

#endif
