#pragma once

#include <math.h>
#include "../CameraView.h"
#include <platform/native_projection.h>

struct LevelPoint
{
	NativeProjectionVertex screen;
	u16 depth;
};

static inline s16 ViewProjection_ClampAxis(int value)
{
	return value < INT16_MIN ? INT16_MIN : value > INT16_MAX ? INT16_MAX : value;
}

// Bound the whole frustum, then intersect its bounds with the world.
// Clipping each corner ray first loses distant points between the rays.
static inline void ViewProjection_IncludeFarAxis(int position, int *minimum, int *maximum)
{
	const int value = ViewProjection_ClampAxis(position);
	if (value < *minimum)
	{
		*minimum = value;
	}
	if (value > *maximum)
	{
		*maximum = value;
	}
}

static inline int LevelProjection_Pixel(int axis, int extent, double scale)
{
	const int value = ViewProjection_ClampAxis(axis);
	const double pixel = extent * 0.5 + value * scale;
	return pixel < -1024 ? -1024 : pixel > 1023 ? 1023 : (int)floor(pixel);
}

static inline NativeProjectionVertex ViewProjection_Precise(const struct PushBuffer *pb, const double precise[3], double scale, float w)
{
	double x = pb->rect.w * 0.5 + scale * (precise[0] < -32768 ? -32768 : precise[0] > 32767 ? 32767 : precise[0]);
	double y = pb->rect.h * 0.5 + scale * (precise[1] < -32768 ? -32768 : precise[1] > 32767 ? 32767 : precise[1]);
	if (w <= 0 || fabs(x) > 16384 || fabs(y) > 16384)
	{
		x = x < -1024 ? -1024 : x > 1023 ? 1023 : x;
		y = y < -1024 ? -1024 : y > 1023 ? 1023 : y;
		w = 0;
	}
	return (NativeProjectionVertex){(float)x, (float)y, w, 0};
}

static inline struct LevelPoint ViewProjection_Screen(const struct PushBuffer *pb, const int eye[3], const double precise[3])
{
	const int lens = (u16)pb->distanceToScreen_PREV;
	const int depth = eye[2] < 0 ? 0 : eye[2] > UINT16_MAX ? UINT16_MAX : eye[2];
	const bool nearPlane = depth * 2 <= lens;
	const double packedScale = nearPlane ? 131071.0 / 65536 : (double)lens / depth;
	const u32 xy = CTR_PackS16Pair(LevelProjection_Pixel(eye[0], pb->rect.w, packedScale),
	                               LevelProjection_Pixel(eye[1], pb->rect.h, packedScale));
	float w = nearPlane || precise[2] <= 0 ? 0 : (float)precise[2];
	const double scale = w > 0 ? lens / precise[2] : packedScale;
	NativeProjectionVertex screen = ViewProjection_Precise(pb, precise, scale, w);
	screen.value = xy;
	return (struct LevelPoint){screen, depth};
}

// Sky and weather vertices rotate around the camera. Local effects such
// as beaker rain add a translation already expressed in view space.
struct EffectView
{
	const struct PushBuffer *pb;
	const struct CameraProjection *camera;
	int offset[3];
};

static inline struct EffectView EffectView_Begin(const struct PushBuffer *pb)
{
	return (struct EffectView){pb, g_config.renderer == RENDERER_NATIVE ? CameraView_Projection(pb) : NULL, {0}};
}

static inline struct LevelPoint EffectView_ProjectPoint(const struct EffectView *view, u32 xy, s16 z, u32 *flags)
{
	const s16 x = xy, y = xy >> 16;
	int eye[3];
	double precise[3];
	for (int i = 0; i < 3; i++)
	{
		const s16 *r = view->pb->matrix_ViewProj.m[i];
		const s64 d = (s64)r[0] * x + (s64)r[1] * y + (s64)r[2] * z;
		eye[i] = view->offset[i] + (d >> 12);
		double rotated = (double)d;
		if (view->camera)
		{
			const double *row = view->camera->rotation + i * 3;
			rotated = row[0] * x + row[1] * y + row[2] * z;
		}
		precise[i] = view->offset[i] + rotated / FP_ONE;
	}
	const struct LevelPoint point = ViewProjection_Screen(view->pb, eye, precise);
	// Preserve the masks used by the shared sky and weather visibility tests.
	if (eye[2] < 0 || eye[2] > UINT16_MAX)
	{
		*flags |= 1u << 18;
	}
	if (point.depth * 2 <= (u16)view->pb->distanceToScreen_PREV)
	{
		*flags |= 1u << 17;
	}
	return point;
}

static inline NativeProjectionVertex EffectView_Project(const struct EffectView *view, u32 xy, s16 z, u32 *flags)
{
	return EffectView_ProjectPoint(view, xy, z, flags).screen;
}

static inline void ViewProjection_Rotate(const s16 rotation[3][3], s16 x, s16 y, s16 z, int out[3])
{
	for (int i = 0; i < 3; i++)
	{
		const s16 *r = rotation[i];
		out[i] = ((s64)r[0] * x + (s64)r[1] * y + (s64)r[2] * z) >> 12;
	}
}

static inline struct LevelPoint ViewProjection_Local(const struct PushBuffer *pb, const s16 rotation[3][3], const int origin[3],
                                                     u32 xy, s16 z)
{
	const s16 x = xy, y = xy >> 16;
	int eye[3];
	double precise[3];
	for (int i = 0; i < 3; i++)
	{
		const s16 *r = rotation[i];
		const s64 d = (s64)r[0] * x + (s64)r[1] * y + (s64)r[2] * z;
		eye[i] = origin[i] + (d >> 12);
		precise[i] = origin[i] + (double)d / FP_ONE;
	}
	return ViewProjection_Screen(pb, eye, precise);
}

static inline struct LevelPoint ViewProjection_World(const struct PushBuffer *pb, u32 xy, s16 z)
{
	return ViewProjection_Local(pb, pb->matrix_ViewProj.m, pb->matrix_ViewProj.t, xy, z);
}
