#ifndef CTR_LEVEL_SECTORS_H
#define CTR_LEVEL_SECTORS_H

#include "LevelFaces.h"
#include <platform/native_task.h>

struct LevelSurfaceResult
{
	u16 farthest;
	bool first, second;
};

struct LevelSectorJob
{
	const struct VisMemBspListNode *start;
	const struct QuadBlock *blocks;
	size_t count;
	const struct LevelMesh *mesh;
	const struct LevVertex *vertices;
	MATRIX matrix;
	int threshold;
	struct LevelSurfaceResult *results;
};

static inline struct LevelSurfaceResult LevelSectors_Project(const struct LevelSectorJob *job, size_t number)
{
	const struct LevelSurface *surface = &job->mesh->surfaces[number];
	const struct LevelSurfaceView *view = &job->mesh->surfaceView;
	if (LevelSurface_Outside(surface, view))
	{
		return (struct LevelSurfaceResult){.farthest = 1};
	}

	const u16 *indices = job->mesh->indices[number];
	const s16 *row = job->matrix.m[2];
	int farthest = 0;
	for (int i = 0; i < 4; i++)
	{
		const SVec3 *v = &job->vertices[indices[i]].pos;
		const s64 z = (s64)row[0] * v->x + (s64)row[1] * v->y + (s64)row[2] * v->z;
		const s64 depth = job->matrix.t[2] + (z >> 12);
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
	const bool both = (s32)job->blocks[number].draw_order_low < 0;
	return (struct LevelSurfaceResult){
		farthest, both || LevelSurface_Front(surface->normal[0], view->eye, anchor),
		both || LevelSurface_Front(surface->normal[1], view->eye, anchor)};
}

static void LevelSectors_Prepare(void *context)
{
	const struct LevelSectorJob *job = context;
	for (const struct VisMemBspListNode *node = job->start; node; node = node->next)
	{
		const struct BSP *bsp = node->bsp;
		const struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		uintptr_t offset = (uintptr_t)block - (uintptr_t)job->blocks;
		if (offset % sizeof(*block))
		{
			continue;
		}
		size_t number = offset / sizeof(*block);
		for (int i = 0; i < bsp->data.leaf.numQuads && number < job->count; i++, number++)
		{
			if (!job->mesh->animated[number])
			{
				job->results[number] = LevelSectors_Project(job, number);
			}
		}
	}
}

#endif
