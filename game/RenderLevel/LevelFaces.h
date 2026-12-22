#ifndef CTR_LEVEL_FACES_H
#define CTR_LEVEL_FACES_H

#include "LevelMesh.h"
#include "LevelPositions.h"
#include <platform/graphics/native_level_faces.h>
#include <platform/graphics/native_projected_quad.h>
#include <platform/native_projection.h>

static struct LevelMesh residentMesh;
static struct LevVertex *residentVertices;
static const struct mesh_info *drawingMesh;

static inline void LevelFaces_SelectView(unsigned index)
{
	if (drawingMesh)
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
	if (tiled || !drawingMesh || !LevelFaces_StaticBlock(block, &number))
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

CTR_STATIC_ASSERT(LEVEL_TILE_POINTS <= NATIVE_LEVEL_CORNER_MASK + 1);

// Hub tunnels layer both one-sided masonry and double-sided backdrops.
// Only bias a whole block when all four faces agree on the direction.
static inline void LevelFaces_ApplyPriority(struct NativeLevelCommand *cmd, const struct QuadBlock *block)
{
	int order = (s8)block->draw_order_low;
	// Coplanar overlays can specify foreground priority only on the detailed faces.
	if (!order && (s8)block->draw_order_high < 0)
	{
		order = (s8)block->draw_order_high;
	}
	int bias = -order;
	if (order > 0 && ((block->draw_order_low & QUADBLOCK_DRAW_ORDER_LOW_DOUBLE_SIDED) || (GAME_TRACKER->gameMode1 & ADVENTURE_ARENA)))
	{
		// Adjacent faces of a backdrop can have different positive orders.
		bias = order;
		for (int face = 0; face < 4; face++)
		{
			const int value = (s8)(block->draw_order_high >> (8 * face));
			if (value <= 0)
			{
				return;
			}
			if (value < bias)
			{
				bias = value;
			}
		}
		cmd->corners[0] |= NATIVE_LEVEL_BACKGROUND;
	}
	else if (order > 0 && drawingMesh)
	{
		size_t number;
		if (!LevelFaces_Block(block, &number) || !residentMesh.surfaces[number].behindOverlay)
		{
			return;
		}
		// Use the smallest separation for coplanar overlays.
		bias = 1;
		cmd->corners[0] |= NATIVE_LEVEL_BACKGROUND;
	}
	else if (order >= 0 || block->draw_order_high != (u8)order * 0x01010101u)
	{
		return;
	}
	const int maximum = UINT8_MAX >> NATIVE_LEVEL_PRIORITY_SHIFT;
	cmd->corners[1] |= (bias > maximum ? maximum : bias) << NATIVE_LEVEL_PRIORITY_SHIFT;
}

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
	if (!LevelFaces_Block(block, &number))
	{
		return false;
	}
	// Animated surfaces must use this view's positions and faded colors.
	bool generated = subdivided || residentMesh.animated[number];
	if (!generated && number >= NATIVE_LEVEL_BASE_LIMIT / len(block->index))
	{
		return false;
	}
	u32 slots[4];
	for (int i = 0; i < count; i++)
	{
		// MakeVertexQuad swaps the last two corners before triangulation.
		static const int quadOrder[] = {0, 1, 3, 2};
		int corner = indices[count == 4 ? quadOrder[i] : i];
		if ((unsigned)corner >= len(block->index) || !projected[corner].depth)
		{
			return false;
		}
		slots[i] = corner;
		if (generated)
		{
			continue;
		}
		const struct LevVertex *vertex = &residentVertices[residentMesh.indices[number][corner]];
		if (memcmp(&vertex->pos, projected[corner].pos, sizeof(vertex->pos)) ||
		    memcmp(vertex->color_hi, projected[corner].color_hi, sizeof(nativeLevelFaces.points->rgb)))
		{
			generated = true;
		}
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
		if (!LevelFaces_RecordGrid(cmd, projected, slots, count, code))
		{
			return false;
		}
	}
	else
	{
		for (int i = 0; i < count; i++)
		{
			cmd->corners[i] = (u8)slots[i];
		}
		LevelFaces_SetCommand(cmd, number * len(block->index), count, code);
	}
	LevelFaces_ApplyPriority(cmd, block);
#if defined(CTR_DIAGNOSTICS)
	nativeLevelFaces.matched++;
#endif
	return true;
}

