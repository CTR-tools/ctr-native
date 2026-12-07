#ifndef CTR_MATCHING_OVERLAY_222_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_222_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

// NOTE(aalhendi): Overlay 222 addresses resident EXE state absolutely rather
// than through gp. Keep those artifact bindings out of shared layout headers.
#define GAME_HUD_STRUCTS_ASM_NAME "g_hudStructPtr"

#endif
