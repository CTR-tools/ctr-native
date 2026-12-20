#pragma once

#include <math.h>
#include "RenderVertex.h"
#include <platform/graphics/native_model_stream.h>

// Screen-space models keep their own lens and skip the world transform stream.
static inline NativeProjectionVertex RenderFace_Project(const MATRIX *m, const struct NativeModelProjection *view,
                                                        struct RenderBucketPackedVertex v, int width, int height, int lens)
{
	const int x = (s16)v.xy, y = (s16)(v.xy >> 16), z = (s16)v.z;
	double eye[3];
	for (int i = 0; i < 3; i++)
	{
		if (view && view->active)
		{
			const double *r = view->rotation + i * 3;
			eye[i] = view->translation[i] + (r[0] * x + r[1] * y + r[2] * z) / FP_ONE;
		}
		else
		{
			const s16 *r = m->m[i];
			eye[i] = m->t[i] + ((double)r[0] * x + (double)r[1] * y + (double)r[2] * z) / FP_ONE;
		}
	}
	if (eye[2] <= 0)
	{
		return (NativeProjectionVertex){0};
	}
	const double scale = lens / eye[2];
	return (NativeProjectionVertex){.x = (width >> 1) + eye[0] * scale, .y = (height >> 1) + eye[1] * scale, .w = eye[2]};
}

// The instance stores the target channels as high nibbles in BGR order.
static inline u32 RenderFace_Fade(u32 color, u32 target, int alpha)
{
	u32 result = 0;
	for (int shift = 0; shift <= 16; shift += 8)
	{
		const int source = (color >> shift) & 255;
		const int end = (target >> (16 - shift + 4)) & 255;
		const int value = source + (((end - source) * alpha) >> 12);
		result |= (u32)(value < 0 ? 0 : value > 255 ? 255 : value) << shift;
	}
	return result;
}

static inline struct RenderBucketPackedVertex RenderFace_Reflect(struct RenderBucketPackedVertex v, s16 plane)
{
	v.xy = CTR_PackS16Pair((s16)v.xy, 2 * plane - (s16)(v.xy >> 16));
	return v;
}

static inline double RenderFace_ScreenArea(const NativeProjectionVertex p[3])
{
	return ((double)p[1].x - p[0].x) * ((double)p[2].y - p[0].y) -
	       ((double)p[1].y - p[0].y) * ((double)p[2].x - p[0].x);
}

// Weight projected endpoints by eye depth to intersect in model space.
// Using absolute distances makes the result independent of edge traversal.
static inline NativeProjectionVertex RenderFace_Intersection(NativeProjectionVertex a, NativeProjectionVertex b, int da, int db)
{
	if (!da)
	{
		return a;
	}
	if (!db)
	{
		return b;
	}
	const double wa = fabs((double)db), wb = fabs((double)da);
	const double za = wa * a.w, zb = wb * b.w;
	const double z = za + zb;
	return (NativeProjectionVertex){
	    .x = (za * a.x + zb * b.x) / z, .y = (za * a.y + zb * b.y) / z, .w = z / (wa + wb)};
}

static inline struct RenderBucketPackedVertex RenderFace_RotateSplit(const MATRIX *matrix, struct RenderBucketPackedVertex v)
{
	const int x = (s16)v.xy, y = (s16)(v.xy >> 16), z = (s16)v.z;
	int out[3];
	for (int i = 0; i < 3; i++)
	{
		const s16 *r = matrix->m[i];
		const s64 d = ((s64)r[0] * x + (s64)r[1] * y + (s64)r[2] * z) >> 12;
		out[i] = d < INT16_MIN ? INT16_MIN : d > INT16_MAX ? INT16_MAX : (int)d;
	}
	return (struct RenderBucketPackedVertex){CTR_PackS16Pair(out[0], out[1]), (u32)out[2]};
}

static inline s64 RenderFace_ViewAxis(const MATRIX *matrix, struct RenderBucketPackedVertex vertex, int axis)
{
	const s16 *row = matrix->m[axis];
	const s64 value = (s64)row[0] * (s16)vertex.xy + (s64)row[1] * (s16)(vertex.xy >> 16) + (s64)row[2] * (s16)vertex.z;
	return matrix->t[axis] + (value >> 12);
}

static inline int RenderFace_Depth(const MATRIX *matrix, struct RenderBucketPackedVertex vertex)
{
	const s64 depth = RenderFace_ViewAxis(matrix, vertex, 2);
	return depth <= 0 ? 0 : depth > UINT16_MAX ? UINT16_MAX : (int)depth;
}

// Visibility and push-buffer metadata use integer pixels. Bound magnification
// at the near plane, including for boxes that straddle the camera.
static inline int RenderFace_BoundPixel(s64 axis, int center, int lens, int depth)
{
	const s64 scale = 2 * depth <= lens ? 0x1ffff : ((s64)lens << 16) / depth;
	const s64 pixel = center + ((axis * scale) >> 16);
	return pixel < INT16_MIN ? INT16_MIN : pixel > INT16_MAX ? INT16_MAX : (int)pixel;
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
