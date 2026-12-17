#ifndef CTR_LEVEL_FACES_H
#define CTR_LEVEL_FACES_H

#include "LevelMesh.h"
#include <platform/graphics/native_level_faces.h>

static struct LevelMesh residentMesh;
static struct LevVertex *residentVertices;
static const struct mesh_info *drawingMesh;

static inline void LevelFaces_Record(const void *packet, const struct QuadBlock *block,
                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, u32 code)
{
	if (!drawingMesh || (code & 1))
	{
		return;
	}
	nativeLevelFaces.candidates++;
	uintptr_t offset = (uintptr_t)block - (uintptr_t)drawingMesh->ptrQuadBlockArray;
	size_t number = offset / sizeof(*block);
	if (offset % sizeof(*block) || number >= (size_t)drawingMesh->numQuadBlock || residentMesh.animated[number])
	{
		return;
	}
	struct NativeLevelFace face = {.packet = (uintptr_t)packet, .count = count};
	for (int i = 0; i < count; i++)
	{
		// MakeVertexQuad swaps the last two corners before triangulation.
		static const int quadOrder[] = {0, 1, 3, 2};
		int corner = indices[count == 4 ? quadOrder[i] : i];
		if ((unsigned)corner >= len(block->index))
		{
			return;
		}
		const struct LevVertex *vertex = &residentVertices[residentMesh.indices[number][corner]];
		if (memcmp(&vertex->pos, projected[corner].pos, sizeof(vertex->pos)) ||
		    memcmp(vertex->color_hi, projected[corner].color_hi, sizeof(face.rgb[i])))
		{
			return;
		}
		face.slot[i] = number * len(block->index) + corner;
		memcpy(face.rgb[i], vertex->color_hi, sizeof(face.rgb[i]));
	}
	NativeLevelFaces_Add(&nativeLevelFaces, &face);
}

#endif
