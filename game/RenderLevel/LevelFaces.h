#ifndef CTR_LEVEL_FACES_H
#define CTR_LEVEL_FACES_H

#include "LevelMesh.h"
#include <platform/native_pgxp.h>
#include <platform/graphics/native_level_faces.h>

static struct LevelMesh residentMesh;
static struct LevVertex *residentVertices;
static const struct mesh_info *drawingMesh;

static inline bool LevelFaces_StaticBlock(const struct QuadBlock *block, size_t *index)
{
	uintptr_t offset = (uintptr_t)block - (uintptr_t)drawingMesh->ptrQuadBlockArray;
	size_t number = offset / sizeof(*block);
	if (offset % sizeof(*block) || number >= (size_t)drawingMesh->numQuadBlock || residentMesh.animated[number])
	{
		return false;
	}
	*index = number;
	return true;
}

// Perspective interpolation on the GPU needs no affine subdivision. Keep
// clipping across the eye plane and tiled high-resolution materials separate.
static inline bool LevelFaces_CanDrawUnsplit(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *grid,
                                              const int *indices, bool tiled)
{
	size_t number;
	if (tiled || !drawingMesh || !nativeLevelFaces.direct || !LevelFaces_StaticBlock(block, &number))
	{
		return false;
	}
	for (int i = 0; i < 4; i++)
	{
		if (!grid[indices[i]].depth)
		{
			return false;
		}
	}
	return true;
}

enum
{
	LEVEL_TILE_SIDE = 4,
	LEVEL_TILE_STRIDE = LEVEL_TILE_SIDE + 1,
	LEVEL_TILE_POINTS = LEVEL_TILE_STRIDE * LEVEL_TILE_STRIDE,
};

static inline void LevelFaces_Average(struct NativeLevelPoint *out, const struct NativeLevelPoint *a, const struct NativeLevelPoint *b)
{
	for (int axis = 0; axis < 3; axis++)
	{
		out->pos[axis] = (a->pos[axis] + b->pos[axis]) * 0.5f;
		out->rgb[axis] = (a->rgb[axis] + b->rgb[axis]) >> 1;
	}
}

// A full material uses sixteen layouts on one shared 5x5 lattice. Fill each
// edge once, preserving the two center rules and integer color rounding.
static inline void LevelFaces_BuildTiles(struct NativeLevelPoint *points, const struct DrawLevelOvr1PScratchVertex *grid,
                                         const int *indices, bool wide)
{
	for (int i = 0; i < 4; i++)
	{
		const struct DrawLevelOvr1PScratchVertex *v = &grid[indices[i]];
		struct NativeLevelPoint *p = points + LEVEL_TILE_SIDE * ((i & 1) + (i >> 1) * LEVEL_TILE_STRIDE);
		NativePgxp_GetPosition(v->pos, v->pos, p->pos);
		memcpy(p->rgb, v->color_hi, sizeof(p->rgb));
	}
	for (int step = LEVEL_TILE_SIDE / 2; step; step /= 2)
	{
		const int row = step * LEVEL_TILE_STRIDE;
		for (int y = 0; y <= LEVEL_TILE_SIDE; y += 2 * step)
		{
			for (int x = step; x < LEVEL_TILE_SIDE; x += 2 * step)
			{
				struct NativeLevelPoint *p = points + y * LEVEL_TILE_STRIDE + x;
				LevelFaces_Average(p, p - step, p + step);
			}
		}
		for (int y = step; y < LEVEL_TILE_SIDE; y += 2 * step)
		{
			for (int x = 0; x <= LEVEL_TILE_SIDE; x += step)
			{
				struct NativeLevelPoint *p = points + y * LEVEL_TILE_STRIDE + x;
				const int delta = !wide && (x & step) ? row - step : row;
				LevelFaces_Average(p, p - delta, p + delta);
			}
		}
	}
}

static inline void LevelFaces_SetCommand(struct NativeLevelCommand *cmd, u32 base, int count, u32 code)
{
	cmd->code = (count == 4 ? NATIVE_LEVEL_QUAD : NATIVE_LEVEL_TRI) | (code & NATIVE_LEVEL_BLEND);
	cmd->base[0] = (u8)base;
	cmd->base[1] = (u8)(base >> 8);
	cmd->base[2] = (u8)(base >> 16);
}

