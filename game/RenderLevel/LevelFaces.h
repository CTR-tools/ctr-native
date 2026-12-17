#ifndef CTR_LEVEL_FACES_H
#define CTR_LEVEL_FACES_H

#include "LevelMesh.h"
#include <platform/graphics/native_level_faces.h>

static struct LevelMesh residentMesh;
static struct LevVertex *residentVertices;
static const struct mesh_info *drawingMesh;

static inline bool LevelFaces_Record(void *packet, const struct QuadBlock *block,
                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, u32 code)
{
	if (!drawingMesh || (code & 1))
	{
		return false;
	}
	nativeLevelFaces.candidates++;
	uintptr_t offset = (uintptr_t)block - (uintptr_t)drawingMesh->ptrQuadBlockArray;
	size_t number = offset / sizeof(*block);
	if (offset % sizeof(*block) || number >= (size_t)drawingMesh->numQuadBlock || residentMesh.animated[number])
	{
		return false;
	}
	const bool direct = nativeLevelFaces.direct;
	if (direct && number >= (1u << 24) / len(block->index))
	{
		return false;
	}
	struct NativeLevelFace face = {.packet = (uintptr_t)packet, .count = count};
	for (int i = 0; i < count; i++)
	{
		// MakeVertexQuad swaps the last two corners before triangulation.
		static const int quadOrder[] = {0, 1, 3, 2};
		int corner = indices[count == 4 ? quadOrder[i] : i];
		if ((unsigned)corner >= len(block->index))
		{
			return false;
		}
		const struct LevVertex *vertex = &residentVertices[residentMesh.indices[number][corner]];
		if ((direct && !projected[corner].depth) || memcmp(&vertex->pos, projected[corner].pos, sizeof(vertex->pos)) ||
		    memcmp(vertex->color_hi, projected[corner].color_hi, sizeof(face.rgb[i])))
		{
			return false;
		}
		face.slot[i] = number * len(block->index) + corner;
		if (!direct)
		{
			memcpy(face.rgb[i], vertex->color_hi, sizeof(face.rgb[i]));
		}
	}
	if (!direct)
	{
		NativeLevelFaces_Add(&nativeLevelFaces, &face);
		return false;
	}
	const u32 base = number * len(block->index);
	struct NativeLevelCommand *cmd = packet;
	cmd->code = (count == 4 ? NATIVE_LEVEL_QUAD : NATIVE_LEVEL_TRI) | (code & NATIVE_LEVEL_BLEND);
	cmd->base[0] = (u8)base;
	cmd->base[1] = (u8)(base >> 8);
	cmd->base[2] = (u8)(base >> 16);
	for (int i = 0; i < count; i++)
	{
		cmd->corners[i] = (u8)(face.slot[i] - base);
	}
	nativeLevelFaces.matched++;
	return true;
}

#endif
