#pragma once

#include <math.h>
#include "../CameraView.h"
#include <platform/native_projection.h>

struct LevelPoint
{
	NativeProjectionVertex screen;
	u16 depth;
};

struct LevelProjectionEntry
{
	struct LevelPoint point;
	u32 view;
	SVec3 position;
	float exact[3];
};

enum { LEVEL_POINT_CACHE_SIZE = 2048 };

static struct
{
	const struct PushBuffer *buffer;
	const struct CameraProjection *camera;
	u32 view;
	struct LevelProjectionEntry vertices[LEVEL_POINT_CACHE_SIZE], midpoints[LEVEL_POINT_CACHE_SIZE];
	struct LevelPoint corners[3];
} levelProjection;

static inline void LevelProjection_Begin(const struct PushBuffer *pb, const struct CameraProjection *camera)
{
	levelProjection.buffer = pb;
	levelProjection.camera = camera;
	if (!++levelProjection.view)
	{
		memset(levelProjection.vertices, 0, sizeof(levelProjection.vertices));
		memset(levelProjection.midpoints, 0, sizeof(levelProjection.midpoints));
		levelProjection.view = 1;
	}
}

// Integer coordinates control the existing clip masks and depth bins. The
// unrounded camera and fractional inputs determine the rasterized position.
static inline void LevelProjection_View(const s16 *pos, const float *exact, int eye[3], double precise[3])
{
	const MATRIX *m = &levelProjection.buffer->matrix_ViewProj;
	const struct CameraProjection *camera = levelProjection.camera;
	const double x = exact ? exact[0] : pos[0];
	const double y = exact ? exact[1] : pos[1];
	const double z = exact ? exact[2] : pos[2];
	for (int i = 0; i < 3; i++)
	{
		const s16 *r = m->m[i];
		const s64 d = (s64)r[0] * pos[0] + (s64)r[1] * pos[1] + (s64)r[2] * pos[2];
		eye[i] = m->t[i] + (d >> 12);
		if (camera)
		{
			const double *row = camera->rotation + i * 3;
			precise[i] = (row[0] * x + row[1] * y + row[2] * z) / FP_ONE + camera->translation[i];
		}
		else
		{
			precise[i] = (r[0] * x + r[1] * y + r[2] * z) / FP_ONE + m->t[i];
		}
	}
}

static inline int LevelProjection_Pixel(int axis, int extent, double scale)
{
	const int value = axis < INT16_MIN ? INT16_MIN : axis > INT16_MAX ? INT16_MAX : axis;
	const double pixel = extent * 0.5 + value * scale;
	return pixel < -1024 ? -1024 : pixel > 1023 ? 1023 : (int)floor(pixel);
}

static inline struct LevelPoint LevelProjection_Screen(const int eye[3], const double precise[3])
{
	const struct PushBuffer *pb = levelProjection.buffer;
	const int lens = (u16)pb->distanceToScreen_PREV;
	const int depth = eye[2] < 0 ? 0 : eye[2] > UINT16_MAX ? UINT16_MAX : eye[2];
	const bool nearPlane = depth * 2 <= lens;
	const double packedScale = nearPlane ? 131071.0 / 65536 : (double)lens / depth;
	const u32 xy = CTR_PackS16Pair(LevelProjection_Pixel(eye[0], pb->rect.w, packedScale),
	                               LevelProjection_Pixel(eye[1], pb->rect.h, packedScale));
	float w = nearPlane || precise[2] <= 0 ? 0 : (float)precise[2];
	const double scale = w > 0 ? lens / precise[2] : packedScale;
	double x = pb->rect.w * 0.5 + scale * (precise[0] < -32768 ? -32768 : precise[0] > 32767 ? 32767 : precise[0]);
	double y = pb->rect.h * 0.5 + scale * (precise[1] < -32768 ? -32768 : precise[1] > 32767 ? 32767 : precise[1]);
	if (w <= 0 || fabs(x) > 16384 || fabs(y) > 16384)
	{
		x = x < -1024 ? -1024 : x > 1023 ? 1023 : x;
		y = y < -1024 ? -1024 : y > 1023 ? 1023 : y;
		w = 0;
	}
	return (struct LevelPoint){{(float)x, (float)y, w, xy}, depth};
}

static inline struct LevelPoint LevelProjection_Project(const s16 *pos, const float *exact)
{
	int eye[3];
	double precise[3];
	LevelProjection_View(pos, exact, eye, precise);
	return LevelProjection_Screen(eye, precise);
}

static inline struct LevelPoint LevelProjection_Cached(struct LevelProjectionEntry *entry, const s16 *pos, const float *exact)
{
	if (entry->view != levelProjection.view || memcmp(&entry->position, pos, 3 * sizeof(s16)) ||
	    (exact && memcmp(entry->exact, exact, sizeof(entry->exact))))
	{
		entry->point = LevelProjection_Project(pos, exact);
		entry->view = levelProjection.view;
		memcpy(&entry->position, pos, 3 * sizeof(s16));
		if (exact)
		{
			memcpy(entry->exact, exact, sizeof(entry->exact));
		}
	}
	return entry->point;
}

static inline void LevelProjection_Vertex(int slot, u16 index, const SVec3 *v)
{
	levelProjection.corners[slot] = LevelProjection_Cached(&levelProjection.vertices[index % LEVEL_POINT_CACHE_SIZE], &v->x, NULL);
}

static inline void LevelProjection_Midpoint(const s16 *pos, const float *exact)
{
	const u32 hash = CTR_PackS16Pair(pos[0], pos[1]) ^ (u32)pos[2] * 2246822519u;
	const u32 slot = (u32)(((u64)(hash * 2654435761u) * LEVEL_POINT_CACHE_SIZE) >> 32);
	levelProjection.corners[2] = LevelProjection_Cached(&levelProjection.midpoints[slot], pos, exact);
}