// Only adjacent faces of the same subdivision share scratch vertices. A new
// frame can reuse the same address with different fractional positions.
static struct
{
	const struct DrawLevelOvr1PScratchVertex *grid;
	u32 base;
	u8 slots[len(((struct QuadBlock *)0)->index)];
} subdivision;

static inline bool LevelFaces_RecordGrid(struct NativeLevelCommand *cmd, const struct DrawLevelOvr1PScratchVertex *grid,
                                         const u32 *corners, int count, u32 code)
{
	if (subdivision.grid != grid)
	{
		subdivision.grid = grid;
		subdivision.base = nativeLevelFaces.pointCount;
		memset(subdivision.slots, 0, sizeof(subdivision.slots));
	}
	u8 offsets[4];
	for (int i = 0; i < count; i++)
	{
		const u32 corner = corners[i];
		u8 slot = subdivision.slots[corner];
		if (!slot)
		{
			struct NativeLevelPoint *point = NativeLevelFaces_AppendPoints(&nativeLevelFaces, 1);
			if (!point)
			{
				return false;
			}
			const struct DrawLevelOvr1PScratchVertex *v = &grid[corner];
			NativePgxp_GetPosition(v->pos, v->pos, point->pos);
			memcpy(point->rgb, v->color_hi, sizeof(point->rgb));
			slot = nativeLevelFaces.pointCount - subdivision.base;
			subdivision.slots[corner] = slot;
		}
		offsets[i] = slot - 1;
	}
	memcpy(cmd->corners, offsets, count);
	cmd->corners[0] |= NATIVE_LEVEL_GENERATED;
	LevelFaces_SetCommand(cmd, subdivision.base, count, code);
	nativeLevelFaces.generated++;
	return true;
}

static inline bool LevelFaces_Record(void *packet, const struct QuadBlock *block,
                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, u32 code, bool subdivided)
{
	if (!drawingMesh || (code & 1))
	{
		return false;
	}
	nativeLevelFaces.candidates++;
	size_t number;
	if (!LevelFaces_StaticBlock(block, &number))
	{
		return false;
	}
	const bool direct = nativeLevelFaces.direct;
	const bool generated = direct && subdivided;
	if (direct && !generated && number >= NATIVE_LEVEL_BASE_LIMIT / len(block->index))
	{
		return false;
	}
	struct NativeLevelFace face = {.packet = (uintptr_t)packet, .count = count};
	for (int i = 0; i < count; i++)
	{
		// MakeVertexQuad swaps the last two corners before triangulation.
		static const int quadOrder[] = {0, 1, 3, 2};
		int corner = indices[count == 4 ? quadOrder[i] : i];
		if ((unsigned)corner >= len(block->index) || (direct && !projected[corner].depth))
		{
			return false;
		}
		face.slot[i] = corner;
		if (generated)
		{
			continue;
		}
		const struct LevVertex *vertex = &residentVertices[residentMesh.indices[number][corner]];
		if (memcmp(&vertex->pos, projected[corner].pos, sizeof(vertex->pos)) ||
		    memcmp(vertex->color_hi, projected[corner].color_hi, sizeof(face.rgb[i])))
		{
			return false;
		}
		if (!direct)
		{
			face.slot[i] += number * len(block->index);
			memcpy(face.rgb[i], vertex->color_hi, sizeof(face.rgb[i]));
		}
	}
	if (!direct)
	{
		NativeLevelFaces_Add(&nativeLevelFaces, &face);
		return false;
	}
	struct NativeLevelCommand *cmd = packet;
	if (generated)
	{
		if (!LevelFaces_RecordGrid(cmd, projected, face.slot, count, code))
		{
			return false;
		}
	}
	else
	{
		for (int i = 0; i < count; i++)
		{
			cmd->corners[i] = (u8)face.slot[i];
		}
		LevelFaces_SetCommand(cmd, number * len(block->index), count, code);
	}
	nativeLevelFaces.matched++;
	return true;
}

#endif
