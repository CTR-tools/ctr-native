void AnimateWaterVertex(struct WaterVert *waterVert, u16 colorOffset, s32 firstOffset, s32 secondOffset, u32 *visBits)
{
	u32 bits = *visBits;
	struct LevVertex *levVert;
	struct OVert *waterColor;
	u16 first, second;
	u32 rgb, farR, farG, farB, color;

	*visBits = bits >> 1;
	if ((bits & 1) == 0)
		return;
	levVert = waterVert->v;
	waterColor = waterVert->w;
	first = CTR_ReadU16LE((char *)waterColor + firstOffset);
	second = CTR_ReadU16LE((char *)waterColor + secondOffset);
	rgb = first & 0x3f;
	farR = (second & 0x3f) << 4;
	farG = (second & 0xfc0) >> 2;
	farB = (second & 0xf000) >> 4;
	rgb |= (first & 0xfc0) << 2;
	rgb |= (first & 0xf000) << 8;
	rgb |= (first & 0xf000) << 4;
	farB |= (second & 0xf000) >> 8;
	MTC2(rgb, 6);
	CTC2(farR, 21);
	CTC2(farG, 22);
	CTC2(farB, 23);
	gte_dpcs();
	color = MFC2(22);
	CTR_WriteU16LE(&levVert->color_lo[0], (u16)(color + colorOffset));
	color = (color >> 16) & 0xff;
	CTR_WriteU32LE(&levVert->color_hi[0], (color << 16) | (color << 8) | color);
}

#define ANIMATE_WATER_LISTS 3
#include "Animate_ScratchFrame.h"
void AnimateWater3P(s32 timer, s32 numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, s32 *visOVertList0,
                    s32 *visOVertList1, s32 *visOVertList2)
{
#include "AnimateWater_Body.inc"
}
#undef ANIMATE_WATER_LISTS
#undef ANIMATE_SCRATCH_DECLARE
#undef ANIMATE_SCRATCH_SAVE
#undef ANIMATE_SCRATCH_RESTORE

#define ANIMATE_WATER_LISTS 4
#include "Animate_ScratchFrame.h"
void AnimateWater4P(s32 timer, s32 numWaterVertices, struct WaterVert *waterVert, const struct TextureLayout *waterEnvMap, s32 *visOVertList0,
                    s32 *visOVertList1, s32 *visOVertList2, s32 *visOVertList3)
{
#include "AnimateWater_Body.inc"
}
#undef ANIMATE_WATER_LISTS
#undef ANIMATE_SCRATCH_DECLARE
#undef ANIMATE_SCRATCH_SAVE
#undef ANIMATE_SCRATCH_RESTORE

// Native unity includes each shared leaf once; MIPS compiles these as real TUs.
#include "AnimateQuadVertex.c"
#include "AnimateQuad.c"
#include "AnimateWater1P.c"
#include "AnimateWater2P.c"
