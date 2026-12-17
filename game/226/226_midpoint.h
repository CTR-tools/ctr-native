#ifndef CTR_226_MIDPOINT_H
#define CTR_226_MIDPOINT_H

#include <common.h>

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
		NativePgxp_SetPosition(dst->pos, dst->pos, position);
	}
	else if (NATIVE_PGXP_ACTIVE())
	{
		NativePgxp_ClearPosition(dst->pos);
	}
}

// Read both endpoints before writing subdivision scratch. The integer midpoint
// controls clipping, while the fractional one also feeds the next subdivision.
static inline void DrawLevelOvr1P_ProjectMidpoint(struct DrawLevelOvr1PScratchVertex *dstMid,
                                                  const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB,
                                                  struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstB)
{
	const bool precise = NATIVE_PGXP_ACTIVE();
	s16 vector[3];
	float a[3], b[3], mid[3];
	const bool exactA = precise && NativePgxp_GetPosition(srcA->pos, srcA->pos, a);
	const bool exactB = precise && NativePgxp_GetPosition(srcB->pos, srcB->pos, b);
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
	CTR_GteLoadS16TripletV0(dstMid->pos);
	if (precise)
	{
		NativePgxp_SetPosition(dstMid->pos, dstMid->pos, mid);
		NativePgxp_GteSetInput(0, dstMid->pos, mid);
	}
	gte_rtps();
}

#endif
