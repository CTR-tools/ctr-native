#ifndef CTR_LEVEL_SECTORS_H
#define CTR_LEVEL_SECTORS_H

#include "LevelFaces.h"
#include <platform/native_task.h>

struct LevelSurfaceResult
{
	u16 farthest;
	bool first, second, outside;
};

struct LevelSectorResult
{
	struct LevelSurfaceResult surface;
	u16 depth[len(((struct QuadBlock *)0)->index)];
	u16 minimum;
};

struct LevelSectorJob
{
	struct LevelSurfaceView view;
	size_t count;
	const struct LevelMesh *mesh;
	const struct LevVertex *vertices;
	MATRIX matrix;
	int threshold;
	struct LevelSectorResult *results;
};

static inline s64 LevelSectors_Depth(const MATRIX *matrix, const SVec3 *v)
{
	const s16 *row = matrix->m[2];
	const s64 z = (s64)row[0] * v->x + (s64)row[1] * v->y + (s64)row[2] * v->z;
	return matrix->t[2] + (z >> 12);
}

static inline struct LevelSurfaceResult LevelSectors_Project(const struct LevelSectorJob *job, size_t number, struct LevelSectorResult *grid)
{
	const struct LevelSurface *surface = &job->mesh->surfaces[number];
	const struct LevelSurfaceView *view = &job->view;
	if (LevelSurface_Outside(surface, view))
	{
		return (struct LevelSurfaceResult){.outside = true};
	}

	const u16 *indices = job->mesh->indices[number];
	int farthest = 0;
	bool coarse = true;
	const bool detailed = grid && surface->directGrid;
	const int count = detailed ? len(grid->depth) : 4;
	if (detailed)
	{
		grid->minimum = UINT16_MAX;
	}
	for (int i = 0; i < count; i++)
	{
		const SVec3 *v = &job->vertices[indices[i]].pos;
		const s64 depth = LevelSectors_Depth(&job->matrix, v);
		if (detailed)
		{
			// Zero rejects the whole grid, including overflow. The outer
			// rectangle instead uses a saturated ordering depth.
			grid->depth[i] = depth > 0 && depth <= UINT16_MAX ? (u16)depth : 0;
			if (grid->depth[i] < grid->minimum)
			{
				grid->minimum = grid->depth[i];
			}
		}
		if (i < 4)
		{
			if (depth < job->threshold || depth <= 0)
			{
				if (!detailed)
				{
					return (struct LevelSurfaceResult){0};
				}
				coarse = false;
			}
			if (depth > farthest)
			{
				farthest = depth > UINT16_MAX ? UINT16_MAX : (int)depth;
			}
		}
	}
	if (!coarse)
	{
		return (struct LevelSurfaceResult){0};
	}

	const SVec3 *anchor = &job->vertices[indices[1]].pos;
	const bool both = surface->doubleSided;
	return (struct LevelSurfaceResult){
		.farthest = farthest,
		.first = both || LevelSurface_Front(surface->normal[0], view->eye, anchor),
		.second = both || LevelSurface_Front(surface->normal[1], view->eye, anchor)};
}

static void LevelSectors_Prepare(void *context)
{
	const struct LevelSectorJob *job = context;
	for (size_t number = 0; number < job->count; number++)
	{
		if (!job->mesh->animated[number])
		{
			struct LevelSectorResult *result = &job->results[number];
			result->surface = LevelSectors_Project(job, number, result);
		}
	}
}

static inline bool LevelSectors_Matches(const struct LevelSectorJob *job, const struct LevelSurfaceView *view,
                                        const MATRIX *matrix, int threshold)
{
	return job->threshold == threshold && job->matrix.t[2] == matrix->t[2] &&
	       !memcmp(job->matrix.m[2], matrix->m[2], sizeof(matrix->m[2])) &&
	       !memcmp(&job->view, view, sizeof(*view));
}

#endif
