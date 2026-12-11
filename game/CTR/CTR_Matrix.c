#include <common.h>

// Recover Euler angles, choosing zero Z at a singularity. Flags select X/Z
// swapping, repeated axes, negation and the initial axis (bits 3-4).
void CTR_MatrixToRot(SVECTOR *rot, MATRIX *matrix, u32 flags)
{
	const b32 negate = (flags & 4) != 0;
	const int axis = sdata->matrixToRotInitialAxis[(flags >> 3) & 3];
	const int next = sdata->matrixToRotNextAxis[axis + negate];
	const int last = sdata->matrixToRotNextAxis[axis + !negate];
	int first;
	int second;

	if ((flags & 2) != 0)
	{
		first = matrix->m[axis][next];
		second = matrix->m[axis][last];
	}
	else
	{
		first = matrix->m[axis][axis];
		second = matrix->m[next][axis];
	}
	// Each square fits s32; their sum can reach 0x80000000.
	const int magnitude = MATH_FastSqrt((u32)(first * first) + (u32)(second * second), 24) >> FRACTIONAL_BITS;
	if ((flags & 2) != 0)
	{
		rot->vy = (s16)ratan2(magnitude, matrix->m[axis][axis]);
		if (magnitude >= 17)
		{
			rot->vx = (s16)ratan2(matrix->m[axis][next], matrix->m[axis][last]);
			rot->vz = (s16)ratan2(matrix->m[next][axis], -matrix->m[last][axis]);
		}
		else
		{
			rot->vx = (s16)ratan2(-matrix->m[next][last], matrix->m[next][next]);
			rot->vz = 0;
		}
	}
	else
	{
		rot->vy = (s16)ratan2(-matrix->m[last][axis], magnitude);
		if (magnitude >= 17)
		{
			rot->vx = (s16)ratan2(matrix->m[last][next], matrix->m[last][last]);
			rot->vz = (s16)ratan2(matrix->m[next][axis], matrix->m[axis][axis]);
		}
		else
		{
			rot->vx = (s16)ratan2(-matrix->m[next][last], matrix->m[next][next]);
			rot->vz = 0;
		}
	}
	if (negate)
	{
		rot->vx = -rot->vx;
		rot->vy = -rot->vy;
		rot->vz = -rot->vz;
	}
	if ((flags & 1) != 0)
	{
		const s16 x = rot->vx;
		rot->vx = rot->vz;
		rot->vz = x;
	}
	rot->pad = (s16)flags;
}
