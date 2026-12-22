#ifndef CTR_LEVEL_SURFACE_H
#define CTR_LEVEL_SURFACE_H

#include <common.h>
#include "../ProjectionEye.h"

// The fourth slot can hold either an inline texture or a mosaic pointer.
static inline int LevelSurface_MidLod(const struct MainRenderLevelGeometryScratch *lod, int depth, bool inlineDetail)
{
	return (depth < lod->textureLodDepthThreshold0) + (depth < lod->textureLodDepthThreshold1) +
	       (inlineDetail && depth < lod->topLevelNearDepthThreshold);
}

// Additive panels only read depth. Draw their tiles together at the nearest
// edge so a later opaque wall cannot overwrite part of the glow.
static inline int LevelSurface_GridOrderDepth(const struct QuadBlock *block, u16 tpage, const u16 *depth, int farthest, int *nearest)
{
	enum { blendMask = getTPage(0, 3, 0, 0) };
	if ((tpage & blendMask) != getTPage(0, ADD, 0, 0) || block->draw_order_high || (s8)block->draw_order_low)
	{
		return farthest;
	}
	if (!*nearest)
	{
		*nearest = depth[0];
		for (size_t i = 1; i < len(block->index); i++)
		{
			if (depth[i] < *nearest)
			{
				*nearest = depth[i];
			}
		}
	}
	return *nearest;
}

enum LevelRepeat
{
	LEVEL_REPEAT_NONE,
	LEVEL_REPEAT_ROWS,
	LEVEL_REPEAT_COLUMNS,
	LEVEL_REPEAT_GRID,
};

// A static low rectangle cannot follow animated slots or represent a tile
// that is also used verbatim on just one of the four faces.
static inline bool LevelSurface_NeedsGrid(const struct QuadBlock *block)
{
	bool needsGrid = false;
	for (size_t i = 0; i < len(block->ptr_texture_mid); i++)
	{
		const void *mid = block->ptr_texture_mid[i];
		if (!mid)
		{
			return false;
		}
		needsGrid |= ((uintptr_t)mid & 1) || mid == block->ptr_texture_low;
	}
	return needsGrid;
}

// Compare the two endpoints of every internal edge. Mirrored tiles can
// agree at the centre but disagree at the perimeter (or vice versa).
static inline bool LevelSurface_HasUvSeam(const struct QuadBlock *block)
{
	const struct TextureLayout *low = block->ptr_texture_low;
	for (size_t i = 0; i < len(block->ptr_texture_mid); i++)
	{
		const struct TextureLayout *tile = block->ptr_texture_mid[i];
		// Separate mip artwork has its own UV space. A collapsed slot is
		// padding on triangular blocks and has no edge to compare.
		if (tile->tpage != low->tpage || tile->clut != low->clut ||
		    (tile->u0 == tile->u1 && tile->u0 == tile->u2 && tile->u0 == tile->u3 &&
		     tile->v0 == tile->v1 && tile->v0 == tile->v2 && tile->v0 == tile->v3))
		{
			return false;
		}
	}
	const struct TextureLayout *a = block->ptr_texture_mid[0], *b = block->ptr_texture_mid[1];
	const struct TextureLayout *c = block->ptr_texture_mid[2], *d = block->ptr_texture_mid[3];
	return a->u1 != b->u0 || a->v1 != b->v0 || a->u3 != b->u2 || a->v3 != b->v2 ||
	       c->u1 != d->u0 || c->v1 != d->v0 || c->u3 != d->u2 || c->v3 != d->v2 ||
	       a->u2 != c->u0 || a->v2 != c->v0 || a->u3 != c->u1 || a->v3 != c->v1 ||
	       b->u2 != d->u0 || b->v2 != d->v0 || b->u3 != d->u1 || b->v3 != d->v1;
}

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

static const int sDrawLevelOvr1PGridFaceIndices[4][4] = {
    {0, 4, 5, 6},
    {4, 1, 6, 7},
    {5, 6, 2, 8},
    {6, 7, 8, 3},
};

// Both the outer rectangle and the four grid faces share the 1-to-2 diagonal.
struct LevelSurface
{
	float normal[2][3];
	float gridNormal[4][2][3];
	s16 bounds[2][3];
	enum LevelRepeat repeat;
	bool doubleSided, directGrid, animatedTexture, nearGrid, behindOverlay;
};

struct LevelSurfaceView
{
	double eye[4];
	float sides[4][4];
};

static inline void LevelSurface_Normals(float normal[2][3], const double points[9][3], const int corners[4])
{
	const double *point[4] = {points[corners[0]], points[corners[1]], points[corners[2]], points[corners[3]]};
	for (int i = 0; i < 3; i++)
	{
		const int j = (i + 1) % 3, k = (i + 2) % 3;
		const double dy = point[2][j] - point[1][j], dz = point[2][k] - point[1][k];
		normal[0][i] = (float)(dy * (point[0][k] - point[1][k]) - dz * (point[0][j] - point[1][j]));
		normal[1][i] = (float)(dz * (point[3][j] - point[1][j]) - dy * (point[3][k] - point[1][k]));
	}
}

static inline void LevelSurface_Build(struct LevelSurface *surface, const struct LevVertex *vertices, const u16 *indices)
{
	double point[9][3];
	// Include edge and center vertices for curved, subdivided grids.
	for (size_t i = 0; i < len(((struct QuadBlock *)0)->index); i++)
	{
		const SVec3 *v = &vertices[indices[i]].pos;
		const s16 p[] = {v->x, v->y, v->z};
		for (int axis = 0; axis < 3; axis++)
		{
			point[i][axis] = p[axis];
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
	static const int outer[] = {0, 1, 2, 3};
	LevelSurface_Normals(surface->normal, point, outer);
	for (int face = 0; face < 4; face++)
	{
		LevelSurface_Normals(surface->gridNormal[face], point, sDrawLevelOvr1PGridFaceIndices[face]);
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
