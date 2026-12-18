#ifndef CTR_LEVEL_SECTORS_H
#define CTR_LEVEL_SECTORS_H

#include "LevelFaces.h"
#include <platform/native_task.h>

struct LevelSurfaceResult
{
	u16 farthest;
	bool first, second, outside;
};

struct LevelSectorJob
{
	struct LevelSurfaceView view;
	size_t count;
	const struct LevelMesh *mesh;
	const struct LevVertex *vertices;
	MATRIX matrix;
	int threshold;
	struct LevelSurfaceResult *results;
};

static inline s64 LevelSectors_Depth(const MATRIX *matrix, const SVec3 *v)
{
	const s16 *row = matrix->m[2];
	const s64 z = (s64)row[0] * v->x + (s64)row[1] * v->y + (s64)row[2] * v->z;
	return matrix->t[2] + (z >> 12);
}

static inline struct LevelSurfaceResult LevelSectors_Project(const struct LevelSectorJob *job, size_t number)
{
	const struct LevelSurface *surface = &job->mesh->surfaces[number];
	const struct LevelSurfaceView *view = &job->view;
	if (LevelSurface_Outside(surface, view))
	{
		return (struct LevelSurfaceResult){.outside = true};
	}

	const u16 *indices = job->mesh->indices[number];
	int farthest = 0;
	for (int i = 0; i < 4; i++)
	{
		const SVec3 *v = &job->vertices[indices[i]].pos;
		const s64 depth = LevelSectors_Depth(&job->matrix, v);
		if (depth < job->threshold || depth <= 0)
		{
			// A zero depth leaves the transition grid to the main thread.
			return (struct LevelSurfaceResult){0};
		}
		if (depth > farthest)
		{
			farthest = depth > UINT16_MAX ? UINT16_MAX : (int)depth;
		}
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
			job->results[number] = LevelSectors_Project(job, number);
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
