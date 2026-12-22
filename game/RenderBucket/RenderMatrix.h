#pragma once

#include <common.h>

// Near models use four times the world precision for both translation and vertices.
enum { MODEL_COORD_SHIFT = 2, MODEL_COORD_SCALE = 1 << MODEL_COORD_SHIFT, MODEL_FAR_DEPTH = 0x1000 };

static inline int RenderMatrix_ModelShift(int viewDepth)
{
	return viewDepth < MODEL_FAR_DEPTH ? MODEL_COORD_SHIFT : 0;
}

// Undo the model-only coordinate scaling before comparison with track depth.
static inline float RenderMatrix_DepthScale(int viewDepth, u32 flags)
{
	return (flags & DRAW_HUGE ? MODEL_COORD_SCALE : 1) / (float)(1 << RenderMatrix_ModelShift(viewDepth));
}

static inline int RenderMatrix_ModelTranslation(int value, int shift, u32 flags)
{
	const s32 scaled = (s32)((u32)value << shift);
	return flags & DRAW_HUGE ? scaled >> MODEL_COORD_SHIFT : scaled;
}

// Visibility, split planes and depth ordering consume signed Q12 matrices.
// Keep the full dot product before rounding and saturating each component.
static inline s16 RenderMatrix_Component(s64 product)
{
	const s64 value = product >> 12;
	return value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : (s16)value;
}

static inline s16 RenderMatrix_Dot(const s16 row[3], s16 x, s16 y, s16 z)
{
	return RenderMatrix_Component((s64)row[0] * x + (s64)row[1] * y + (s64)row[2] * z);
}

// Only the rotation changes. The destination may also be either operand.
static inline void RenderMatrix_Compose(MATRIX *out, const MATRIX *left, const MATRIX *right)
{
	s16 result[3][3];
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			result[i][j] = RenderMatrix_Dot(left->m[i], right->m[0][j], right->m[1][j], right->m[2][j]);
		}
	}
	memcpy(out->m, result, sizeof(result));
}

static inline void RenderMatrix_Scale(MATRIX *out, const MATRIX *rotation, s16 x, s16 y, s16 z)
{
	for (int i = 0; i < 3; i++)
	{
		out->m[i][0] = RenderMatrix_Component(rotation->m[i][0] * x);
		out->m[i][1] = RenderMatrix_Component(rotation->m[i][1] * y);
		out->m[i][2] = RenderMatrix_Component(rotation->m[i][2] * z);
	}
}
