#ifndef CTR_LEVEL_MESH_H
#define CTR_LEVEL_MESH_H

#include <common.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

// Keep the source block number as the lookup key for visibility lists.
typedef u16 LevelBlockIndices[len(((struct QuadBlock *)0)->index)];

struct LevelMesh
{
	LevelBlockIndices *indices;
	bool *animated;
	int animatedBlocks;
};

static inline void LevelMesh_Free(struct LevelMesh *mesh)
{
	free(mesh->indices);
	free(mesh->animated);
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
	bool valid = result.indices && result.animated;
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
		result.animatedBlocks += result.animated[i];
	}
	free(animated);
	if (!valid)
	{
		LevelMesh_Free(&result);
		return false;
	}
	*mesh = result;
	return true;
}

#endif