// Culling must use the same subpixel corners as rasterization. Subdivision
// reuses scratch slots, so carry the projection alongside each packed corner.
static NativeProjectionVertex levelScreen[CTR_SCRATCHPAD_SIZE / sizeof(u32)];

static NativeProjectionVertex *LevelScreen_Slot(const void *xy)
{
	const uintptr_t offset = (uintptr_t)xy - (uintptr_t)CTR_SCRATCHPAD_BASE;
	return offset < CTR_SCRATCHPAD_SIZE ? &levelScreen[offset / sizeof(u32)] : NULL;
}

static NativeProjectionVertex LevelScreen_Read(const s16 *xy)
{
	const NativeProjectionVertex *point = LevelScreen_Slot(xy);
	const u32 packed = CTR_PackS16Pair(xy[0], xy[1]);
	return point && point->value == packed ? *point : (NativeProjectionVertex){xy[0], xy[1], 0, packed};
}

// Clipping supplies newly projected points in face order. Direct faces already
// have projected corners in the indexed scratch grid.
static inline unsigned LevelFaces_PrepareProjected(struct PrimMem *primMem, const struct DrawLevelOvr1PScratchVertex *emit,
                                                    const int *indices, const struct NativeQuadPoint *points,
                                                    int count, u32 code, u32 uv0, u32 uv1)
{
	struct NativeClippedFace *cmd = primMem->cursor;
	if ((u8 *)(cmd + 1) > (u8 *)primMem->end)
	{
		return 0;
	}
	*cmd = (struct NativeClippedFace){.geometry = {
	    .code = NATIVE_CLIPPED_FACE | (code & NATIVE_QUAD_BLEND) | (count == 3 ? NATIVE_CLIPPED_TRIANGLE : 0),
	    .page = uv1 >> 16, .clut = uv0 >> 16,
	}};
	for (int i = 0; i < count; i++)
	{
		const int corner = count == 4 && i >= 2 ? 5 - i : i;
		const struct DrawLevelOvr1PScratchVertex *vertex = &emit[indices ? indices[corner] : corner];
		if (points)
		{
			cmd->geometry.points[i] = points[corner];
		}
		else
		{
			const NativeProjectionVertex v = LevelScreen_Read(vertex->posScreen);
			cmd->geometry.points[i] = (struct NativeQuadPoint){v.x, v.y, v.w};
		}
		cmd->geometry.uv[i][0] = (u8)vertex->flags;
		cmd->geometry.uv[i][1] = (u8)(vertex->flags >> 8);
		memcpy(i ? cmd->colors[i - 1] : cmd->geometry.rgb, vertex->color_hi, 3);
	}
	return NATIVE_CLIPPED_WORDS;
}

static inline unsigned LevelFaces_PrepareDirect(struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *grid, const int *indices,
                                                 int count, u32 code, u32 uv0, u32 uv1, u32 uv2, bool subdivided)
{
	struct NativeLevelCommand *cmd = primMem->cursor;
	if ((u8 *)(cmd + 1) > (u8 *)primMem->end)
	{
		return 0;
	}
	if (!LevelFaces_Record(cmd, block, grid, indices, count, code, subdivided))
	{
		return LevelFaces_PrepareProjected(primMem, grid, indices, NULL, count, code, uv0, uv1);
	}
	cmd->uv[0] = uv0;
	cmd->uv[1] = uv1;
	cmd->uv[2] = uv2;
	return NATIVE_LEVEL_WORDS;
}

#endif
