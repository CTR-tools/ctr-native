#ifndef CTR_LEVEL_SURFACE_H
#define CTR_LEVEL_SURFACE_H

#include <common.h>
#include "../ProjectionEye.h"

enum LevelRepeat
{
	LEVEL_REPEAT_NONE,
	LEVEL_REPEAT_ROWS,
	LEVEL_REPEAT_COLUMNS,
};

// Partial transition helpers interpolate the single low UV rectangle.
// Repeated materials need independent UV selection on all four grid faces.
static inline u32 LevelSurface_TransitionMask(enum LevelRepeat repeat, u32 nearMask)
{
	enum { ALL_CORNERS = 0x3c };
	return repeat == LEVEL_REPEAT_NONE ? nearMask : ALL_CORNERS;
}

// A single low layout can cover one tile of a repeated pair. Only reuse it
// when both halves describe the same outer UV rectangle and palette.
static inline enum LevelRepeat LevelSurface_Repeat(const struct QuadBlock *block)
{
	void *const *mid = block->ptr_texture_mid;
	const struct TextureLayout *low = block->ptr_texture_low;
	const struct TextureLayout *a = mid[0], *b = mid[3];
	if (!a || !b || !low || a == b)
	{
		return LEVEL_REPEAT_NONE;
	}
	if (a->clut != low->clut || b->clut != low->clut || a->tpage != low->tpage || b->tpage != low->tpage ||
	    a->u0 != low->u0 || a->v0 != low->v0 || b->u3 != low->u3 || b->v3 != low->v3)
	{
		return LEVEL_REPEAT_NONE;
	}
	if (a == mid[2] && b == mid[1] && a->u2 == low->u2 && a->v2 == low->v2 && b->u1 == low->u1 && b->v1 == low->v1)
	{
		return LEVEL_REPEAT_ROWS;
	}
	if (a == mid[1] && b == mid[2] && a->u1 == low->u1 && a->v1 == low->v1 && b->u2 == low->u2 && b->v2 == low->v2)
	{
		return LEVEL_REPEAT_COLUMNS;
	}
	return LEVEL_REPEAT_NONE;
}

// The low-detail surface is two triangles sharing the diagonal from 1 to 2.
// Their plane normals and bounds are independent of the camera.
struct LevelSurface
{
	float normal[2][3];
	s16 bounds[2][3];
	enum LevelRepeat repeat;
	bool doubleSided;
};

struct LevelSurfaceView
{
	double eye[4];
	float sides[4][4];
};

static inline void LevelSurface_Build(struct LevelSurface *surface, const struct LevVertex *vertices, const u16 *indices)
{
	double point[4][3];
	// Include edge and center vertices for curved, subdivided grids.
	for (size_t i = 0; i < len(((struct QuadBlock *)0)->index); i++)
	{
		const SVec3 *v = &vertices[indices[i]].pos;
		const s16 p[] = {v->x, v->y, v->z};
		for (int axis = 0; axis < 3; axis++)
		{
			if (i < len(point))
			{
				point[i][axis] = p[axis];
			}
			if (!i || p[axis] < surface->bounds[0][axis])
			{
				surface->bounds[0][axis] = p[axis];
			}
			if (!i || p[axis] > surface->bounds[1][axis])
			{
				surface->bounds[1][axis] = p[axis];
			}
		}
	}
	for (int i = 0; i < 3; i++)
	{
		const int j = (i + 1) % 3, k = (i + 2) % 3;
		const double dy = point[2][j] - point[1][j], dz = point[2][k] - point[1][k];
		surface->normal[0][i] = (float)(dy * (point[0][k] - point[1][k]) - dz * (point[0][j] - point[1][j]));
		surface->normal[1][i] = (float)(dz * (point[3][j] - point[1][j]) - dy * (point[3][k] - point[1][k]));
	}
}

static inline void LevelSurface_Begin(struct LevelSurfaceView *view, const float rows[3][4], const float lens[3])
{
	ProjectionEye_FromRows(view->eye, rows);
	for (int i = 0; i < 4; i++)
	{
		for (int axis = 0; axis < 2; axis++)
		{
			const float extent = lens[axis] * rows[2][i];
			const float offset = lens[2] * rows[axis][i];
			view->sides[2 * axis][i] = extent + offset;
			view->sides[2 * axis + 1][i] = extent - offset;
		}
	}
}

static inline bool LevelSurface_Outside(const struct LevelSurface *surface, const struct LevelSurfaceView *view)
{
	for (int i = 0; i < 4; i++)
	{
		const float *p = view->sides[i];
		const double distance = p[3] + (double)p[0] * surface->bounds[p[0] > 0][0] +
		                        (double)p[1] * surface->bounds[p[1] > 0][1] + (double)p[2] * surface->bounds[p[2] > 0][2];
		if (distance < 0)
		{
			return true;
		}
	}
	return false;
}

static inline bool LevelSurface_Front(const float normal[3], const double eye[4], const SVec3 *anchor)
{
	return normal[0] * (anchor->x * eye[3] - eye[0]) + normal[1] * (anchor->y * eye[3] - eye[1]) +
	       normal[2] * (anchor->z * eye[3] - eye[2]) > 0;
}

#endif
