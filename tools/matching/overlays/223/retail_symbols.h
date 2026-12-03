#ifndef CTR_MATCHING_OVERLAY_223_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_223_RETAIL_SYMBOLS_H

#include "../../retail_bindings.h"

// NOTE(aalhendi): Overlay 223 addresses resident EXE state absolutely rather
// than through gp. Keep those artifact bindings out of shared layout headers.
extern s32 rr_relicTimes[18][3] asm("data+22944");

// NOTE(aalhendi): These declarations preserve the retail callers' argument
// layout without imposing it on the native renderer interfaces.
extern void rr_drawLineWideX(char *str, s32 posX, s16 posY, s16 fontType, s16 flags) asm("DecalFont_DrawLine");

#define RR_RELIC_TIMES             rr_relicTimes
#define RR_DRAW_LINE_WIDE_X        rr_drawLineWideX

#endif
