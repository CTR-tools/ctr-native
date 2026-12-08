#ifndef CTR_MATCHING_OVERLAY_232_RETAIL_SYMBOLS_H
#define CTR_MATCHING_OVERLAY_232_RETAIL_SYMBOLS_H

#define AH_DECALHUD_ARROW_2D      ah_decalHudArrow2D
#define AH_DECALHUD_DRAW_POLY_GT4 ah_decalHudDrawPolyGT4

#include "../../retail_bindings.h"

extern void ah_decalHudArrow2D(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2, Color color3,
                               s32 transparency, s32 scale, u16 rotation) asm("DecalHUD_Arrow2D");
extern void ah_decalHudDrawPolyGT4(struct Icon *icon, s32 posX, s32 posY, struct PrimMem *primMem, u32 *ot, Color color0, Color color1, Color color2,
                                   Color color3, s32 transparency, s32 scale) asm("DecalHUD_DrawPolyGT4");

#endif
