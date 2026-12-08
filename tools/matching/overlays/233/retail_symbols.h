#ifndef CTR_MATCHING_OVERLAY_233_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_233_RETAIL_SYMBOLS_H

#define CS_DECALHUD_ARROW_2D cs_decalHudArrow2D

#include "../../retail_bindings.h"

// NOTE(aalhendi): Retail passes four-byte Color aggregates on the stack.
// Native converts these to the canonical packed-color arrow arguments.
extern void cs_decalHudArrow2D(struct Icon *, s32, s32, struct PrimMem *, u32 *, Color, Color, Color, Color, s32, s32, u16) asm("DecalHUD_Arrow2D");

#endif
