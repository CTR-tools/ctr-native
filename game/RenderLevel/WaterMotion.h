#pragma once

#include <common.h>
#include "../RenderBucket/RenderPose.h"

struct WaterChange
{
	size_t index;
	struct LevVertex before;
};

struct WaterMotion
{
	struct LevVertex *vertices;
	struct WaterChange *changes;
	size_t capacity, changeCapacity, count;
	struct mesh_info *source;
	bool copied;
};

static inline void WaterMotion_Reset(struct WaterMotion *motion)
{
	free(motion->vertices);
	free(motion->changes);
	*motion = (struct WaterMotion){0};
}

static inline void WaterMotion_Begin(struct WaterMotion *motion, struct mesh_info *mesh, int animated)
{
	motion->source = NULL;
	motion->copied = false;
	motion->count = 0;
	if (!mesh || !mesh->ptrVertexArray || mesh->numVertex <= 0 || animated <= 0 ||
	    (size_t)mesh->numVertex > SIZE_MAX / sizeof(*motion->vertices) ||
	    (size_t)animated > SIZE_MAX / sizeof(*motion->changes))
	{
		return;
	}
	if ((size_t)mesh->numVertex > motion->capacity)
	{
		struct LevVertex *vertices = realloc(motion->vertices, mesh->numVertex * sizeof(*vertices));
		if (!vertices)
		{
			return;
		}
		motion->vertices = vertices;
		motion->capacity = mesh->numVertex;
	}
	if ((size_t)animated > motion->changeCapacity)
	{
		struct WaterChange *changes = realloc(motion->changes, animated * sizeof(*changes));
		if (!changes)
		{
			return;
		}
		motion->changes = changes;
		motion->changeCapacity = animated;
	}
	motion->source = mesh;
}

// Called after the visibility check and before the tick writes the vertex.
static inline void WaterMotion_Record(struct WaterMotion *motion, const struct LevVertex *vertex)
{
	if (!motion->source || motion->count >= motion->changeCapacity)
	{
		return;
	}
	uintptr_t offset = (uintptr_t)vertex - (uintptr_t)motion->source->ptrVertexArray;
	size_t index = offset / sizeof(*vertex);
	if (offset % sizeof(*vertex) || index >= (size_t)motion->source->numVertex)
	{
		return;
	}
	motion->changes[motion->count++] = (struct WaterChange){index, *vertex};
}

static inline struct mesh_info WaterMotion_Sample(struct WaterMotion *motion, struct mesh_info *mesh, int phase)
{
	struct mesh_info sampled = *mesh;
	if (motion->source != mesh || !motion->count)
	{
		return sampled;
	}
	// Static vertices only need copying once for all views and samples of this tick.
	if (!motion->copied)
	{
		memcpy(motion->vertices, mesh->ptrVertexArray, mesh->numVertex * sizeof(*motion->vertices));
		motion->copied = true;
	}
	sampled.ptrVertexArray = motion->vertices;
	for (size_t i = 0; i < motion->count; i++)
	{
		const struct WaterChange *change = &motion->changes[i];
		const struct LevVertex *a = &change->before;
		const struct LevVertex *b = &mesh->ptrVertexArray[change->index];
		struct LevVertex *out = &motion->vertices[change->index];
		out->pos.x = RenderPose_Lerp(a->pos.x, b->pos.x, phase);
		out->pos.y = RenderPose_Lerp(a->pos.y, b->pos.y, phase);
		out->pos.z = RenderPose_Lerp(a->pos.z, b->pos.z, phase);
		for (int c = 0; c < 3; c++)
		{
			out->color_hi[c] = RenderPose_Lerp(a->color_hi[c], b->color_hi[c], phase);
			out->color_lo[c] = RenderPose_Lerp(a->color_lo[c], b->color_lo[c], phase);
		}
	}
	return sampled;
}
