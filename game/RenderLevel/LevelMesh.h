#ifndef CTR_LEVEL_MESH_H
#define CTR_LEVEL_MESH_H

#include <common.h>
#include "LevelSurface.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

// Keep the source block number as the lookup key for visibility lists.
typedef u16 LevelBlockIndices[len(((struct QuadBlock *)0)->index)];

struct LevelMesh
{
	LevelBlockIndices *indices;
	int *extendedFaces;
	bool *animated;
	struct LevelSurface *surfaces;
	struct LevelSurfaceView surfaceView;
#if defined(CTR_DIAGNOSTICS)
	unsigned surfaceDraws, gridDraws, surfaceCulls, tileGrids;
	unsigned orientedGrids, animatedGrids, animatedTextures, waterGrids;
	int animatedBlocks;
#endif
};

static inline void LevelMesh_Free(struct LevelMesh *mesh)
{
	free(mesh->indices);
	free(mesh->extendedFaces);
	free(mesh->animated);
	free(mesh->surfaces);
	*mesh = (struct LevelMesh){0};
}

static inline bool LevelMesh_MarkAnimation(const struct Level *level, const struct mesh_info *source, bool *animated)
{
	const bool scenery = (level->configFlags & 4) != 0;
	const int count = scenery ? level->numSCVert : level->numWaterVertices;
	if (count < 0 || (count && (scenery ? !level->ptrSCVert : !level->ptr_water)))
	{
		return false;
	}
	for (int i = 0; i < count; i++)
	{
		const struct LevVertex *vertex = scenery ? level->ptrSCVert[i].v : level->ptr_water[i].v;
		uintptr_t offset = (uintptr_t)vertex - (uintptr_t)source->ptrVertexArray;
		size_t index = offset / sizeof(*vertex);
		if (!vertex || offset % sizeof(*vertex) || index >= (size_t)source->numVertex)
		{
			return false;
		}
		animated[index] = true;
	}
	return true;
}

// Match the visible grid to its trigger without assuming a fixed vertical gap.
static inline bool LevelMesh_IsPadOverlay(const struct LevVertex *vertices, const u16 *pad, const u16 *trigger)
{
	const int gap = vertices[trigger[0]].pos.y - vertices[pad[0]].pos.y;
	for (size_t j = 0; j < len(((struct QuadBlock *)0)->index); j++)
	{
		const SVec3 *a = &vertices[pad[j]].pos;
		const SVec3 *b = &vertices[trigger[j]].pos;
		if (a->x != b->x || a->z != b->z || b->y - a->y != gap)
		{
			return false;
		}
	}
	return true;
}

// Keep the pad at its true depth against karts. Include road blocks sharing
// an edge because the road can extend slightly above the pad at that edge.
static inline void LevelMesh_MarkPadGround(struct LevelMesh *mesh, const struct mesh_info *source, const struct LevelSurface *pad)
{
	for (int k = 0; k < source->numQuadBlock; k++)
	{
		const struct QuadBlock *block = &source->ptrQuadBlockArray[k];
		if ((s8)block->draw_order_low <= 0 || mesh->animated[k] || (block->quadFlags & (QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_COLLISION_SURFACE)))
		{
			continue;
		}
		struct LevelSurface *road = &mesh->surfaces[k];
		if (road->bounds[0][0] <= pad->bounds[1][0] && road->bounds[1][0] >= pad->bounds[0][0] &&
		    road->bounds[0][2] <= pad->bounds[1][2] && road->bounds[1][2] >= pad->bounds[0][2] &&
		    road->bounds[0][1] <= pad->bounds[1][1] && road->bounds[1][1] >= pad->bounds[0][1])
		{
			road->behindOverlay = true;
		}
	}
}

static inline void LevelMesh_FindPads(struct LevelMesh *mesh, const struct mesh_info *source)
{
	for (int i = 0; i < source->numQuadBlock; i++)
	{
		const struct QuadBlock *trigger = &source->ptrQuadBlockArray[i];
		if (!(trigger->quadFlags & QUADBLOCK_FLAG_TRIGGER) || !(trigger->terrain_type & COLL_STEP_TRIGGER_TURBO_PAD_MASK) || mesh->animated[i])
		{
			continue;
		}
		for (int k = 0; k < source->numQuadBlock; k++)
		{
			const struct QuadBlock *pad = &source->ptrQuadBlockArray[k];
			if (!mesh->animated[k] && !(pad->quadFlags & (QUADBLOCK_FLAG_TRIGGER | QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE)) &&
			    LevelMesh_IsPadOverlay(source->ptrVertexArray, pad->index, trigger->index))
			{
				LevelMesh_MarkPadGround(mesh, source, &mesh->surfaces[k]);
				break;
			}
		}
	}
}

