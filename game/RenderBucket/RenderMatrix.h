#pragma once

#include <common.h>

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
