#ifndef CTR_LEVEL_SURFACE_H
#define CTR_LEVEL_SURFACE_H

#include <common.h>

// The low-detail surface is two triangles sharing the diagonal from 1 to 2.
// Their plane normals and bounds are independent of the camera.
struct LevelSurface
{
	float normal[2][3];
	s16 bounds[2][3];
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
	// Cofactors of the world-to-eye matrix give the camera in homogeneous
	// coordinates, including the orientation of a reflected view.
	for (int i = 0; i < 4; i++)
	{
		const int a = i == 0 ? 1 : 0;
		const int b = i < 2 ? 2 : 1;
		const int c = i < 3 ? 3 : 2;
		const double minor =
		    rows[0][a] * ((double)rows[1][b] * rows[2][c] - (double)rows[1][c] * rows[2][b]) -
		    rows[0][b] * ((double)rows[1][a] * rows[2][c] - (double)rows[1][c] * rows[2][a]) +
		    rows[0][c] * ((double)rows[1][a] * rows[2][b] - (double)rows[1][b] * rows[2][a]);
		view->eye[i] = i % 2 ? minor : -minor;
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
