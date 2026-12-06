#ifndef CTR_MAIN_FRAME_RETAIL_SYMBOLS_H
#define CTR_MAIN_FRAME_RETAIL_SYMBOLS_H

#include <common.h>

// NOTE(aalhendi): These resident calls carry the current tracker in a0.
extern void ctr_mainFrameBotsUpdate(struct GameTracker *) asm("BOTS_UpdateGlobals");
extern void ctr_mainFrameParticleUpdate(struct GameTracker *) asm("Particle_UpdateAllParticles");
#define MAIN_FRAME_BOTS_UPDATE(tracker)     ctr_mainFrameBotsUpdate(tracker)
#define MAIN_FRAME_PARTICLE_UPDATE(tracker) ctr_mainFrameParticleUpdate(tracker)

// NOTE(aalhendi): These typed views name existing storage, not new data.
// ErrorY stays incomplete so GCC does not mistake its eight bytes for GP data.
extern s16 mainFrameErrorPosY[] asm("data+14512");
extern s16 mainFrameUnpluggedIndices[6] asm("data+14500");
extern u32 *ctr_mainFrameBorderColors[NUM_COLORS] asm("data+5072");
extern s32 mainFrameDebugDisplayEnabled asm("sdata_static+132");
#define MAIN_FRAME_ERROR_POS_Y           mainFrameErrorPosY
#define MAIN_FRAME_UNPLUGGED_INDICES     mainFrameUnpluggedIndices
#define MAIN_FRAME_BORDER_COLORS         ctr_mainFrameBorderColors
#define MAIN_FRAME_DEBUG_DISPLAY_ENABLED mainFrameDebugDisplayEnabled

#endif