// A sign can have neutral order when its supporting wall carries the
// positive order. Require a common plane and a strict inset on both axes.
static inline void LevelMesh_FindWallOverlays(struct LevelMesh *mesh, const struct mesh_info *source)
{
	for (int i = 0; i < source->numQuadBlock; i++)
	{
		const struct QuadBlock *block = &source->ptrQuadBlockArray[i];
		const int order = (s8)block->draw_order_low;
		if (mesh->animated[i] || order <= 0 || (block->draw_order_low & QUADBLOCK_DRAW_ORDER_LOW_DOUBLE_SIDED) ||
		    block->draw_order_high != order * 0x01010101u)
		{
			continue;
		}
		struct LevelSurface *wall = &mesh->surfaces[i];
		const int axis = wall->bounds[0][0] == wall->bounds[1][0] ? 0 : 2;
		const int width = 2 - axis;
		const int plane = wall->bounds[0][axis];
		if (wall->bounds[1][axis] != plane)
		{
			continue;
		}
		for (int j = 0; j < source->numQuadBlock; j++)
		{
			const struct LevelSurface *sign = &mesh->surfaces[j];
			if (sign->bounds[0][axis] != plane || sign->bounds[1][axis] != plane || mesh->animated[j])
			{
				continue;
			}
			const struct QuadBlock *panel = &source->ptrQuadBlockArray[j];
			if (!(s8)panel->draw_order_low && !panel->draw_order_high &&
			    sign->bounds[0][width] < sign->bounds[1][width] && sign->bounds[0][1] < sign->bounds[1][1] &&
			    wall->bounds[0][width] < sign->bounds[0][width] && wall->bounds[1][width] > sign->bounds[1][width] &&
			    wall->bounds[0][1] < sign->bounds[0][1] && wall->bounds[1][1] > sign->bounds[1][1])
			{
				wall->behindOverlay = true;
				break;
			}
		}
	}
}

static inline bool LevelMesh_Build(struct LevelMesh *mesh, const struct Level *level, const struct mesh_info *source)
{
	if (!source->ptrVertexArray || !source->ptrQuadBlockArray || source->numVertex <= 0 || source->numQuadBlock <= 0 ||
	    (size_t)source->numVertex > INT_MAX / sizeof(struct LevVertex) ||
	    (size_t)source->numQuadBlock > INT_MAX / sizeof(struct QuadBlock))
	{
		return false;
	}
	bool *animated = calloc(source->numVertex, sizeof(*animated));
	if (!animated || !LevelMesh_MarkAnimation(level, source, animated))
	{
		free(animated);
		return false;
	}
	struct LevelMesh result = {0};
	result.indices = malloc(source->numQuadBlock * sizeof(*result.indices));
	result.animated = calloc(source->numQuadBlock, sizeof(*result.animated));
	result.surfaces = calloc(source->numQuadBlock, sizeof(*result.surfaces));
	bool valid = result.indices && result.animated && result.surfaces;
	for (int i = 0; valid && i < source->numQuadBlock; i++)
	{
		const struct QuadBlock *block = &source->ptrQuadBlockArray[i];
		for (size_t j = 0; j < len(block->index); j++)
		{
			u16 index = block->index[j];
			if (index >= source->numVertex)
			{
				valid = false;
				break;
			}
			result.indices[i][j] = index;
			result.animated[i] |= animated[index];
		}
#if defined(CTR_DIAGNOSTICS)
		result.animatedBlocks += result.animated[i];
#endif
		result.surfaces[i].doubleSided = (s32)block->draw_order_low < 0;
		if (valid && !result.animated[i])
		{
			LevelSurface_Build(&result.surfaces[i], source->ptrVertexArray, result.indices[i]);
		}
	}
	free(animated);
	if (!valid)
	{
		LevelMesh_Free(&result);
		return false;
	}
	LevelMesh_FindPads(&result, source);
	LevelMesh_FindWallOverlays(&result, source);
	*mesh = result;
	return true;
}

#endif
