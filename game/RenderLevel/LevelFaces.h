#ifndef CTR_LEVEL_FACES_H
#define CTR_LEVEL_FACES_H

#include "LevelMesh.h"
#include "LevelPositions.h"
#include <platform/graphics/native_level_faces.h>

static struct LevelMesh residentMesh;
static struct LevVertex *residentVertices;
static const struct mesh_info *drawingMesh;

static inline void LevelFaces_SelectView(unsigned index)
{
	if (drawingMesh && nativeLevelFaces.direct)
	{
		nativeLevelFaces.currentView = index;
		LevelSurface_Begin(&residentMesh.surfaceView, nativeLevelFaces.viewRows[index], nativeLevelFaces.lens[index]);
	}
}

static inline bool LevelFaces_Block(const struct QuadBlock *block, size_t *index)
{
	uintptr_t offset = (uintptr_t)block - (uintptr_t)drawingMesh->ptrQuadBlockArray;
	size_t number = offset / sizeof(*block);
	if (offset % sizeof(*block) || number >= (size_t)drawingMesh->numQuadBlock)
	{
		return false;
	}
	*index = number;
	return true;
}

static inline bool LevelFaces_StaticBlock(const struct QuadBlock *block, size_t *index)
{
	return LevelFaces_Block(block, index) && !residentMesh.animated[*index];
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
		LevelPositions_Get(v->pos, v->pos, p->pos);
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
	cmd->code = (count == 4 ? NATIVE_LEVEL_QUAD : NATIVE_LEVEL_TRI) | (code & NATIVE_LEVEL_BLEND) |
	            NativeLevel_ViewBits(nativeLevelFaces.currentView);
	cmd->base[0] = (u8)base;
	cmd->base[1] = (u8)(base >> 8);
	cmd->base[2] = (u8)(base >> 16);
}

// A sampled view can outlive its temporary mesh. Store the nine points once
// in the command stream owned by this view, shared by all four faces.
static inline struct NativeLevelPoint *LevelFaces_GridPoints(const struct LevVertex *vertices, const u16 *indices)
{
	const size_t count = len(((struct QuadBlock *)0)->index);
	struct NativeLevelPoint *points = NativeLevelFaces_AppendPoints(&nativeLevelFaces, count);
	if (!points)
	{
		return NULL;
	}
	for (size_t i = 0; i < count; i++)
	{
		const struct LevVertex *v = &vertices[indices[i]];
		points[i].pos[0] = v->pos.x;
		points[i].pos[1] = v->pos.y;
		points[i].pos[2] = v->pos.z;
		memcpy(points[i].rgb, v->color_hi, sizeof(points[i].rgb));
	}
	return points;
}

// The eight full-face selectors preserve the shared diagonal. Reordering
// endpoints can exchange the two visible triangles. UV reflection is separate.
static inline void LevelFaces_OrientGrid(u32 word, const int *corners, int ordered[4], bool *first, bool *second)
{
	for (int i = 0; i < 4; i++)
	{
		const u32 shift = (word >> (8 * (3 - i))) & 0x1f;
		ordered[i] = corners[3 - shift / 8];
	}
	if (ordered[0] == corners[3])
	{
		bool swap = *first;
		*first = *second;
		*second = swap;
	}
}

static inline void LevelFaces_GridCommand(struct NativeLevelCommand *cmd, u32 base, const int corners[4],
                                          const struct TextureLayout *texture, bool first, bool second, bool mirror, u32 code)
{
	memcpy(cmd->uv, texture, sizeof(cmd->uv));
	if (mirror)
	{
		const u16 uv0 = (u16)cmd->uv[0];
		cmd->uv[0] = (cmd->uv[0] & 0xffff0000) | (u16)cmd->uv[1];
		cmd->uv[1] = (cmd->uv[1] & 0xffff0000) | uv0;
		cmd->uv[2] = (cmd->uv[2] << 16) | (cmd->uv[2] >> 16);
	}
	LevelFaces_SetCommand(cmd, base, first && second ? 4 : 3, code);
	cmd->corners[0] = corners[first ? 0 : 1];
	cmd->corners[1] = corners[first ? 1 : 3];
	cmd->corners[2] = corners[first && second ? 3 : 2];
	cmd->corners[3] = corners[2];
	if (!first)
	{
		cmd->uv[0] = (cmd->uv[0] & 0xffff0000) | (u16)cmd->uv[1];
		cmd->uv[1] = (cmd->uv[1] & 0xffff0000) | (cmd->uv[2] >> 16);
	}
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
			LevelPositions_Get(v->pos, v->pos, point->pos);
			memcpy(point->rgb, v->color_hi, sizeof(point->rgb));
			slot = nativeLevelFaces.pointCount - subdivision.base;
			subdivision.slots[corner] = slot;
		}
		offsets[i] = slot - 1;
	}
	memcpy(cmd->corners, offsets, count);
	cmd->corners[0] |= NATIVE_LEVEL_GENERATED;
	LevelFaces_SetCommand(cmd, subdivision.base, count, code);
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.generated++;
#endif
	return true;
}

static inline bool LevelFaces_Record(void *packet, const struct QuadBlock *block,
                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, u32 code, bool subdivided)
{
	if (!drawingMesh || (code & 1))
	{
		return false;
	}
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.candidates++;
#endif
	size_t number;
	const bool direct = nativeLevelFaces.direct;
	if (!LevelFaces_Block(block, &number) || (!direct && residentMesh.animated[number]))
	{
		return false;
	}
	// Animated surfaces must use this view's positions and faded colors.
	bool generated = direct && (subdivided || residentMesh.animated[number]);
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
			if (!direct)
			{
				return false;
			}
			generated = true;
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
		// The top-level scratch address is reused across blocks. Only subdivision
		// grids have a lifetime that allows sharing points between faces.
		if (!subdivided)
		{
			subdivision.grid = NULL;
		}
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
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.matched++;
#endif
	return true;
}

#endif
