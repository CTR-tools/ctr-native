#pragma once

#include "RenderVertex.h"

static inline int RenderFace_Depth(const MATRIX *matrix, struct RenderBucketPackedVertex vertex)
{
	const s16 *row = matrix->m[2];
	const s64 z = (s64)row[0] * (s16)vertex.xy + (s64)row[1] * (s16)(vertex.xy >> 16) + (s64)row[2] * (s16)vertex.z;
	const s64 depth = matrix->t[2] + (z >> 12);
	return depth <= 0 ? 0 : depth > UINT16_MAX ? UINT16_MAX : (int)depth;
}

// Edges may need 17 bits. Two signed 16-bit products always have a
// representable 32-bit difference, including the INT16_MIN endpoint.
static inline bool RenderFace_ShortEdges(int bx, int by, int bz, int cx, int cy, int cz)
{
	const int range = (bx - INT16_MIN) | (by - INT16_MIN) | (bz - INT16_MIN) |
	                  (cx - INT16_MIN) | (cy - INT16_MIN) | (cz - INT16_MIN);
	return (unsigned)range <= UINT16_MAX;
}

static inline double RenderFace_Area(const double eye[4], struct RenderBucketPackedVertex a,
                                     struct RenderBucketPackedVertex b, struct RenderBucketPackedVertex c)
{
	const int x = (s16)a.xy, y = (s16)(a.xy >> 16), z = (s16)a.z;
	const int bx = (s16)b.xy - x, by = (s16)(b.xy >> 16) - y, bz = (s16)b.z - z;
	const int cx = (s16)c.xy - x, cy = (s16)(c.xy >> 16) - y, cz = (s16)c.z - z;
	double nx, ny, nz;
	if (RenderFace_ShortEdges(bx, by, bz, cx, cy, cz))
	{
		nx = by * cz - bz * cy;
		ny = bz * cx - bx * cz;
		nz = bx * cy - by * cx;
	}
	else
	{
		nx = (double)by * cz - (double)bz * cy;
		ny = (double)bz * cx - (double)bx * cz;
		nz = (double)bx * cy - (double)by * cx;
	}
	return nx * (x * eye[3] - eye[0]) + ny * (y * eye[3] - eye[1]) + nz * (z * eye[3] - eye[2]);
}
