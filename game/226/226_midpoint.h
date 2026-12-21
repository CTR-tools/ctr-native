#ifndef CTR_226_MIDPOINT_H
#define CTR_226_MIDPOINT_H

#include "../RenderLevel/LevelPositions.h"
#include "../RenderLevel/LevelProjection.h"

static inline void DrawLevelOvr1P_CopyEndpointPosition(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *src,
                                                       const float *position, bool exact)
{
	if (!dst || dst == src)
	{
		return;
	}
	CTR_COPY_VEC3(dst->pos, src->pos);
	if (exact)
	{
		LevelPositions_Set(dst->pos, dst->pos, position);
	}
	else if (NativeProjection_Enabled())
	{
		LevelPositions_Clear(dst->pos);
	}
}

// Read both endpoints before writing subdivision scratch. The integer midpoint
// controls clipping, while the fractional one also feeds the next subdivision.
static inline void DrawLevelOvr1P_ProjectMidpoint(struct DrawLevelOvr1PScratchVertex *dstMid,
                                                  const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB,
                                                  struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstB)
{
	const bool precise = NativeProjection_Enabled();
	s16 vector[3];
	float a[3], b[3], mid[3];
	const bool exactA = precise && LevelPositions_Get(srcA->pos, srcA->pos, a);
	const bool exactB = precise && LevelPositions_Get(srcB->pos, srcB->pos, b);
	for (int axis = 0; axis < 3; axis++)
	{
		vector[axis] = (s16)(((s32)srcA->pos[axis] + srcB->pos[axis]) >> 1);
		if (precise)
		{
			mid[axis] = (a[axis] + b[axis]) * 0.5f;
		}
	}
	DrawLevelOvr1P_CopyEndpointPosition(dstA, srcA, a, exactA);
	DrawLevelOvr1P_CopyEndpointPosition(dstB, srcB, b, exactB);
	CTR_COPY_VEC3(dstMid->pos, vector);
	if (precise)
	{
		LevelPositions_Set(dstMid->pos, dstMid->pos, mid);
	}
	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Midpoint(dstMid->pos, mid);
	}
	else
	{
		NativeGte_ProjectLevelMidpoint(dstMid->pos, precise ? mid : NULL);
	}
}

#endif
