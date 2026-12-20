#include <common.h>
#include "226_midpoint.h"
#include "../CameraView.h"
#include "../RenderLevel/ProjectedQuad.h"
#include <platform/native_bench.h>
#include "../RenderLevel/RenderLevelLod.h"
#include "../RenderLevel/LevelSectors.h"

struct DrawLevelOvr1PFaceSelector
{
	u32 selector;
	u8 drawOrderShift;
};

struct DrawLevelOvr1PNearSubdivisionCase
{
	u32 listHandlerAddress;
	u32 renderedHandlerAddress;
	u8 subIndices[2][4];
	u32 directMasks[2];
	u32 slotWords[2];
};

enum DrawLevelOvr1PLod
{
	DRAW_LEVEL_OVR1P_LOD_HIGH,
	DRAW_LEVEL_OVR1P_LOD_LOW,
};

enum DrawLevelOvr1PGteFlag
{
	DRAW_LEVEL_OVR1P_GTE_RTPT_OVERFLOW = 0x20000,
};

enum DrawLevelOvr1PDepth
{
	DRAW_LEVEL_OVR1P_MAX_OT_INDEX = 1020,
	DRAW_LEVEL_OVR1P_RECURSION_FRAME_SIZE = 0xb8,
	DRAW_LEVEL_OVR1P_MAX_NEAR_SUBDIV_DEPTH = 2,
	DRAW_LEVEL_OVR1P_CLIP_RECORD_PRIM_RESERVE = 0xd68,
	DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X1 = 0x1040,
	DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X2 = 0x1380,
	DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT = 0x1a00,
	DRAW_LEVEL_OVR1P_BUCKET_RESERVE_FULL_DYNAMIC = 0x2700,
};

enum DrawLevelOvr1PDirectMask
{
	DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY = 0x4,
	DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY = 0x8,
	DRAW_LEVEL_OVR1P_DIRECT_QUAD = 0xc,
};

enum DrawLevelOvr1PClipBytes
{
	DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST = 0,
	DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED = 1,
};

enum DrawLevelOvr1PPrimCode
{
	DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO = -1,
};

enum DrawLevelOvr1PProjectedSource
{
	DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS,
	DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS,
};

enum DrawLevelOvr1PGridSlotMode
{
	DRAW_LEVEL_OVR1P_GRID_SLOT_NONE,
	DRAW_LEVEL_OVR1P_GRID_SLOT_FACE,
	DRAW_LEVEL_OVR1P_GRID_SLOT_WORD,
};

#define DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE UINT32_C(0xffffffff)
static int sDrawLevelOvr1P_FullDynamicInheritedOtIndex;
static struct QuadBlock **sDrawLevelOvr1P_RenderedOverflowBase;
static u8 *sDrawLevelOvr1P_ClipRecordStart;
static u32 sDrawLevelOvr1P_PrimReserveBias;
static u32 sDrawLevelOvr1P_MosaicReloadSpanOverride;
static int sDrawLevelOvr1P_ListHandlersSeedRenderedCursor;

static u32 DrawLevelOvr1P_ReadPackedWord(const void *src)
{
	const u8 *bytes = (const u8 *)src;

	return (u32)bytes[0] | ((u32)bytes[1] << 8) | ((u32)bytes[2] << 16) | ((u32)bytes[3] << 24);
}

static u16 DrawLevelOvr1P_ReadPackedHalf(const void *src)
{
	const u8 *bytes = (const u8 *)src;

	return (u16)((u16)bytes[0] | ((u16)bytes[1] << 8));
}

static void DrawLevelOvr1P_WritePackedWord(void *dst, u32 value)
{
	u8 *bytes = (u8 *)dst;

	bytes[0] = (u8)value;
	bytes[1] = (u8)(value >> 8);
	bytes[2] = (u8)(value >> 16);
	bytes[3] = (u8)(value >> 24);
}

static void DrawLevelOvr1P_WritePackedHalf(void *dst, u16 value)
{
	u8 *bytes = (u8 *)dst;

	bytes[0] = (u8)value;
	bytes[1] = (u8)(value >> 8);
}

struct DrawLevelOvr1PFullDynamicRecursiveGate
{
	u32 directMask;
	int forceDirect;
};

static const int sDrawLevelOvr1PHighLodIndices[16] = {
    5, 0, 6, 4, 6, 4, 7, 1, 2, 5, 8, 6, 8, 6, 3, 7,
};

static const int sDrawLevelOvr1PLowLodIndices[4] = {
    2,
    0,
    3,
    1,
};

static const int sDrawLevelOvr1PFullDynamicLowIndices[4] = {
    0,
    1,
    2,
    3,
};

static const int sDrawLevelOvr1PGridExtraFaceIndices[4][4] = {
    {5, 0, 6, 1},
    {1, 3, 6, 8},
    {2, 0, 6, 4},
    {2, 6, 3, 7},
};

static const int sDrawLevelOvr1PGridMixedFaceIndices[4][4] = {
    {4, 1, 6, 3},
    {5, 6, 2, 3},
    {0, 1, 6, 7},
    {0, 6, 2, 8},
};

static const struct DrawLevelOvr1PFaceSelector sDrawLevelOvr1P4x1FaceSelectors[4] = {
    {0x00506478, 8},
    {0x5014788c, 13},
    {0x647828a0, 18},
    {0x788ca03c, 23},
};

// NOTE(aalhendi): Deepest generic-grid helpers at 0x800a535c..0x800a557c /
// 0x800a6260..0x800a6480 fall through to a 3x3 topology, not the 4x1 compact
// topology above. The bottom/right cases use projected record 8.
static const struct DrawLevelOvr1PNearSubdivisionCase sDrawLevelOvr1PDeepestGridSubdivisionCases[3] = {
    {0,
     0,
     {{0, 4, 2, 3}, {1, 3, 4, 2}},
     {DRAW_LEVEL_OVR1P_DIRECT_QUAD, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY},
     {DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE, DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE}},
    {0,
     0,
     {{1, 8, 0, 2}, {0, 1, 8, 3}},
     {DRAW_LEVEL_OVR1P_DIRECT_QUAD, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY},
     {DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE, DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE}},
    {0, 0, {{0, 4, 2, 8}, {4, 1, 8, 3}}, {DRAW_LEVEL_OVR1P_DIRECT_QUAD, DRAW_LEVEL_OVR1P_DIRECT_QUAD}, {0x0, 0xc}},
};

// NOTE(aalhendi): Retail overlay 226 dispatches the render-list offsets from
// FULL_DYNAMIC_LIST down to 4X4_RENDERED through tables at 0x800ab40c/0x800ab438.
static const struct DrawLevelOvr1PBucket sDrawLevelOvr1PBuckets[] = {
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X4_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_4X4_RENDERED,
     DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X4_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_4X4_LIST, DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_DYNAMIC_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED,
     DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_DYNAMIC_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_LIST, DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X2_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED,
     DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X2_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST, DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X1_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED,
     DRAW_LEVEL_OVR1P_LOD_LOW},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X1_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST, DRAW_LEVEL_OVR1P_LOD_LOW},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_WATER_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED, DRAW_LEVEL_OVR1P_BUCKET_WATER_RENDERED,
     DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_WATER_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_WATER_LIST, DRAW_LEVEL_OVR1P_LOD_HIGH},
    {DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_FULL_DYNAMIC_LIST, DRAW_LEVEL_OVR1P_BUCKET_BSP_LIST, DRAW_LEVEL_OVR1P_BUCKET_FULL_DYNAMIC_LIST,
     DRAW_LEVEL_OVR1P_LOD_LOW},
};

CTR_STATIC_ASSERT(sizeof(sDrawLevelOvr1PBuckets) / sizeof(sDrawLevelOvr1PBuckets[0]) == OVR226_BUCKET_COUNT);
CTR_STATIC_ASSERT(sizeof(struct OverlayRDATA_226) == 0x564);
CTR_STATIC_ASSERT(sizeof(struct DrawLevelOvrBucketSetupRecord) == 0x64);
CTR_STATIC_ASSERT(sizeof(((struct OverlayRDATA_226 *)0)->scratchInitTable) == 0x60);
CTR_STATIC_ASSERT(sizeof(((struct OverlayRDATA_226 *)0)->clipRecordJumpTable) == 0x60);

static void DrawLevelOvr1P_SetGridFaceSlot(const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex);
static int DrawLevelOvr1P_IsDeepestSubdivisionFrame(const struct DrawLevelOvr1PScratchVertex *projected);
static void Ovr226_800a0d34_SetEntryGteAndCameraScratch(struct PushBuffer *pb);

static struct DrawLevelOvr1PStableScratch *DrawLevelOvr1P_Scratch(void)
{
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PStableScratch, 0);
}

static struct MainRenderLevelGeometryScratch *DrawLevelOvr1P_RenderScratch(void)
{
	return &DrawLevelOvr1P_Scratch()->entry.render;
}

static u32 *DrawLevelOvr1P_TerminalReturnPcScratch(void)
{
	return CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_TERMINAL_RETURN_PC_OFFSET);
}

static struct DrawLevelOvr1PScratchVertex *DrawLevelOvr1P_TerminalClipVertex(int index)
{
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex,
	                          DRAW_LEVEL_OVR1P_TERMINAL_CLIP_VERTEX_OFFSET + (index * (int)sizeof(struct DrawLevelOvr1PScratchVertex)));
}

static void DrawLevelOvr1P_SetActiveDrawOrderLow(const struct QuadBlock *block)
{
	DrawLevelOvr1P_Scratch()->drawOrderOrHeader = block->draw_order_low;
}

static u32 DrawLevelOvr1P_GetActiveDrawOrderLow(void)
{
	return DrawLevelOvr1P_Scratch()->drawOrderOrHeader;
}

static void DrawLevelOvr1P_CopyScratchWords(const u32 *source, const struct DrawLevelOvrBucketSetupCopy *copy)
{
	u32 *scratch = CTR_SCRATCHPAD_PTR(u32, copy->scratchOffset);

	for (u32 scratchWordIndex = 0; scratchWordIndex <= copy->lastWordIndex; scratchWordIndex++)
	{
		scratch[scratchWordIndex] = source[scratchWordIndex];
	}
}

static void Ovr226_800ab3dc_CopyClipRecordJumpTable(void)
{
	u32 *clipRecordJumpTable = CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_GT3_CLIP_RECORD_JUMP_TABLE_OFFSET);

	for (s32 jumpWordIndex = 0; jumpWordIndex < OVR226_CLIP_RECORD_JUMP_WORD_COUNT; jumpWordIndex++)
	{
		clipRecordJumpTable[jumpWordIndex] = R226.clipRecordJumpTable[jumpWordIndex];
	}
}

static int Ovr226_800ab3d4_EmptyGT4ClipRecordLabel(void)
{
	return 1;
}

static const struct DrawLevelOvrBucketSetupRecord *DrawLevelOvr1P_FindBucketSetupRecord(u32 setupAddress)
{
	for (s32 bucketIndex = 0; bucketIndex < OVR226_BUCKET_COUNT; bucketIndex++)
	{
		u32 recordAddress = OVR226_RDATA_BUCKET_SETUP_BASE + (u32)(bucketIndex * sizeof(R226.bucketSetups[0]));

		if (recordAddress == setupAddress)
		{
			return &R226.bucketSetups[bucketIndex];
		}
	}

	return NULL;
}

static void Ovr226_800a0ddc_CopyScratchInitTable(void)
{
	u32 *scratch = CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_SCRATCH_INIT_TABLE_OFFSET);

	for (s32 scratchWordIndex = 0; scratchWordIndex < OVR226_SCRATCH_INIT_WORD_COUNT; scratchWordIndex++)
	{
		scratch[scratchWordIndex] = R226.scratchInitTable[scratchWordIndex];
	}
}

static void Ovr226_800a0e44_ApplyBucketSetup(u32 setupAddress)
{
	const struct DrawLevelOvrBucketSetupRecord *setup = DrawLevelOvr1P_FindBucketSetupRecord(setupAddress);

	if (setup == NULL)
	{
		return;
	}

	DrawLevelOvr1P_CopyScratchWords(setup->copy0, &setup->copies[0]);
	DrawLevelOvr1P_CopyScratchWords(setup->copy1, &setup->copies[1]);
}

static u32 DrawLevelOvr1P_Select4x1ProjectedTableWord(const struct QuadBlock *block, const struct DrawLevelOvr1PFaceSelector *selector)
{
	(void)block;

	u32 tableIndex = (DrawLevelOvr1P_GetActiveDrawOrderLow() >> selector->drawOrderShift) & 0x1f;

	return *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_SCRATCH_INIT_TABLE_OFFSET + (int)(tableIndex * sizeof(u32)));
}

static u32 DrawLevelOvr1P_Select4x1ProjectedIndices(const struct QuadBlock *block, const struct DrawLevelOvr1PFaceSelector *selector, int *indices)
{
	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedTableWord(block, selector);

	DrawLevelOvr1P_Scratch()->selected4x1TableWord = tableWord;

	for (s32 vertexIndex = 0; vertexIndex < 4; vertexIndex++)
	{
		u32 tableShift = (tableWord >> ((3 - vertexIndex) * 8)) & 0x1f;
		u32 recordOffset = (selector->selector >> tableShift) & 0xff;

		indices[vertexIndex] = recordOffset / (int)sizeof(struct DrawLevelOvr1PScratchVertex);
	}

	return tableWord;
}

static u32 DrawLevelOvr1P_Select4x1ProjectedFace(const struct DrawLevelOvr1PScratchVertex *projected, const struct QuadBlock *block, int faceIndex,
                                                 int *indices)
{
	// NOTE(aalhendi): Retail selector helpers store the active face slot at
	// frame+0xb4 before decoding the 0xec table word.
	DrawLevelOvr1P_SetGridFaceSlot(projected, faceIndex);
	return DrawLevelOvr1P_Select4x1ProjectedIndices(block, &sDrawLevelOvr1P4x1FaceSelectors[faceIndex], indices);
}

static u32 DrawLevelOvr1P_GetGridFaceSlotWord(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return DrawLevelOvr1P_ReadPackedWord((const u8 *)projected + 0xb4);
}

static struct TextureLayout *DrawLevelOvr1P_ResolveTexturePointer(u32 texturePtr)
{
	if (texturePtr == 0)
	{
		return NULL;
	}

	if ((texturePtr & 1) != 0)
	{
		return *(struct TextureLayout **)(texturePtr - 1);
	}

	return (struct TextureLayout *)texturePtr;
}

static struct TextureLayout *DrawLevelOvr1P_ResolveMidTexture(const struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_ResolveTexturePointer((u32)block->ptr_texture_mid[faceIndex]);
}

static int DrawLevelOvr1P_IsPlausibleTextureLayout(const struct TextureLayout *texture)
{
	if (texture == NULL)
	{
		return 0;
	}

	return (texture->tpage & 0xfe00) == 0;
}

// NOTE(aalhendi): Native data-boundary shim. Retail ptrmap leaves PSX address
// words in level data; native level loads store host-rebased pointers instead.
static int DrawLevelOvr1P_MempackContains(const struct Mempack *pack, u32 ptr, u32 *span)
{
	u32 start = (u32)pack->start;
	if ((start == 0) || (pack->packSize <= 0))
	{
		return 0;
	}

	u32 end = start + (u32)pack->packSize;

	if ((end < start) || (ptr < start) || (ptr >= end))
	{
		return 0;
	}

	if (span != NULL)
	{
		*span = end - start;
	}

	return 1;
}

static const struct Mempack *DrawLevelOvr1P_FindMempackContaining(u32 ptr)
{
	const struct Mempack *bestPack = NULL;
	u32 bestSpan = UINTPTR_MAX;
	struct GameTracker *gGT = sdata->gGT;

	// PtrMempack can point at inactive mask/podium loads while level1 renders.
	if ((gGT == NULL) || ((gGT->gameMode2 & LEV_SWAP) == 0))
	{
		const struct Mempack *mainPack = &sdata->mempack[0];

		return DrawLevelOvr1P_MempackContains(mainPack, ptr, NULL) ? mainPack : NULL;
	}

	for (s32 packIndex = 0; packIndex < 4; packIndex++)
	{
		const struct Mempack *pack = &sdata->mempack[packIndex];
		u32 span;

		if (DrawLevelOvr1P_MempackContains(pack, ptr, &span))
		{
			if (span < bestSpan)
			{
				bestPack = pack;
				bestSpan = span;
			}
		}
	}

	return bestPack;
}

static int DrawLevelOvr1P_IsNativeLevelSpan(u32 ptr, u32 size)
{
	if (size == 0)
	{
		return 0;
	}

	const struct Mempack *pack = DrawLevelOvr1P_FindMempackContaining(ptr);
	if (pack == NULL)
	{
		return 0;
	}

	// FindMempackContaining already checked the start and ruled out pack overflow.
	return size <= (u32)pack->packSize - (ptr - (u32)pack->start);
}


static int DrawLevelOvr1P_IsNativeLevelTexturePointer(u32 value)
{
	// NOTE(aalhendi): Native classifies host-rebased level texture pointers at
	// the data boundary; renderer control flow still follows retail sign tests.
	u32 ptr = (u32)value;

	if (!DrawLevelOvr1P_IsNativeLevelSpan(ptr, sizeof(struct TextureLayout)))
	{
		return 0;
	}

	return DrawLevelOvr1P_IsPlausibleTextureLayout((const struct TextureLayout *)ptr);
}

static enum LevelRepeat DrawLevelOvr1P_SurfaceRepeat(const struct QuadBlock *block)
{
	if (LevelSurface_NeedsGrid(block))
	{
		return LEVEL_REPEAT_GRID;
	}
	const u32 low = (u32)block->ptr_texture_low;
	// Only unrotated full faces can share a pair of low rectangles.
	const u32 faceModes = 0x000fffff << 8;
	if ((low & 3) || (block->draw_order_low & faceModes) || !DrawLevelOvr1P_IsNativeLevelTexturePointer(low))
	{
		return LEVEL_REPEAT_NONE;
	}
	for (size_t i = 0; i < len(block->ptr_texture_mid); i++)
	{
		const u32 mid = (u32)block->ptr_texture_mid[i];
		if ((mid & 3) || !DrawLevelOvr1P_IsNativeLevelTexturePointer(mid))
		{
			return LEVEL_REPEAT_NONE;
		}
	}
	const enum LevelRepeat repeat = LevelSurface_Repeat(block);
	return repeat == LEVEL_REPEAT_NONE && LevelSurface_HasUvSeam(block) ? LEVEL_REPEAT_GRID : repeat;
}

static int DrawLevelOvr1P_TreatAsRetailNegativeTextureWord(u32 value)
{
	return (s32)value < 0 || DrawLevelOvr1P_IsNativeLevelTexturePointer(value);
}

static int DrawLevelOvr1P_IsRetailOtActiveSlotWord(u32 slotWord)
{
	return (slotWord & 3) == 0 && slotWord <= 0x3c;
}

static u32 DrawLevelOvr1P_GetProjectedOtSlotWord(const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex)
{
	u32 slotWord = projected != NULL ? DrawLevelOvr1P_GetGridFaceSlotWord(projected) : (u32)(faceIndex * 4);

	if (!DrawLevelOvr1P_IsRetailOtActiveSlotWord(slotWord))
	{
		return (u32)(faceIndex * 4);
	}

	return slotWord;
}

static int DrawLevelOvr1P_TryConvertNativeMempackPointerToPsxWord(u32 hostWord, u32 *psxWord)
{
	const u32 psxRamBase = 0x80000000u;
	u32 hostPtr = (u32)hostWord;
	const struct Mempack *pack = DrawLevelOvr1P_FindMempackContaining(hostPtr);
	const struct PlatformMempackArena *arena = Platform_GetMempackArena();
	if (pack == NULL || arena == NULL || arena->base == NULL || arena->backingSize <= 0)
	{
		return 0;
	}

	u32 hostBase = (u32)arena->base;
	u32 hostEnd = hostBase + (u32)arena->backingSize;
	if ((hostEnd < hostBase) || (hostPtr < hostBase) || (hostPtr >= hostEnd))
	{
		return 0;
	}

	// Preserve the PS1-shaped address bytes even when native allocations use
	// the arena extension above the original 2 MiB address space.
	*psxWord = psxRamBase + (u32)(hostPtr - hostBase);
	return 1;
}

static struct TextureLayout *DrawLevelOvr1P_ResolveTexturePointerChecked(u32 texturePtr, u32 layoutCount)
{
	struct TextureLayout *texture;

	if (texturePtr == 0)
	{
		return NULL;
	}

	if ((texturePtr & 1) != 0)
	{
		u32 activePtrSlot = texturePtr - 1;

		if (!DrawLevelOvr1P_IsNativeLevelSpan(activePtrSlot, sizeof(texture)))
		{
			return NULL;
		}

		texture = *(struct TextureLayout **)activePtrSlot;
	}
	else
	{
		texture = (struct TextureLayout *)texturePtr;
	}

	if (!DrawLevelOvr1P_IsNativeLevelSpan((u32)texture, layoutCount * sizeof(*texture)))
	{
		return NULL;
	}

	return DrawLevelOvr1P_IsPlausibleTextureLayout(texture) ? texture : NULL;
}

static s8 DrawLevelOvr1P_ReadRetailQuadBlockByte(const struct QuadBlock *block, u32 byteOffset)
{
	if (byteOffset >= 0x1c && byteOffset < 0x2c)
	{
		u32 pointerWordOffset = byteOffset & ~3u;
		u32 hostWord = DrawLevelOvr1P_ReadPackedWord((const u8 *)block + pointerWordOffset);
		u32 psxWord;

		// NOTE(aalhendi): Retail reads raw post-ptrmap PSX pointer bytes here;
		// native level pointer words are host-rebased, so reconstruct that byte.
		if (DrawLevelOvr1P_TryConvertNativeMempackPointerToPsxWord(hostWord, &psxWord))
		{
			return (s8)((psxWord >> ((byteOffset & 3u) * 8)) & 0xff);
		}
	}

	return *(const s8 *)((const u8 *)block + byteOffset);
}

static struct TextureLayout *DrawLevelOvr1P_ResolveProjectedMidTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected)
{
	if (projected == NULL)
	{
		return NULL;
	}

	u32 slotWord = DrawLevelOvr1P_GetGridFaceSlotWord(projected);
	if (!DrawLevelOvr1P_IsRetailOtActiveSlotWord(slotWord))
	{
		return NULL;
	}

	// NOTE(aalhendi): Retail selector bodies load raw `quad+0x1c+slot`.
	// Native validates the host-rebased word before following it.
	return DrawLevelOvr1P_ResolveTexturePointerChecked((u32) * (void *const *)((const u8 *)block + 0x1c + slotWord), 1);
}

static u32 DrawLevelOvr1P_MosaicWord(const struct TextureLayout *texture)
{
	return DrawLevelOvr1P_ReadPackedWord((const u8 *)texture + offsetof(struct IconGroup4, mosaic));
}

static struct TextureLayout *DrawLevelOvr1P_SelectMidLod(struct TextureLayout *texture, u32 maxDepth)
{
	const struct MainRenderLevelGeometryScratch *lod = DrawLevelOvr1P_RenderScratch();
	const u32 mosaicWord = DrawLevelOvr1P_MosaicWord(texture);
	DrawLevelOvr1P_Scratch()->mosaicTextureWord = mosaicWord;
	const bool inlineDetail = (s32)maxDepth < lod->topLevelNearDepthThreshold &&
	                          !DrawLevelOvr1P_TreatAsRetailNegativeTextureWord(mosaicWord);
	return texture + LevelSurface_MidLod(lod, (s32)maxDepth, inlineDetail);
}

static struct TextureLayout *DrawLevelOvr1P_GetProjectedMidTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                   int faceIndex, u32 maxDepth)
{
	struct TextureLayout *texture = DrawLevelOvr1P_ResolveProjectedMidTexture(block, projected);

	// NOTE(aalhendi): Retail 0x800a8504/0x800aa124 uses the active slot, not
	// the caller face index. Fall back only when the active slot itself is not
	// a retail slot, matching the caller's face-index fallback contract.
	if (texture == NULL && (projected == NULL || !DrawLevelOvr1P_IsRetailOtActiveSlotWord(DrawLevelOvr1P_GetGridFaceSlotWord(projected))))
	{
		texture = DrawLevelOvr1P_ResolveMidTexture(block, faceIndex);
	}

	if (texture == NULL)
	{
		return NULL;
	}

	return DrawLevelOvr1P_SelectMidLod(texture, maxDepth);
}

static u16 DrawLevelOvr1P_PackUv(u8 u, u8 v)
{
	return (u16)u | ((u16)v << 8);
}

static void DrawLevelOvr1P_WriteProjectedUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                            u32 tableWord)
{
	u16 uv[4];

	uv[0] = DrawLevelOvr1P_PackUv(texture->u0, texture->v0);
	uv[1] = DrawLevelOvr1P_PackUv(texture->u1, texture->v1);
	uv[2] = DrawLevelOvr1P_PackUv(texture->u2, texture->v2);
	uv[3] = DrawLevelOvr1P_PackUv(texture->u3, texture->v3);

	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv[0] | ((u32)texture->clut << 16);
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv[1] | ((u32)texture->tpage << 16);
	DrawLevelOvr1P_Scratch()->uv.savedUv0 = uv[0] | ((u32)texture->clut << 16);
	DrawLevelOvr1P_Scratch()->uv.savedUv1 = uv[1] | ((u32)texture->tpage << 16);

	// NOTE(aalhendi): Retail 4x1 handlers store selected UV halfwords at scratch-record offset 0x6 before primitive emission.
	if ((s32)(tableWord << 8) < 0)
	{
		projected[indices[0]].flags = uv[1];
		projected[indices[1]].flags = uv[0];
		projected[indices[2]].flags = uv[3];

		if ((s32)(tableWord << 24) >= 0)
		{
			projected[indices[3]].flags = uv[2];
		}
	}
	else
	{
		projected[indices[0]].flags = uv[0];
		projected[indices[1]].flags = uv[1];
		projected[indices[2]].flags = uv[2];

		if ((s32)(tableWord << 24) >= 0)
		{
			projected[indices[3]].flags = uv[3];
		}
	}
}

static void DrawLevelOvr1P_StoreProjectedDirectUvScratch(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	// NOTE(aalhendi): Retail terminal direct helpers update UV scratch before packet emission.
	DrawLevelOvr1P_Scratch()->uv.uv0.halves.low = (s16)projected[indices[0]].flags;
	DrawLevelOvr1P_Scratch()->uv.uv1.halves.low = (s16)projected[indices[1]].flags;
	DrawLevelOvr1P_Scratch()->uv.uv2.halves.low = (s16)projected[indices[2]].flags;

	if (count == 4)
	{
		DrawLevelOvr1P_Scratch()->uv.uv2.halves.high = (s16)projected[indices[3]].flags;
	}
}

static void DrawLevelOvr1P_RestoreProjectedUvScratch(void)
{
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = DrawLevelOvr1P_Scratch()->uv.savedUv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = DrawLevelOvr1P_Scratch()->uv.savedUv1;
}

static int DrawLevelOvr1P_GetDeepestMosaicReloadGate(u32 directHandlerAddress, u32 previousHandlerAddress, u32 *reloadSpan)
{
	u32 expectedHandlerAddress;

	switch (directHandlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_HELPER_DEFAULT;
		*reloadSpan = 0x30;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_HELPER_DEFAULT;
		*reloadSpan = 0x30;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_DEFAULT;
		*reloadSpan = 0x60;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_DEFAULT;
		*reloadSpan = 0x60;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_HELPER_DEFAULT;
		*reloadSpan = 0xc0;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_228:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_228;
		*reloadSpan = 0xc0;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_229:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_229;
		*reloadSpan = 0xc0;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_HELPER_DEFAULT;
		*reloadSpan = 0xc0;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_DEFAULT;
		*reloadSpan = 0xc0;
		break;

	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4:
		expectedHandlerAddress = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_DEFAULT;
		*reloadSpan = 0xc0;
		break;

	default:
		return 0;
	}

	if (previousHandlerAddress != expectedHandlerAddress)
	{
		return 0;
	}

	if (sDrawLevelOvr1P_MosaicReloadSpanOverride != 0)
	{
		*reloadSpan = sDrawLevelOvr1P_MosaicReloadSpanOverride;
	}

	return 1;
}

static void DrawLevelOvr1P_SetMosaicReloadSpanOverride(u32 reloadSpan)
{
	sDrawLevelOvr1P_MosaicReloadSpanOverride = reloadSpan;
}

static void DrawLevelOvr1P_PrepareDeepestMosaicUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 directHandlerAddress)
{
	u32 reloadSpan;

	if (projected != CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET))
	{
		return;
	}

	u32 mosaicBase = DrawLevelOvr1P_Scratch()->mosaicTextureWord;
	// NOTE(aalhendi): Retail uses scratch 0x84 directly. Native can inherit
	// host-rebased pointer words when a wide slot preserves texture state, so
	// only dereference values that are valid level texture data.
	if (mosaicBase == 0 || ((s32)mosaicBase < 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase)))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	// NOTE(aalhendi): Retail 0x800a8714/0x800aa334 restores saved UV scratch
	// for positive inline sentinels, but rebased native hi-texture pointers must
	// still follow PS1's negative-pointer reload path.
	if ((s32)mosaicBase > 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if (!DrawLevelOvr1P_GetDeepestMosaicReloadGate(directHandlerAddress, DrawLevelOvr1P_Scratch()->previousDirectHandlerAddress, &reloadSpan))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	u32 sourceOffset = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_INDEX_OFFSET) << 1;
	if ((s32)(DrawLevelOvr1P_Scratch()->selected4x1TableWord << 8) < 0)
	{
		sourceOffset += reloadSpan;
	}
	sourceOffset += *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_BIAS_OFFSET);

	const u8 *source = (const u8 *)(u32)(mosaicBase + sourceOffset);
	u32 uv0 = DrawLevelOvr1P_ReadPackedWord(source + 0);
	u32 uv1 = DrawLevelOvr1P_ReadPackedWord(source + 4);

	// NOTE(aalhendi): Retail deepest fallthrough rewrites selected scratch-record
	// UV halfwords before jumping through the direct table.
	struct DrawLevelOvr1PScratchVertex *mutableProjected = (struct DrawLevelOvr1PScratchVertex *)projected;
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv1;
	mutableProjected[indices[0]].flags = (u16)uv0;
	mutableProjected[indices[1]].flags = (u16)uv1;
	mutableProjected[indices[2]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 8);
	mutableProjected[indices[3]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 10);
}

static void DrawLevelOvr1P_SetGridFaceSlot(const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex)
{
	// NOTE(aalhendi): Retail 3x3 helper frames use frame+0xb4 for face slot*4.
	DrawLevelOvr1P_WritePackedWord((u8 *)projected + 0xb4, (u32)(faceIndex * 4));
}

static void DrawLevelOvr1P_SetGridFaceSlotWord(const struct DrawLevelOvr1PScratchVertex *projected, u32 slotWord)
{
	DrawLevelOvr1P_WritePackedWord((u8 *)projected + 0xb4, slotWord);
}

static u32 DrawLevelOvr1P_GetDefaultGridFaceSlotWord(u32 handlerAddress, int faceIndex)
{
	static const u32 sNormalSlotWords[] = {0x0, 0x4, 0x8, 0xc};
	static const u32 sWide2SlotWords[] = {0x0, 0xc, 0x18, 0x24};
	static const u32 sWide4SlotWords[] = {0x0, 0xc, 0x30, 0x3c};

	// NOTE(aalhendi): Retail default composite helpers stride frame+0xb4 by the
	// copied helper family's deepest UV reload span, not always by faceIndex*4.
	// The wide4 helpers intentionally use QuadBlock-relative slots 0/0xc/0x30/0x3c.
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_DEFAULT:
		return sWide2SlotWords[faceIndex];

	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_DEFAULT:
		return sWide4SlotWords[faceIndex];

	default:
		return sNormalSlotWords[faceIndex];
	}
}

static struct DrawLevelOvr1PScratchVertex *DrawLevelOvr1P_GetScratchVertices(void)
{
	// NOTE(aalhendi): Retail 4x1 handlers build 20-byte projected vertex records at scratch 0x1f8001b4.
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET);
}

static s32 DrawLevelOvr1P_GetDepthClipThreshold(void)
{
	return DrawLevelOvr1P_Scratch()->depthClipThreshold;
}

static u8 *DrawLevelOvr1P_GetClipRecordCursor(void)
{
	return (u8 *)(u32)DrawLevelOvr1P_Scratch()->entry.clip.clipCursorPtr32;
}

static void DrawLevelOvr1P_SetClipRecordCursor(u8 *cursor)
{
	DrawLevelOvr1P_Scratch()->entry.clip.clipCursorPtr32 = (u32)(u32)cursor;
}

static u8 *DrawLevelOvr1P_GetClipRecordStart(void)
{
	if (sDrawLevelOvr1P_ClipRecordStart != NULL)
	{
		return sDrawLevelOvr1P_ClipRecordStart;
	}

	return data.PtrClipBuffer[0];
}

static void DrawLevelOvr1P_SetClipRecordStart(u8 *start)
{
	sDrawLevelOvr1P_ClipRecordStart = start;
	if (levelPositions.stride)
	{
		LevelPositions_Select(start);
	}
}

static u8 *DrawLevelOvr1P_GetClipRecordEnd(void)
{
	u8 *start = DrawLevelOvr1P_GetClipRecordStart();
	struct GameTracker *gGT = sdata->gGT;

	if (start == NULL || gGT == NULL)
	{
		return start;
	}

	return start + ((u32)MainDB_GetClipSize(gGT->levelID, gGT->numPlyrCurrGame) << 2);
}

static u8 DrawLevelOvr1P_MipsSubuSignBit(u32 lhs, u32 rhs)
{
	return (u8)((lhs - rhs) >> 31);
}

static void DrawLevelOvr1P_CopyColorWord(u8 *dst, const u8 *src)
{
	DrawLevelOvr1P_WritePackedWord(dst, DrawLevelOvr1P_ReadPackedWord(src));
}

// PGXP CPU-side precision for the vertices retail builds itself: subdivision
// midpoints, LOD fades and near-plane clip vertices (see native_pgxp.h).

// Must run after the vector has been loaded into GTE V0, which drops V0's exact
// value on the way in.
static void DrawLevelOvr1P_LoadPreciseV0(const s16 *pos)
{
	float precise[3];

	if (NativeProjection_Enabled() && LevelPositions_Get(pos, pos, precise))
	{
		NativeProjection_SetInput(0, pos, precise);
	}
}

static void DrawLevelOvr1P_CopySourcePosFlags(struct DrawLevelOvr1PScratchVertex *projected, const struct LevVertex *vertex)
{
	CTR_COPY_VEC3(projected->pos, CTR_VECTOR_DATA(&vertex->pos));
	projected->flags = vertex->flags;
	if (NativeProjection_Enabled())
	{
		// The slot now holds a fresh retail vertex, not a subdivision result.
		LevelPositions_Clear(&projected->pos[0]);
	}
}

static void DrawLevelOvr1P_CopySourceVertex(struct DrawLevelOvr1PScratchVertex *projected, const struct LevVertex *vertex)
{
	DrawLevelOvr1P_CopySourcePosFlags(projected, vertex);
	DrawLevelOvr1P_CopyColorWord(projected->color_hi, vertex->color_hi);
}

// Culling must use the same subpixel corners as rasterization. Subdivision
// reuses scratch slots, so carry the projection alongside each packed corner.
static NativeProjectionVertex levelScreen[CTR_SCRATCHPAD_SIZE / sizeof(u32)];

static NativeProjectionVertex *LevelScreen_Slot(const void *xy)
{
	const uintptr_t offset = (uintptr_t)xy - (uintptr_t)CTR_SCRATCHPAD_BASE;
	return offset < CTR_SCRATCHPAD_SIZE ? &levelScreen[offset / sizeof(u32)] : NULL;
}

static u32 LevelScreen_Depth(int slot)
{
	return g_config.renderer == RENDERER_NATIVE ? levelProjection.corners[slot].depth : MFC2(17 + slot);
}

static void LevelScreen_Store(void *xy, int slot)
{
	if (g_config.renderer != RENDERER_NATIVE)
	{
		CTR_GteStoreSXYReg(xy, 12 + slot);
		return;
	}
	CTR_GteStoreU32(xy, levelProjection.corners[slot].screen.value);
	NativeProjectionVertex *point = LevelScreen_Slot(xy);
	if (point)
	{
		*point = levelProjection.corners[slot].screen;
	}
}

static void LevelScreen_Copy(void *dst, const void *src)
{
	NativeProjectionVertex *to = LevelScreen_Slot(dst);
	const NativeProjectionVertex *from = LevelScreen_Slot(src);
	if (to && from)
	{
		*to = *from;
	}
}

static NativeProjectionVertex LevelScreen_Read(const s16 *xy)
{
	const NativeProjectionVertex *point = LevelScreen_Slot(xy);
	const u32 packed = CTR_PackS16Pair(xy[0], xy[1]);
	return point && point->value == packed ? *point : (NativeProjectionVertex){xy[0], xy[1], 0, packed};
}

static void DrawLevelOvr1P_CopyProjectedScreenDepth(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *src)
{
	// Subdivision copies an already-projected vertex to a new scratch slot, so
	// the precise position has to follow it or the copy loses precision.
	CtrGpu_CopyPackedXY(&dst->posScreen[0], &src->posScreen[0],
	                   (u16)src->posScreen[0] | ((u32)(u16)src->posScreen[1] << 16));
	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelScreen_Copy(dst->posScreen, src->posScreen);
	}
	dst->depth = src->depth;
	dst->clipNear = src->clipNear;
	dst->clipHalfNear = src->clipHalfNear;
}

static void DrawLevelOvr1P_SetProjectedDepth(struct DrawLevelOvr1PScratchVertex *projected, u32 depth, int writeClipBytes)
{
	u32 threshold = (u32)DrawLevelOvr1P_GetDepthClipThreshold();

	projected->depth = (u16)depth;

	if (writeClipBytes)
	{
		// NOTE(aalhendi): Retail stores the `subu` sign-bit result as byte 0/1.
		projected->clipNear = DrawLevelOvr1P_MipsSubuSignBit(depth, threshold);
		projected->clipHalfNear = DrawLevelOvr1P_MipsSubuSignBit(depth << 1, threshold);
	}
	else
	{
		projected->clipNear = 0;
		projected->clipHalfNear = 0;
	}
}

static void DrawLevelOvr1P_StoreProjectedDepthWord(struct DrawLevelOvr1PScratchVertex *projected, u32 depth);

static void Ovr226_800a0f78_ProjectVertexTripleFullDepth(struct LevVertex *vertices, const struct QuadBlock *block,
                                                         struct DrawLevelOvr1PScratchVertex *projected, int index0, int index1, int index2)
{
	struct LevVertex *vertex0 = &vertices[block->index[index0]];
	struct LevVertex *vertex1 = &vertices[block->index[index1]];
	struct LevVertex *vertex2 = &vertices[block->index[index2]];
	u32 depth0;
	u32 depth1;
	u32 depth2;

	DrawLevelOvr1P_CopySourceVertex(&projected[index0], vertex0);
	DrawLevelOvr1P_CopySourceVertex(&projected[index1], vertex1);
	DrawLevelOvr1P_CopySourceVertex(&projected[index2], vertex2);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Vertex(0, block->index[index0], &vertex0->pos);
		LevelProjection_Vertex(1, block->index[index1], &vertex1->pos);
		LevelProjection_Vertex(2, block->index[index2], &vertex2->pos);
	}
	else
	{
		CTR_GteLoadSVec3V3(&vertex0->pos, &vertex1->pos, &vertex2->pos);
		NativeGte_ProjectLevelTriple(block->index[index0], block->index[index1], block->index[index2]);
	}
	LevelScreen_Store(&projected[index0].posScreen[0], 0);
	LevelScreen_Store(&projected[index1].posScreen[0], 1);
	LevelScreen_Store(&projected[index2].posScreen[0], 2);
	depth0 = LevelScreen_Depth(0);
	depth1 = LevelScreen_Depth(1);
	depth2 = LevelScreen_Depth(2);

	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index0], depth0);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index1], depth1);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index2], depth2);
}

static void Ovr226_800a1024_ProjectFullDynamicLowFourth(struct LevVertex *vertices, const struct QuadBlock *block,
                                                        struct DrawLevelOvr1PScratchVertex *projected)
{
	struct LevVertex *vertex = &vertices[block->index[3]];
	u32 depth;

	DrawLevelOvr1P_CopySourceVertex(&projected[3], vertex);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Vertex(2, block->index[3], &vertex->pos);
	}
	else
	{
		CTR_GteLoadSVec3V0(&vertex->pos);
		NativeGte_ProjectLevelVertex(block->index[3]);
	}
	LevelScreen_Store(&projected[3].posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[3], depth);
}

static void Ovr226_800a0f78_ProjectFullDynamicLowQuad(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
	Ovr226_800a0f78_ProjectVertexTripleFullDepth(vertices, block, projected, 0, 1, 2);
	Ovr226_800a1024_ProjectFullDynamicLowFourth(vertices, block, projected);
	DrawLevelOvr1P_SetActiveDrawOrderLow(block);
}

static void Ovr226_800a0d20_SeedEntryScratchPointers(struct DrawLevelOvr1PRenderList *renderList, struct PushBuffer *pb)
{
	DrawLevelOvr1P_Scratch()->entry.clip.clipCursorPtr32 = (u32)(u32)data.PtrClipBuffer[0];
	DrawLevelOvr1P_Scratch()->pushBufferPtr32[0] = (u32)(u32)pb;
	DrawLevelOvr1P_Scratch()->renderListPtr32 = (u32)(u32)renderList;
}

static void Ovr226_800a0dc4_ClearProjectedScratch(void)
{
	u32 *projectedScratch = CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET);

	// NOTE(aalhendi): Retail 0x800a0dc4 clears through scratch word 0x3d8.
	for (int offset = 0; offset < 0x228; offset += (int)sizeof(u32))
	{
		projectedScratch[offset / (int)sizeof(u32)] = 0;
	}
}

static void DrawLevelOvr1P_CopyProjectedSource(const struct LevVertex *vertex, struct DrawLevelOvr1PScratchVertex *projected,
                                               enum DrawLevelOvr1PProjectedSource source, int copyColorHi)
{
	switch (source)
	{
	case DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS:
		DrawLevelOvr1P_CopySourcePosFlags(projected, vertex);
		break;
	case DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS:
		CTR_COPY_VEC3(projected->pos, CTR_VECTOR_DATA(&vertex->pos));
		projected->flags = (u16)vertex->color_lo[0] | ((u16)vertex->color_lo[1] << 8);
		break;
	}

	if (copyColorHi)
	{
		DrawLevelOvr1P_CopyColorWord(projected->color_hi, vertex->color_hi);
	}
}

static int DrawLevelOvr1P_ProjectListVertexTriple(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected,
                                                  int index0, int index1, int index2, enum DrawLevelOvr1PProjectedSource source)
{
	struct LevVertex *vertex0 = &vertices[block->index[index0]];
	struct LevVertex *vertex1 = &vertices[block->index[index1]];
	struct LevVertex *vertex2 = &vertices[block->index[index2]];
	u32 depth0;
	u32 depth1;
	u32 depth2;
	s32 gteFlag;

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Vertex(0, block->index[index0], &vertex0->pos);
		LevelProjection_Vertex(1, block->index[index1], &vertex1->pos);
		LevelProjection_Vertex(2, block->index[index2], &vertex2->pos);
	}
	else
	{
		CTR_GteLoadSVec3V3(&vertex0->pos, &vertex1->pos, &vertex2->pos);
		NativeGte_ProjectLevelTriple(block->index[index0], block->index[index1], block->index[index2]);
	}

	DrawLevelOvr1P_CopyColorWord(projected[index0].color_hi, vertex0->color_hi);
	DrawLevelOvr1P_CopyColorWord(projected[index1].color_hi, vertex1->color_hi);
	DrawLevelOvr1P_CopyColorWord(projected[index2].color_hi, vertex2->color_hi);
	LevelScreen_Store(&projected[index0].posScreen[0], 0);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		const int lens = (u16)levelProjection.buffer->distanceToScreen_PREV;
		gteFlag = 0;
		for (int i = 0; i < 3; i++)
		{
			if (2 * LevelScreen_Depth(i) <= (u32)lens)
			{
				gteFlag = DRAW_LEVEL_OVR1P_GTE_RTPT_OVERFLOW;
			}
		}
	}
	else
	{
		gte_stflg(&gteFlag);
	}
	depth0 = LevelScreen_Depth(0);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index0], depth0);
	if (((u32)gteFlag & DRAW_LEVEL_OVR1P_GTE_RTPT_OVERFLOW) != 0)
	{
		return 1;
	}

	LevelScreen_Store(&projected[index1].posScreen[0], 1);
	depth1 = LevelScreen_Depth(1);
	LevelScreen_Store(&projected[index2].posScreen[0], 2);
	depth2 = LevelScreen_Depth(2);
	DrawLevelOvr1P_CopyProjectedSource(vertex0, &projected[index0], source, 0);
	DrawLevelOvr1P_CopyProjectedSource(vertex1, &projected[index1], source, 0);
	DrawLevelOvr1P_CopyProjectedSource(vertex2, &projected[index2], source, 0);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index1], depth1);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index2], depth2);

	return 0;
}

static void DrawLevelOvr1P_SetGridSlotMode(const struct DrawLevelOvr1PScratchVertex *projected, enum DrawLevelOvr1PGridSlotMode slotMode)
{
	switch (slotMode)
	{
	case DRAW_LEVEL_OVR1P_GRID_SLOT_NONE:
		break;
	case DRAW_LEVEL_OVR1P_GRID_SLOT_FACE:
		DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
		break;
	case DRAW_LEVEL_OVR1P_GRID_SLOT_WORD:
		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0);
		break;
	}
}

static int DrawLevelOvr1P_ProjectListGrid(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected,
                                          enum DrawLevelOvr1PProjectedSource source, enum DrawLevelOvr1PGridSlotMode slotMode)
{
	DrawLevelOvr1P_SetGridSlotMode(projected, slotMode);

	if (DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 0, 1, 2, source))
	{
		return 1;
	}

	if (DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 3, 4, 5, source))
	{
		return 1;
	}

	DrawLevelOvr1P_SetActiveDrawOrderLow(block);
	return DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 6, 7, 8, source);
}

static void DrawLevelOvr1P_ProjectRenderedVertexTriple(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected,
                                                       int index0, int index1, int index2, enum DrawLevelOvr1PProjectedSource source)
{
	struct LevVertex *vertex0 = &vertices[block->index[index0]];
	struct LevVertex *vertex1 = &vertices[block->index[index1]];
	struct LevVertex *vertex2 = &vertices[block->index[index2]];
	u32 depth0;
	u32 depth1;
	u32 depth2;

	DrawLevelOvr1P_CopyProjectedSource(vertex0, &projected[index0], source, 1);
	DrawLevelOvr1P_CopyProjectedSource(vertex1, &projected[index1], source, 1);
	DrawLevelOvr1P_CopyProjectedSource(vertex2, &projected[index2], source, 1);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Vertex(0, block->index[index0], &vertex0->pos);
		LevelProjection_Vertex(1, block->index[index1], &vertex1->pos);
		LevelProjection_Vertex(2, block->index[index2], &vertex2->pos);
	}
	else
	{
		CTR_GteLoadSVec3V3(&vertex0->pos, &vertex1->pos, &vertex2->pos);
		NativeGte_ProjectLevelTriple(block->index[index0], block->index[index1], block->index[index2]);
	}
	LevelScreen_Store(&projected[index0].posScreen[0], 0);
	LevelScreen_Store(&projected[index1].posScreen[0], 1);
	LevelScreen_Store(&projected[index2].posScreen[0], 2);
	depth0 = LevelScreen_Depth(0);
	depth1 = LevelScreen_Depth(1);
	depth2 = LevelScreen_Depth(2);

	DrawLevelOvr1P_SetProjectedDepth(&projected[index0], depth0, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
	DrawLevelOvr1P_SetProjectedDepth(&projected[index1], depth1, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
	DrawLevelOvr1P_SetProjectedDepth(&projected[index2], depth2, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void DrawLevelOvr1P_ProjectRenderedGrid(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected,
                                               enum DrawLevelOvr1PProjectedSource source, enum DrawLevelOvr1PGridSlotMode slotMode)
{
	DrawLevelOvr1P_SetGridSlotMode(projected, slotMode);
	DrawLevelOvr1P_ProjectRenderedVertexTriple(vertices, block, projected, 0, 1, 2, source);
	DrawLevelOvr1P_ProjectRenderedVertexTriple(vertices, block, projected, 3, 4, 5, source);
	DrawLevelOvr1P_SetActiveDrawOrderLow(block);
	DrawLevelOvr1P_ProjectRenderedVertexTriple(vertices, block, projected, 6, 7, 8, source);
}

static u32 DrawLevelOvr1P_GetProjectedColorWord(const struct DrawLevelOvr1PScratchVertex *projected);

static u32 LevelColor_Fade(u32 from, u32 to, s32 factor)
{
	u32 result = from & 0xff000000u;
	for (int shift = 0; shift < 24; shift += 8)
	{
		const int a = (from >> shift) & 255;
		const int b = (to >> shift) & 255;
		result |= (u32)(a + (((b - a) * factor) >> 12)) << shift;
	}
	return result;
}

static u32 Ovr226_800a2234_ApplyWaterListColorFade(u32 color, s16 x, s16 z)
{
	const s16 *center = CTR_VECTOR_DATA(&(DrawLevelOvr1P_Scratch()->projectedCenter));
	s32 deltaX = (s32)x - center[0];
	s32 deltaZ = (s32)z - center[2];

	if (deltaX < 0)
	{
		deltaX = -deltaX;
	}

	if (deltaZ < 0)
	{
		deltaZ = -deltaZ;
	}

	s32 major = deltaX;
	s32 minor = deltaZ;
	if (deltaX < deltaZ)
	{
		major = deltaZ;
		minor = deltaX;
	}

	s32 falloff = major + (minor >> 2) - 0x1000;
	if (falloff >= 0)
	{
		return 0;
	}

	s32 factor = (s32)((u32)falloff << 2) + 0x1000;
	// NOTE(aalhendi): Retail 0x800a2234 fades water-list vertex color with DPCS.
	if (g_config.renderer == RENDERER_NATIVE)
	{
		return factor < 0 ? color : LevelColor_Fade(color, 0, factor);
	}
	MTC2(color, 6);
	if (factor < 0)
	{
		return color;
	}

	MTC2(factor, 8);
	gte_dpcs();
	return MFC2(22);
}

static u32 Ovr226_800a2d30_ApplyWaterRenderedColorFade(u32 color, s16 x, s16 z)
{
	const s16 *center = CTR_VECTOR_DATA(&(DrawLevelOvr1P_Scratch()->projectedCenter));
	s32 deltaX = (s32)x - center[0];
	s32 deltaZ = (s32)z - center[2];

	if (deltaX < 0)
	{
		deltaX = -deltaX;
	}

	if (deltaZ < 0)
	{
		deltaZ = -deltaZ;
	}

	s32 major = deltaX;
	s32 minor = deltaZ;
	if (deltaX < deltaZ)
	{
		major = deltaZ;
		minor = deltaX;
	}

	s32 falloff = major + (minor >> 2) - 0x1000;
	if (falloff >= 0)
	{
		return 0;
	}

	s32 factor = (s32)((u32)falloff << 2) + 0x1000;
	// NOTE(aalhendi): Retail 0x800a2d30 fades water-rendered vertex color with DPCS.
	if (g_config.renderer == RENDERER_NATIVE)
	{
		return factor < 0 ? color : LevelColor_Fade(color, 0, factor);
	}
	MTC2(color, 6);
	if (factor < 0)
	{
		return color;
	}

	MTC2(factor, 8);
	gte_dpcs();
	return MFC2(22);
}

static void Ovr226_800a211c_ApplyWaterListColorFades(struct DrawLevelOvr1PScratchVertex *projected)
{
	for (s32 waterVertexIndex = 0; waterVertexIndex < 9; waterVertexIndex++)
	{
		DrawLevelOvr1P_WritePackedWord(projected[waterVertexIndex].color_hi,
		                               Ovr226_800a2234_ApplyWaterListColorFade(DrawLevelOvr1P_GetProjectedColorWord(&projected[waterVertexIndex]),
		                                                                       projected[waterVertexIndex].pos[0], projected[waterVertexIndex].pos[2]));
	}
}

static void Ovr226_800a2c4c_ApplyWaterRenderedColorFades(struct DrawLevelOvr1PScratchVertex *projected)
{
	for (s32 waterVertexIndex = 0; waterVertexIndex < 9; waterVertexIndex++)
	{
		DrawLevelOvr1P_WritePackedWord(projected[waterVertexIndex].color_hi,
		                               Ovr226_800a2d30_ApplyWaterRenderedColorFade(DrawLevelOvr1P_GetProjectedColorWord(&projected[waterVertexIndex]),
		                                                                           projected[waterVertexIndex].pos[0], projected[waterVertexIndex].pos[2]));
	}
}

static int DrawLevelOvr1P_NclipProjected(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	const struct DrawLevelOvr1PScratchVertex *vertex0 = &projected[indices[0]];
	const struct DrawLevelOvr1PScratchVertex *vertex1 = &projected[indices[1]];
	const struct DrawLevelOvr1PScratchVertex *vertex2 = &projected[indices[2]];
	if (g_config.renderer == RENDERER_NATIVE)
	{
		const NativeProjectionVertex a = LevelScreen_Read(vertex0->posScreen);
		const NativeProjectionVertex b = LevelScreen_Read(vertex1->posScreen);
		const NativeProjectionVertex c = LevelScreen_Read(vertex2->posScreen);
		return (s32)NativeProjection_Area(&a, &b, &c);
	}
	return NativeGte_NclipProjectedTriangle(vertex0->posScreen, vertex1->posScreen, vertex2->posScreen);
}

static u32 DrawLevelOvr1P_PackProjectedSxy(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return (u16)projected->posScreen[0] | ((u32)(u16)projected->posScreen[1] << 16);
}

// Packing a projected vertex into a packet is a copy from one buffer to another,
// so it has to carry the precise vertex across by address. CtrGpu_WritePackedXY
// binds by value through the recent-vertex ring instead, which a subdivided quad
// grid evicts before the packet is written, so those vertices fall back to retail
// while their neighbours stay sub-pixel (see native_pgxp.h).
static void DrawLevelOvr1P_WriteProjectedXY(VERTTYPE *xy, const struct DrawLevelOvr1PScratchVertex *projected)
{
	CtrGpu_CopyPackedXY(xy, &projected->posScreen[0], DrawLevelOvr1P_PackProjectedSxy(projected));
}

static int DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	u32 packedWindow = DrawLevelOvr1P_Scratch()->clipWindowPacked;
	u32 packedAnd = 0xffffffff;
	u32 packedSubOr = 0;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		u32 packedSxy = DrawLevelOvr1P_PackProjectedSxy(&projected[indices[vertexIndex]]);

		packedAnd &= packedSxy;
		packedSubOr |= packedSxy - packedWindow;
	}

	// NOTE(aalhendi): Retail uses packed SXY sign bits to reject polys that are
	// wholly left/right/top/bottom of the pushbuffer rectangle.
	u32 packedReject = ~packedSubOr | packedAnd;
	return ((s32)packedReject < 0) || ((s32)(packedReject << 16) < 0);
}

static int DrawLevelOvr1P_IsProjectedFaceOffscreen(struct PushBuffer *pb, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	(void)pb;

	return DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(projected, indices, 4);
}

static int DrawLevelOvr1P_IsProjectedTriOffscreen(struct PushBuffer *pb, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	(void)pb;

	return DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(projected, indices, 3);
}

static int DrawLevelOvr1P_IsProjectedFaceFullyNear(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	return projected[indices[0]].clipHalfNear && projected[indices[1]].clipHalfNear && projected[indices[2]].clipHalfNear && projected[indices[3]].clipHalfNear;
}

static u32 DrawLevelOvr1P_SubdivisionThreshold(u32 scratchOffset)
{
	u32 threshold = *CTR_SCRATCHPAD_PTR(u32, scratchOffset);
	enum
	{
		TOP_NEAR = MAIN_RENDER_LEVEL_GEOMETRY_SCRATCH_OFFSET + offsetof(struct MainRenderLevelGeometryScratch, topLevelNearDepthThreshold),
		RECURSIVE_NEAR = MAIN_RENDER_LEVEL_GEOMETRY_SCRATCH_OFFSET + offsetof(struct MainRenderLevelGeometryScratch, recursiveNearDepthThreshold),
	};
	if ((scratchOffset == TOP_NEAR || scratchOffset == RECURSIVE_NEAR) && GAME_TRACKER)
	{
		threshold = RenderLevelLod_SubdivisionDepth(threshold, GAME_TRACKER->levelID, g_config.increaseDrawDistance,
		                                            RenderLevelLod_UsePerspective());
	}
	return threshold;
}

static u32 DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 scratchOffset)
{
	static const u32 bits[4] = {0x4, 0x8, 0x10, 0x20};
	const u32 threshold = DrawLevelOvr1P_SubdivisionThreshold(scratchOffset);
	u32 mask = 0;

	for (s32 bitIndex = 0; bitIndex < 4; bitIndex++)
	{
		if (DrawLevelOvr1P_MipsSubuSignBit(projected[indices[bitIndex]].depth, threshold))
		{
			mask |= bits[bitIndex];
		}
	}

	return mask;
}

static u32 DrawLevelOvr1P_GetFaceSubdivisionMask(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                  const int *indices, u32 scratchOffset)
{
	u32 mask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, scratchOffset);
	if (mask && drawingMesh && nativeLevelFaces.direct)
	{
		const bool tiled = DrawLevelOvr1P_IsNativeLevelTexturePointer(DrawLevelOvr1P_Scratch()->mosaicTextureWord);
		if (LevelFaces_CanDrawUnsplit(block, projected, indices, tiled))
		{
			return 0;
		}
	}
	return mask;
}

static u32 DrawLevelOvr1P_GetProjectedNearMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	return DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, 0x24);
}

static u32 DrawLevelOvr1P_GetProjectedRecursiveNearMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	// NOTE(aalhendi): Retail helper recursion switches from the top-level
	// 0x24 threshold to scratch 0x28 before selecting the next child handler.
	return DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, 0x28);
}

static u32 DrawLevelOvr1P_GetProjectedWaterNearMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	// NOTE(aalhendi): Retail water shared bodies test s8 against scratch 0x1b4;
	// recursive frames use scratch 0x28 before selecting the next child.
	if (projected == DrawLevelOvr1P_GetScratchVertices())
	{
		return DrawLevelOvr1P_GetProjectedNearMask(projected, indices);
	}

	return DrawLevelOvr1P_GetProjectedRecursiveNearMask(projected, indices);
}

static u32 DrawLevelOvr1P_GetProjectedCopiedGridNearMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	// NOTE(aalhendi): Copied/default body entries use scratch 0x28 here.
	// Selector labels inside the same spans, like 0x800a7668/0x800a8380,
	// reselect texture first and then compute the near mask from 0x24.
	return DrawLevelOvr1P_GetProjectedRecursiveNearMask(projected, indices);
}

static void DrawLevelOvr1P_StoreProjectedDepthWord(struct DrawLevelOvr1PScratchVertex *projected, u32 depth)
{
	projected->depth = (u16)depth;
	projected->clipNear = (u8)(depth >> 16);
	projected->clipHalfNear = (u8)(depth >> 24);
}

static void DrawLevelOvr1P_BuildMidpointValue(struct DrawLevelOvr1PScratchVertex *dstMid, const struct DrawLevelOvr1PScratchVertex *srcA,
                                              const struct DrawLevelOvr1PScratchVertex *srcB, int writeClipBytes)
{
	u8 *dstUv = (u8 *)&dstMid->flags;
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	dstUv[0] = (u8)(((u32)srcAUv[0] + (u32)srcBUv[0]) >> 1);
	dstUv[1] = (u8)(((u32)srcAUv[1] + (u32)srcBUv[1]) >> 1);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	// NOTE(aalhendi): Retail midpoint helpers only write RGB at 0x8..0xa; model
	// the pre-cleared code byte explicitly in native scratch.
	dstMid->color_hi[3] = 0;
	u32 depth;
	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, NULL, NULL);
	LevelScreen_Store(dstMid->posScreen, 2);
	depth = LevelScreen_Depth(2);
	if (writeClipBytes)
	{
		DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, writeClipBytes);
	}
	else
	{
		DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
	}
}

static void Ovr226_800a3a78_BuildGround4x1ListMidpointPair(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstB,
                                                           struct DrawLevelOvr1PScratchVertex *dstMid, const struct DrawLevelOvr1PScratchVertex *srcA,
                                                           const struct DrawLevelOvr1PScratchVertex *srcB)
{
	u8 *dstABytes = (u8 *)dstA;
	u8 *dstBBytes = (u8 *)dstB;
	u8 *dstMidBytes = (u8 *)dstMid;
	const u8 *srcABytes = (const u8 *)srcA;
	const u8 *srcBBytes = (const u8 *)srcB;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, dstB);

	for (int offset = 8; offset <= 10; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	for (int offset = 6; offset <= 7; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	DrawLevelOvr1P_CopyProjectedScreenDepth(dstB, srcB);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a3a78_BuildGround4x1ListSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                               const int *indices)
{
	Ovr226_800a3a78_BuildGround4x1ListMidpointPair(&sub[0], &sub[1], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a3a78_BuildGround4x1ListMidpointPair(&sub[2], &sub[3], &sub[8], &projected[indices[2]], &projected[indices[3]]);
}

static void Ovr226_800a560c_BuildGround4x2ListEdgeMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                           const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	u8 *dstABytes = (u8 *)dstA;
	u8 *dstMidBytes = (u8 *)dstMid;
	const u8 *srcABytes = (const u8 *)srcA;
	const u8 *srcBBytes = (const u8 *)srcB;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (int offset = 8; offset <= 10; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	for (int offset = 6; offset <= 7; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a56f4_BuildGround4x2ListPairMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstB,
                                                           struct DrawLevelOvr1PScratchVertex *dstMid, const struct DrawLevelOvr1PScratchVertex *srcA,
                                                           const struct DrawLevelOvr1PScratchVertex *srcB)
{
	u8 *dstABytes = (u8 *)dstA;
	u8 *dstBBytes = (u8 *)dstB;
	u8 *dstMidBytes = (u8 *)dstMid;
	const u8 *srcABytes = (const u8 *)srcA;
	const u8 *srcBBytes = (const u8 *)srcB;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, dstB);

	for (int offset = 8; offset <= 10; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	for (int offset = 6; offset <= 7; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	DrawLevelOvr1P_CopyProjectedScreenDepth(dstB, srcB);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a56f4_BuildGround4x2ListSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                               const int *indices)
{
	Ovr226_800a56f4_BuildGround4x2ListPairMidpoint(&sub[0], &sub[1], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a56f4_BuildGround4x2ListPairMidpoint(&sub[2], &sub[3], &sub[8], &projected[indices[2]], &projected[indices[3]]);

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(sub))
	{
		return;
	}

	Ovr226_800a560c_BuildGround4x2ListEdgeMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a560c_BuildGround4x2ListEdgeMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
	Ovr226_800a560c_BuildGround4x2ListEdgeMidpoint(&sub[3], &sub[7], &projected[indices[3]], &projected[indices[1]]);
}

static void Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                               const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	u8 *dstABytes = (u8 *)dstA;
	u8 *dstMidBytes = (u8 *)dstMid;
	const u8 *srcABytes = (const u8 *)srcA;
	const u8 *srcBBytes = (const u8 *)srcB;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (int offset = 8; offset <= 10; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	for (int offset = 6; offset <= 7; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void Ovr226_800a6510_BuildGround4x2RenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                   const int *indices)
{
	Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(&sub[2], &sub[8], &projected[indices[2]], &projected[indices[3]]);
	Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
	Ovr226_800a6510_BuildGround4x2RenderedEdgeMidpoint(&sub[3], &sub[7], &projected[indices[3]], &projected[indices[1]]);
}

static void Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                              const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a74a0_BuildDynamicListSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                             const int *indices)
{
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void Ovr226_800a90c0_BuildWideDynamicSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                             const int *indices)
{
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a74a0_BuildDynamicListSubdivideMidpoint(&sub[4], &sub[6], &sub[4], &sub[8]);
}

static void Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                                  const struct DrawLevelOvr1PScratchVertex *srcA,
                                                                  const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void Ovr226_800a8150_BuildDynamicRenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                 const int *indices)
{
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void Ovr226_800a9d70_BuildQuad4x4RenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                 const int *indices)
{
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a8150_BuildDynamicRenderedSubdivideMidpoint(&sub[4], &sub[6], &sub[4], &sub[8]);
}

static void Ovr226_800a4594_BuildGround4x1RenderedMidpointPair(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstB,
                                                               struct DrawLevelOvr1PScratchVertex *dstMid, const struct DrawLevelOvr1PScratchVertex *srcA,
                                                               const struct DrawLevelOvr1PScratchVertex *srcB)
{
	u8 *dstABytes = (u8 *)dstA;
	u8 *dstBBytes = (u8 *)dstB;
	u8 *dstMidBytes = (u8 *)dstMid;
	const u8 *srcABytes = (const u8 *)srcA;
	const u8 *srcBBytes = (const u8 *)srcB;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, dstB);

	for (int offset = 8; offset <= 10; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	for (int offset = 6; offset <= 7; offset++)
	{
		dstABytes[offset] = srcABytes[offset];
		dstBBytes[offset] = srcBBytes[offset];
		dstMidBytes[offset] = (u8)(((u32)srcABytes[offset] + (u32)srcBBytes[offset]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	DrawLevelOvr1P_CopyProjectedScreenDepth(dstB, srcB);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void Ovr226_800a4594_BuildGround4x1RenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                   const int *indices)
{
	Ovr226_800a4594_BuildGround4x1RenderedMidpointPair(&sub[0], &sub[1], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a4594_BuildGround4x1RenderedMidpointPair(&sub[2], &sub[3], &sub[8], &projected[indices[2]], &projected[indices[3]]);
}

static void DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                          const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB,
                                                          int writeClipBytes)
{
	*dstA = *srcA;
	dstA->color_hi[3] = 0;
	DrawLevelOvr1P_BuildMidpointValue(dstMid, srcA, srcB, writeClipBytes);
}

static void Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                              const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcABytes = (const u8 *)&srcA->flags;
	const u8 *srcBBytes = (const u8 *)&srcB->flags;
	u8 *dstABytes = (u8 *)&dstA->flags;
	u8 *dstMidBytes = (u8 *)&dstMid->flags;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstABytes[uvByte] = srcABytes[uvByte];
		dstMidBytes[uvByte] = (u8)(((u32)srcABytes[uvByte] + (u32)srcBBytes[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a17d8_BuildFullDynamicSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                             const int *indices)
{
	Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a17d8_BuildFullDynamicSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static u32 DrawLevelOvr1P_GetProjectedMaxDepth(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 maxDepth = projected[indices[0]].depth;

	for (s32 vertexIndex = 1; vertexIndex < 4; vertexIndex++)
	{
		if (maxDepth < projected[indices[vertexIndex]].depth)
		{
			maxDepth = projected[indices[vertexIndex]].depth;
		}
	}

	return maxDepth;
}

static u32 DrawLevelOvr1P_GetProjectedTriMaxDepth(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 maxDepth = projected[indices[0]].depth;

	for (s32 vertexIndex = 1; vertexIndex < 3; vertexIndex++)
	{
		if (maxDepth < projected[indices[vertexIndex]].depth)
		{
			maxDepth = projected[indices[vertexIndex]].depth;
		}
	}

	return maxDepth;
}

static int DrawLevelOvr1P_GetProjectedOtIndex(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	s32 otIndex;

	if (faceIndex < 0)
	{
		otIndex = (s32)(maxDepth >> 6) + (s8)(block->draw_order_low & 0xff);
	}
	else
	{
		u32 slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
		s8 drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));

		otIndex = (s32)(maxDepth >> 6) + drawOrder;
	}

	if (otIndex < 0)
	{
		return 0;
	}

	if (otIndex > DRAW_LEVEL_OVR1P_MAX_OT_INDEX)
	{
		return DRAW_LEVEL_OVR1P_MAX_OT_INDEX;
	}

	return otIndex;
}

static void DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth,
                                                          int faceIndex)
{
	// NOTE(aalhendi): Retail full-dynamic paths keep the selected OT entry in `gp`
	// until 0x800a1cc4 links the direct primitive.
	sDrawLevelOvr1P_FullDynamicInheritedOtIndex = DrawLevelOvr1P_GetProjectedOtIndex(block, projected, maxDepth, faceIndex);
}

static int DrawLevelOvr1P_ResolveProjectedOtIndex(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth,
                                                  int faceIndex, int otIndexOverride)
{
	if (otIndexOverride >= 0)
	{
		return otIndexOverride;
	}

	return DrawLevelOvr1P_GetProjectedOtIndex(block, projected, maxDepth, faceIndex);
}

static u32 DrawLevelOvr1P_GetWaterTopFrameOtDepth(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	s32 depth0 = projected[indices[0]].depth;
	s32 depth1 = projected[indices[1]].depth;
	s32 depth2 = projected[indices[2]].depth;
	s32 depth3 = projected[indices[3]].depth;
	s32 delta;
	s32 deltaToDepth3;
	u32 selectedDepth;

	selectedDepth = depth0;
	delta = depth0 - depth1;
	if (delta <= 0)
	{
		selectedDepth = depth1;
	}

	delta = (s32)selectedDepth - depth2;
	deltaToDepth3 = (s32)selectedDepth - depth3;
	if (delta <= 0)
	{
		selectedDepth = depth2;
	}

	// NOTE(aalhendi): Retail water top-frame OT setup compares vertex 3 from the
	// pre-depth2 selected value in the branch delay slot.
	if (deltaToDepth3 <= 0)
	{
		selectedDepth = depth3;
	}

	return selectedDepth;
}

static u32 *Ovr226_800a2690_ResolveWaterListInheritedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             u32 *inheritedOtEntry)
{
	u32 slotWord;
	s8 drawOrder;
	u32 selectedDepth;
	s32 otIndex;

	if (inheritedOtEntry != NULL)
	{
		return inheritedOtEntry;
	}

	// NOTE(aalhendi): Retail 0x800a2690..0x800a26d8 computes GP only on the
	// top water-list scratch frame and does not clamp the signed OT index.
	if (projected != DrawLevelOvr1P_GetScratchVertices())
	{
		return NULL;
	}

	selectedDepth = DrawLevelOvr1P_GetWaterTopFrameOtDepth(projected, indices);
	slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
	drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));
	otIndex = (s32)(selectedDepth >> 6) + drawOrder;

	return &pb->ptrOT[otIndex];
}

static void DrawLevelOvr1P_AddRawPrimToOt(struct PrimMem *primMem, void *packet, u32 header, u32 *otEntry)
{
	CtrGpu_SubmitPacket(otEntry, packet, header);
	// NOTE(aalhendi): Retail keeps the overlay primitive count in `sp`, seeded
	// from PrimMem+0x14 and stored back at the epilogue.
	primMem->primitiveCount++;
}

static u32 DrawLevelOvr1P_GetProjectedColorCode(const struct DrawLevelOvr1PScratchVertex *projected, u32 code)
{
	return DrawLevelOvr1P_ReadPackedWord(projected->color_hi) | (code << 24);
}

static u32 DrawLevelOvr1P_GetProjectedColorWord(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return DrawLevelOvr1P_ReadPackedWord(projected->color_hi);
}

static void DrawLevelOvr1P_WriteProjectedGT3(POLY_GT3 *poly, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 code, u32 uv0,
                                             u32 uv1, u32 uv2)
{
	CtrGpu_WriteColorCode(&poly->r0, DrawLevelOvr1P_GetProjectedColorCode(&projected[indices[0]], code));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x0, &projected[indices[0]]);
	CtrGpu_WritePackedUVWord(&poly->u0, uv0);
	CtrGpu_WriteColorCode(&poly->r1, DrawLevelOvr1P_GetProjectedColorCode(&projected[indices[1]], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x1, &projected[indices[1]]);
	CtrGpu_WritePackedUVWord(&poly->u1, uv1);
	CtrGpu_WriteColorCode(&poly->r2, DrawLevelOvr1P_GetProjectedColorCode(&projected[indices[2]], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x2, &projected[indices[2]]);
	CtrGpu_WritePackedUVWord(&poly->u2, uv2);
}

static void DrawLevelOvr1P_WriteProjectedGT4(POLY_GT4 *poly, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 code, u32 uv0,
                                             u32 uv1, u32 uv2)
{
	DrawLevelOvr1P_WriteProjectedGT3((POLY_GT3 *)poly, projected, indices, code, uv0, uv1, uv2);
	CtrGpu_WriteColorCode(&poly->r3, DrawLevelOvr1P_GetProjectedColorCode(&projected[indices[3]], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x3, &projected[indices[3]]);
	CtrGpu_WritePackedUVWord(&poly->u3, uv2 >> 16);
}

static u32 DrawLevelOvr1P_SelectRawPrimitiveCode(u32 uv1Word, u32 semiTransCode, u32 opaqueCode)
{
	return ((uv1Word & 0x00600000) != 0x00600000) ? semiTransCode : opaqueCode;
}

static void DrawLevelOvr1P_EmitDirectFace(struct PrimMem *primMem, u32 *otEntry, const struct QuadBlock *block,
                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                         int count, u32 code, u32 uv0, u32 uv1, u32 uv2)
{
	void *packet = primMem->cursor;
	if (LevelFaces_Record(packet, block, projected, indices, count, code, projected != DrawLevelOvr1P_GetScratchVertices()))
	{
		struct NativeLevelCommand *cmd = packet;
		cmd->uv[0] = uv0;
		cmd->uv[1] = uv1;
		cmd->uv[2] = uv2;
		DrawLevelOvr1P_AddRawPrimToOt(primMem, packet, NativeCommand_Header(NATIVE_LEVEL_WORDS), otEntry);
		primMem->cursor = cmd + 1;
	}
	else if (count == 4)
	{
		DrawLevelOvr1P_WriteProjectedGT4(packet, projected, indices, code, uv0, uv1, uv2);
		DrawLevelOvr1P_AddRawPrimToOt(primMem, packet, 12u << 24, otEntry);
		primMem->cursor = (POLY_GT4 *)packet + 1;
	}
	else
	{
		DrawLevelOvr1P_WriteProjectedGT3(packet, projected, indices, code, uv0, uv1, uv2);
		DrawLevelOvr1P_AddRawPrimToOt(primMem, packet, 9u << 24, otEntry);
		primMem->cursor = (POLY_GT3 *)packet + 1;
	}
}

static int DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                                    const struct TextureLayout *texture, u32 *otEntry, int primCodeOverride)
{
	(void)pb;
	(void)block;

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 4);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	// NOTE(aalhendi): Generic retail raw GT4 writers select from scratch
	// UV1/tpage; water terminal labels pass a fixed-code override.
	(void)texture;
	u32 code = primCodeOverride >= 0 ? (u32)primCodeOverride : DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x3e, 0x3c);

	DrawLevelOvr1P_EmitDirectFace(primMem, otEntry, block, projected, indices, 4, code, uv0, uv1, uv2);
	return 1;
}

static int DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, u32 maxDepth, int otIndexOverride, int primCodeOverride)
{
	int otIndex = DrawLevelOvr1P_ResolveProjectedOtIndex(block, projected, maxDepth, faceIndex, otIndexOverride);

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, &pb->ptrOT[otIndex], primCodeOverride);
}

static int DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                                   const struct TextureLayout *texture, u32 *otEntry, int primCodeOverride)
{
	(void)pb;
	(void)block;

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 3);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	// NOTE(aalhendi): Generic retail raw GT3 writers select from scratch
	// UV1/tpage; water terminal labels pass a fixed-code override.
	(void)texture;
	u32 code = primCodeOverride >= 0 ? (u32)primCodeOverride : DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x36, 0x34);

	DrawLevelOvr1P_EmitDirectFace(primMem, otEntry, block, projected, indices, 3, code, uv0, uv1, uv2);
	return 1;
}

static int DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                              const struct TextureLayout *texture, u32 maxDepth, int otIndexOverride, int primCodeOverride)
{
	int otIndex = DrawLevelOvr1P_ResolveProjectedOtIndex(block, projected, maxDepth, faceIndex, otIndexOverride);

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, &pb->ptrOT[otIndex], primCodeOverride);
}

static int DrawLevelOvr1P_IsClipByteSet(u8 clipByte)
{
	return clipByte != 0;
}

static int DrawLevelOvr1P_AreProjectedVerticesHalfNear(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		if (!DrawLevelOvr1P_IsClipByteSet(projected[indices[vertexIndex]].clipHalfNear))
		{
			return 0;
		}
	}

	return 1;
}

static int DrawLevelOvr1P_HasProjectedVertexNear(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		if (DrawLevelOvr1P_IsClipByteSet(projected[indices[vertexIndex]].clipNear))
		{
			return 1;
		}
	}

	return 0;
}

static s32 DrawLevelOvr1P_MulShift16(s32 delta, s32 factor)
{
	u32 product = (u32)((s64)delta * factor);

	return ((s32)product) >> 16;
}

static s16 DrawLevelOvr1P_LerpS16_16(s16 a, s16 b, s32 factor)
{
	return (s16)((s32)a + DrawLevelOvr1P_MulShift16((s32)b - (s32)a, factor));
}

static u8 DrawLevelOvr1P_LerpU8_16(u8 a, u8 b, s32 factor)
{
	return (u8)((s32)a + DrawLevelOvr1P_MulShift16((s32)b - (s32)a, factor));
}

static s32 DrawLevelOvr1P_ShiftLeft16Wrap(s32 value)
{
	return (s32)((u32)value << 16);
}

static s16 DrawLevelOvr1P_ShiftLeft1S16Wrap(s16 value)
{
	return (s16)((u32)(s32)value << 1);
}

static u32 DrawLevelOvr1P_ReadWord(const void *base, u32 offset)
{
	return DrawLevelOvr1P_ReadPackedWord((const u8 *)base + offset);
}

static void Ovr226_800a1408_AdjustFullDynamicMidVertex(struct DrawLevelOvr1PScratchVertex *projected, struct LevVertex *vertices, const struct QuadBlock *block,
                                                       int midIndex, int endpointAIndex, int endpointBIndex)
{
	struct DrawLevelOvr1PScratchVertex *mid = &projected[midIndex];
	const struct DrawLevelOvr1PScratchVertex *endpointA = &projected[endpointAIndex];
	const struct DrawLevelOvr1PScratchVertex *endpointB = &projected[endpointBIndex];
	const struct LevVertex *levMid = &vertices[block->index[midIndex]];
	s16 midpoint[3];

	s32 factor = (s32)((DrawLevelOvr1P_ReadWord(mid, 0x10) - DrawLevelOvr1P_RenderScratch()->fullDynamicFadeDepthStart) << 2);
	if (factor < 0)
	{
		return;
	}

	for (s32 axisIndex = 0; axisIndex < 3; axisIndex++)
	{
		midpoint[axisIndex] = (s16)(((s32)endpointA->pos[axisIndex] + (s32)endpointB->pos[axisIndex]) >> 1);
	}

	u32 color = DrawLevelOvr1P_ReadWord(levMid, 0xc);

	if (factor < 0x1000)
	{
		if (g_config.renderer == RENDERER_NATIVE)
		{
			color = LevelColor_Fade(DrawLevelOvr1P_ReadWord(mid, 0x8), color, factor);
			for (int i = 0; i < 3; i++)
			{
				const s16 delta = midpoint[i] - mid->pos[i];
				midpoint[i] = mid->pos[i] + ((delta * factor) >> 12);
			}
		}
		else
		{
			u32 farColor = color << 4;

			// NOTE(aalhendi): Retail full-dynamic helper 0x800a1408 uses DPCS/GPL12
			// to fade the projected midpoint toward the endpoint midpoint.
			MTC2(factor, 8);
			MTC2(DrawLevelOvr1P_ReadWord(mid, 0x8), 6);
			CTC2((farColor >> 16) & 0xff0, 23);
			CTC2((farColor >> 8) & 0xff0, 22);
			CTC2(farColor & 0xff0, 21);
			gte_dpcs();
			color = MFC2(22);

			MTC2((u32)(s32)mid->pos[0], 25);
			MTC2((u32)(s32)(midpoint[0] - mid->pos[0]), 9);
			MTC2((u32)(s32)mid->pos[1], 26);
			MTC2((u32)(s32)(midpoint[1] - mid->pos[1]), 10);
			MTC2((u32)(s32)mid->pos[2], 27);
			MTC2((u32)(s32)(midpoint[2] - mid->pos[2]), 11);
			gte_gpl12();

			midpoint[0] = (s16)MFC2_S(25);
			midpoint[1] = (s16)MFC2_S(26);
			midpoint[2] = (s16)MFC2_S(27);
		}
	}

	if (NativeProjection_Enabled())
	{
		// Exact counterpart of the edge midpoint and the GPL12 fade above, so the
		// faded midpoint still lands on the edge between the two endpoints.
		float midPrecise[3];
		float a[3];
		float b[3];

		LevelPositions_Get(&mid->pos[0], &mid->pos[0], midPrecise);
		LevelPositions_Get(&endpointA->pos[0], &endpointA->pos[0], a);
		LevelPositions_Get(&endpointB->pos[0], &endpointB->pos[0], b);
		for (s32 axisIndex = 0; axisIndex < 3; axisIndex++)
		{
			const float edgeMid = (a[axisIndex] + b[axisIndex]) * 0.5f;
			midPrecise[axisIndex] =
			    (factor < 0x1000) ? midPrecise[axisIndex] + (edgeMid - midPrecise[axisIndex]) * ((float)factor / 4096.0f) : edgeMid;
		}
		LevelPositions_Set(&mid->pos[0], midpoint, midPrecise);
	}

	mid->pos[0] = midpoint[0];
	mid->pos[1] = midpoint[1];
	mid->pos[2] = midpoint[2];
	DrawLevelOvr1P_WritePackedWord(mid->color_hi, color);

	u32 depth;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		float exact[3];
		LevelPositions_Get(mid->pos, mid->pos, exact);
		levelProjection.corners[2] = LevelProjection_Project(mid->pos, exact);
	}
	else
	{
		MTC2(DrawLevelOvr1P_ReadWord(&mid->pos[0], 0), 0);
		MTC2((u32)(s32)mid->pos[2], 1);
		DrawLevelOvr1P_LoadPreciseV0(&mid->pos[0]);
		gte_rtps();
	}
	LevelScreen_Store(&mid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(mid, depth);
}

static void DrawLevelOvr1P_AdjustFullDynamicMidVertices(struct DrawLevelOvr1PScratchVertex *projected, struct LevVertex *vertices,
                                                        const struct QuadBlock *block)
{
	Ovr226_800a1408_AdjustFullDynamicMidVertex(projected, vertices, block, 4, 0, 1);
	Ovr226_800a1408_AdjustFullDynamicMidVertex(projected, vertices, block, 5, 0, 2);
	Ovr226_800a1408_AdjustFullDynamicMidVertex(projected, vertices, block, 6, 1, 2);
	Ovr226_800a1408_AdjustFullDynamicMidVertex(projected, vertices, block, 7, 1, 3);
	Ovr226_800a1408_AdjustFullDynamicMidVertex(projected, vertices, block, 8, 2, 3);
}

static void DrawLevelOvr1P_StoreRenderedClipRecordHeader(u32 tableWord)
{
	// NOTE(aalhendi): Retail rendered helpers 0x800a84dc/0x800aa0fc store
	// clipped-record polarity at scratch 0x80 before helper-local dispatch.
	DrawLevelOvr1P_Scratch()->clipRecordHeader = (DrawLevelOvr1P_GetActiveDrawOrderLow() & 0x80000000u) | ((tableWord & 0x80000000u) >> 1);
}

#include "226_clip_records.h"

static int DrawLevelOvr1P_ShouldEmitClipRecordNclip(s32 nclip, const struct DrawLevelOvr1PClipRecord *record)
{
	s32 header = (s32)record->header;

	if (nclip == 0)
	{
		return 0;
	}

	if (header < 0)
	{
		return 1;
	}

	return (s32)((u32)nclip ^ ((u32)header << 1)) > 0;
}

static u32 DrawLevelOvr1P_GetClipRecordColorCode(const struct DrawLevelOvr1PScratchVertex *projected, u32 code)
{
	return (DrawLevelOvr1P_ReadPackedWord(projected->color_hi) & 0x00ffffff) | (code << 24);
}

static u32 DrawLevelOvr1P_GetClipRecordSignedUvWord(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return (u32)(s32)(s16)projected->flags;
}

static void DrawLevelOvr1P_SetClipRecordPageScratch(const struct DrawLevelOvr1PClipRecord *record)
{
	DrawLevelOvr1P_Scratch()->uv.uv1.halves.high = record->tpage;
	DrawLevelOvr1P_Scratch()->uv.uv0.halves.high = record->clut;
}

static struct DrawLevelOvr1PScratchVertex *DrawLevelOvr1P_GetClipRecordWorkspace(void)
{
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET);
}

static u32 DrawLevelOvr1P_StoreClipRecordUvScratch(const struct DrawLevelOvr1PScratchVertex *projected, enum DrawLevelOvr1PUvScratchSlot slot)
{
	struct DrawLevelOvr1PUvScratch *scratch = &DrawLevelOvr1P_Scratch()->uv;

	switch (slot)
	{
	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0:
		scratch->uv0.halves.low = (s16)projected->flags;
		return scratch->uv0.packed;

	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1:
		scratch->uv1.halves.low = (s16)projected->flags;
		return scratch->uv1.packed;

	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2:
	default:
		scratch->uv2.halves.low = (s16)projected->flags;
		return scratch->uv2.packed;
	}
}

static void DrawLevelOvr1P_WriteClipRecordGT3(POLY_GT3 *poly, const struct DrawLevelOvr1PScratchVertex *emit, u32 code, u32 uv0, u32 uv1, u32 uv2)
{
	CtrGpu_WriteColorCode(&poly->r0, DrawLevelOvr1P_GetClipRecordColorCode(&emit[0], code));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x0, &emit[0]);
	CtrGpu_WritePackedUVWord(&poly->u0, uv0);
	CtrGpu_WriteColorCode(&poly->r1, DrawLevelOvr1P_GetClipRecordColorCode(&emit[1], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x1, &emit[1]);
	CtrGpu_WritePackedUVWord(&poly->u1, uv1);
	CtrGpu_WriteColorCode(&poly->r2, DrawLevelOvr1P_GetClipRecordColorCode(&emit[2], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x2, &emit[2]);
	CtrGpu_WritePackedUVWord(&poly->u2, uv2);
}

static void DrawLevelOvr1P_WriteClipRecordGT4(POLY_GT4 *poly, const struct DrawLevelOvr1PScratchVertex *emit, u32 code, u32 uv0, u32 uv1, u32 uv2)
{
	DrawLevelOvr1P_WriteClipRecordGT3((POLY_GT3 *)poly, emit, code, uv0, uv1, uv2);
	CtrGpu_WriteColorCode(&poly->r3, DrawLevelOvr1P_GetClipRecordColorCode(&emit[3], 0));
	DrawLevelOvr1P_WriteProjectedXY(&poly->x3, &emit[3]);
	CtrGpu_WritePackedUVWord(&poly->u3, DrawLevelOvr1P_GetClipRecordSignedUvWord(&emit[3]));
}

static void DrawLevelOvr1P_SetClipRecordSourceDelta(struct DrawLevelOvr1PScratchVertex *projected, s16 delta)
{
	DrawLevelOvr1P_WritePackedHalf(&projected->clipNear, (u16)delta);
}

static s16 DrawLevelOvr1P_GetClipRecordSourceDelta(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return (s16)DrawLevelOvr1P_ReadPackedHalf(&projected->clipNear);
}

static void DrawLevelOvr1P_GetClipRecordSourceVector(const struct DrawLevelOvr1PScratchVertex *projected, SVECTOR *source)
{
	if (DrawLevelOvr1P_GetClipRecordSourceDelta(projected) < 0)
	{
		source->vx = projected->posScreen[0];
		source->vy = projected->posScreen[1];
		source->vz = (s16)projected->depth;
	}
	else
	{
		source->vx = projected->pos[0];
		source->vy = projected->pos[1];
		source->vz = projected->pos[2];
	}

	source->pad = 0;
}

// Retail re-projects vertices nearer than the threshold from doubled view
// coordinates (0x800aaad0) so the GTE divide cannot overflow, and the
// interpolated near-plane vertices are built in that doubled space. The identity
// projection is scale invariant for SX/SY but not for the depth PGXP uses as W,
// so one polygon would otherwise mix 1x and 2x depths and warp its perspective
// mapping. Feed the true view-space position.
static bool DrawLevelOvr1P_ClipPosition(float precise[3], const struct DrawLevelOvr1PScratchVertex *projected, const SVECTOR *source)
{
	const s16 vector[3] = {source->vx, source->vy, source->vz};
	const b32 fromScreen = DrawLevelOvr1P_GetClipRecordSourceDelta(projected) < 0;
	const void *key = fromScreen ? (const void *)&projected->posScreen[0] : (const void *)&projected->pos[0];
	const uintptr_t clipVertices = (uintptr_t)DrawLevelOvr1P_TerminalClipVertex(0);
	const b32 interpolated = ((uintptr_t)projected - clipVertices) < 3 * sizeof(struct DrawLevelOvr1PScratchVertex);
	const b32 doubled = fromScreen || interpolated;
	// A doubled vertex has no exact position of its own; halve whatever was
	// found so one polygon never mixes 1x and 2x depths.
	if (LevelPositions_Get(key, vector, precise) || doubled)
	{
		if (doubled)
		{
			precise[0] *= 0.5f;
			precise[1] *= 0.5f;
			precise[2] *= 0.5f;
		}
		return true;
	}
	return false;
}

static void DrawLevelOvr1P_LoadPreciseClipSource(int slot, const struct DrawLevelOvr1PScratchVertex *src, const SVECTOR *source)
{
	float precise[3];
	if (NativeProjection_Enabled() && DrawLevelOvr1P_ClipPosition(precise, src, source))
	{
		const s16 vector[3] = {source->vx, source->vy, source->vz};
		NativeProjection_SetInput(slot, vector, precise);
	}
}

static NativeProjectionVertex LevelScreen_Clip(const struct DrawLevelOvr1PScratchVertex *src, const SVECTOR *source,
                                              s16 *xy, struct NativeQuadPoint *point)
{
	float position[3];
	DrawLevelOvr1P_ClipPosition(position, src, source);
	const int eye[3] = {source->vx, source->vy, source->vz};
	const double precise[3] = {position[0], position[1], position[2]};
	const NativeProjectionVertex v = ViewProjection_Screen(levelProjection.buffer, eye, precise).screen;
	CTR_GteStoreU32(xy, v.value);
	*point = (struct NativeQuadPoint){v.x, v.y, v.w};
	return v;
}

static void DrawLevelOvr1P_ProjectClipCorner(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *src,
                                             struct NativeQuadPoint *point)
{
	SVECTOR source;
	*dst = *src;
	DrawLevelOvr1P_GetClipRecordSourceVector(src, &source);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelScreen_Clip(src, &source, dst->posScreen, point);
		return;
	}
	CTR_GteLoadSV0(&source);
	DrawLevelOvr1P_LoadPreciseClipSource(0, src, &source);
	gte_rtps();
	ProjectedQuad_Capture(dst->posScreen, point, 2);
}

static s32 DrawLevelOvr1P_ProjectClipTriangle(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, struct NativeQuadPoint *points)
{
	SVECTOR source[3];
	for (int i = 0; i < 3; i++)
	{
		dst[i] = projected[indices[i]];
		DrawLevelOvr1P_GetClipRecordSourceVector(&projected[indices[i]], &source[i]);
	}
	if (g_config.renderer == RENDERER_NATIVE)
	{
		NativeProjectionVertex v[3];
		for (int i = 0; i < 3; i++)
		{
			v[i] = LevelScreen_Clip(&projected[indices[i]], &source[i], dst[i].posScreen, &points[i]);
		}
		return (s32)NativeProjection_Area(&v[0], &v[1], &v[2]);
	}
	CTR_GteLoadSV3(&source[0], &source[1], &source[2]);
	for (int i = 0; i < 3; i++)
	{
		DrawLevelOvr1P_LoadPreciseClipSource(i, &projected[indices[i]], &source[i]);
	}
	gte_rtpt();
	for (int i = 0; i < 3; i++)
	{
		ProjectedQuad_Capture(dst[i].posScreen, &points[i], i);
	}
	s32 nclip;
	gte_nclip();
	gte_stopz(&nclip);
	return nclip;
}

static int DrawLevelOvr1P_EmitNativeClip(struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *emit,
                                        const struct NativeQuadPoint *points, int count, u32 code, u32 uv0, u32 uv1)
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
		cmd->geometry.points[i] = points[corner];
		cmd->geometry.uv[i][0] = (u8)emit[corner].flags;
		cmd->geometry.uv[i][1] = (u8)(emit[corner].flags >> 8);
		memcpy(i ? cmd->colors[i - 1] : cmd->geometry.rgb, emit[corner].color_hi, 3);
	}
	DrawLevelOvr1P_AddRawPrimToOt(primMem, cmd, NativeCommand_Header(NATIVE_CLIPPED_WORDS), otEntry);
	primMem->cursor = cmd + 1;
	return 1;
}

static int Ovr226_800aac00_EmitClipRecordGT3(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record);

static int Ovr226_800aad44_EmitClipRecordGT4(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex emit[4];
	int emitIndices[4] = {0, 1, 2, 3};
	int fallbackIndices[3] = {indices[1], indices[3], indices[2]};

	// NOTE(aalhendi): Retail 0x800aad44 projects the fourth vertex only after
	// the first triangle survives the NCLIP/header fold.
	struct NativeQuadPoint points[len(emit)];
	s32 nclip = DrawLevelOvr1P_ProjectClipTriangle(emit, projected, indices, points);

	// NOTE(aalhendi): Retail GT4 helper 0x800aad44 falls back to the GT3 helper
	// with vertices 1/3/2 when the first triangle fails its NCLIP fold.
	if (!DrawLevelOvr1P_ShouldEmitClipRecordNclip(nclip, record))
	{
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, projected, fallbackIndices, record);
	}

	DrawLevelOvr1P_ProjectClipCorner(&emit[3], &projected[indices[3]], &points[3]);

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, emit, emitIndices))
	{
		return 1;
	}

	// NOTE(aalhendi): Retail relies on the 0x800aa848 per-record 0xd68 prim reserve.
	POLY_GT4 *prim = primMem->cursor;
	POLY_GT4 *nextPrim = prim + 1;
	u32 uv0 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[0], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0);
	u32 uv1 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[1], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1);
	u32 uv2 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[2], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2);
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x3e, 0x3c);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		return DrawLevelOvr1P_EmitNativeClip(primMem, otEntry, emit, points, len(emit), code, uv0, uv1);
	}
	DrawLevelOvr1P_WriteClipRecordGT4(prim, emit, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 12u << 24, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int Ovr226_800aac00_EmitClipRecordGT3(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex emit[3];
	int emitIndices[3] = {0, 1, 2};

	struct NativeQuadPoint points[len(emit)];
	s32 nclip = DrawLevelOvr1P_ProjectClipTriangle(emit, projected, indices, points);

	if (!DrawLevelOvr1P_ShouldEmitClipRecordNclip(nclip, record))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsProjectedTriOffscreen(pb, emit, emitIndices))
	{
		return 1;
	}

	// NOTE(aalhendi): Retail relies on the 0x800aa848 per-record 0xd68 prim reserve.
	POLY_GT3 *prim = primMem->cursor;
	POLY_GT3 *nextPrim = prim + 1;
	u32 uv0 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[0], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0);
	u32 uv1 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[1], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1);
	u32 uv2 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[2], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2);
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x36, 0x34);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		return DrawLevelOvr1P_EmitNativeClip(primMem, otEntry, emit, points, len(emit), code, uv0, uv1);
	}
	DrawLevelOvr1P_WriteClipRecordGT3(prim, emit, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 9u << 24, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static void DrawLevelOvr1P_StoreCurrentIrVector(s16 *out)
{
	// NOTE(aalhendi): Native reads PsyCross-backed GTE IR registers directly.
	out[0] = (s16)MFC2_S(9);
	out[1] = (s16)MFC2_S(10);
	out[2] = (s16)MFC2_S(11);
}

static void Ovr226_800aaad0_PrepareClipRecordDepthScratch(struct DrawLevelOvr1PScratchVertex *projected, s32 threshold)
{
	// NOTE(aalhendi): Retail 0x800aaad0..0x800aab00 doubles the transformed
	// IR vector with MIPS `sll 1` wrap semantics and stores sourceZ-threshold.
	projected->posScreen[0] = DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[0]);
	projected->posScreen[1] = DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[1]);
	projected->depth = (u16)DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[2]);
	DrawLevelOvr1P_SetClipRecordSourceDelta(projected, (s16)((s32)projected->pos[2] - threshold));

	if (NativeProjection_Enabled())
	{
		// The doubled-space source needs an exact position too, or a re-projected
		// near-plane corner cannot meet the unclipped polygons beside it. The
		// doubling wraps, so only take this path where it did not.
		const s16 doubled[3] = {projected->posScreen[0], projected->posScreen[1], (s16)projected->depth};
		float view[3];
		int wrapped = 0;

		for (s32 axisIndex = 0; axisIndex < 3; axisIndex++)
		{
			wrapped |= (s32)doubled[axisIndex] != (s32)projected->pos[axisIndex] * 2;
		}

		if (!wrapped && LevelPositions_Get(&projected->pos[0], &projected->pos[0], view))
		{
			view[0] *= 2.0f;
			view[1] *= 2.0f;
			view[2] *= 2.0f;
			LevelPositions_Set(&projected->posScreen[0], doubled, view);
		}
		else
		{
			LevelPositions_Clear(&projected->posScreen[0]);
		}
	}
}

static void Ovr226_800aa858_ProjectClipRecordRawVertex(struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecordVertex *src)
{
	s16 ir[3];

	projected->flags = src->flags;
	DrawLevelOvr1P_CopyColorWord(projected->color_hi, src->color_hi);
	// The output position is overwritten by the transform. Load the source directly.
	if (g_config.renderer == RENDERER_NATIVE)
	{
		float exact[3], view[3];
		double precise[3];
		int eye[3];
		LevelPositions_Get(src->pos, src->pos, exact);
		LevelProjection_View(src->pos, exact, eye, precise);
		for (int i = 0; i < 3; i++)
		{
			projected->pos[i] = eye[i] < INT16_MIN ? INT16_MIN : eye[i] > INT16_MAX ? INT16_MAX : eye[i];
			view[i] = (float)precise[i];
		}
		LevelPositions_Set(projected->pos, projected->pos, view);
		return;
	}
	CTR_GteLoadS16TripletV0(src->pos);
	DrawLevelOvr1P_LoadPreciseV0(src->pos);
	// NOTE(aalhendi): Retail 0x800aa86c/0x800aa8b0/0x800aa8e8/0x800aaee4
	// uses LLV0BK for this source-vector transform.
	gte_llv0bk_b();
	DrawLevelOvr1P_StoreCurrentIrVector(ir);

	projected->pos[0] = ir[0];
	projected->pos[1] = ir[1];
	projected->pos[2] = ir[2];

	if (NativeProjection_Enabled())
	{
		// Exact view-space position, so re-projected corners of a clipped polygon
		// still meet the unclipped polygons around it.
		float view[3];

		if (NativeProjection_GetMvmvaResult(ir, view))
		{
			LevelPositions_Set(&projected->pos[0], ir, view);
		}
		else
		{
			LevelPositions_Clear(&projected->pos[0]);
		}
	}
}

static void DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	s32 threshold = DrawLevelOvr1P_GetDepthClipThreshold();

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		Ovr226_800aaad0_PrepareClipRecordDepthScratch(&projected[vertexIndex], threshold);
	}
}

static u32 DrawLevelOvr1P_GetClipRecordProjectedNearMask(const struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	static const u32 bits[4] = {0x4, 0x8, 0x10, 0x20};
	u32 mask = 0;

	for (s32 bitIndex = 0; bitIndex < count; bitIndex++)
	{
		if (DrawLevelOvr1P_IsClipByteSet(projected[bitIndex].color_hi[3]))
		{
			mask |= bits[bitIndex];
		}
	}

	return mask;
}

static void DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		projected[vertexIndex].color_hi[3] = 0;
	}
}

static void Ovr226_800aab00_InterpolateClipRecordVertex(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *inside,
                                                        const struct DrawLevelOvr1PScratchVertex *outside)
{
	const u8 *insideUv = (const u8 *)&inside->flags;
	const u8 *outsideUv = (const u8 *)&outside->flags;
	u8 *dstUv = (u8 *)&dst->flags;
	s32 threshold = DrawLevelOvr1P_GetDepthClipThreshold();
	s32 denom = (s16)outside->depth - (s16)inside->depth;
	s32 factor = DrawLevelOvr1P_ShiftLeft16Wrap(threshold - (s32)(s16)inside->depth) / denom;

	// NOTE(aalhendi): Retail 0x800aab00..0x800aac00 writes only offsets
	// 0x00, 0x02, and bytes 0x06..0x0a. Offset 0x04 and source delta 0x12
	// are preseeded by 0x800aa7f8.
	dst->pos[0] = DrawLevelOvr1P_LerpS16_16(inside->posScreen[0], outside->posScreen[0], factor);
	dst->pos[1] = DrawLevelOvr1P_LerpS16_16(inside->posScreen[1], outside->posScreen[1], factor);
	dstUv[0] = DrawLevelOvr1P_LerpU8_16(insideUv[0], outsideUv[0], factor);
	dstUv[1] = DrawLevelOvr1P_LerpU8_16(insideUv[1], outsideUv[1], factor);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dst->color_hi[colorChannel] = DrawLevelOvr1P_LerpU8_16(inside->color_hi[colorChannel], outside->color_hi[colorChannel], factor);
	}

	if (NativeProjection_Enabled())
	{
		// Interpolate the exact positions in that same doubled space, or the
		// clipped vertex lands on a different edge than the polygon it continues.
		const s16 insideDoubled[3] = {inside->posScreen[0], inside->posScreen[1], (s16)inside->depth};
		const s16 outsideDoubled[3] = {outside->posScreen[0], outside->posScreen[1], (s16)outside->depth};
		float in[3];
		float out[3];

		LevelPositions_Get(&inside->posScreen[0], insideDoubled, in);
		LevelPositions_Get(&outside->posScreen[0], outsideDoubled, out);
		if (out[2] != in[2])
		{
			const float t = ((float)threshold - in[2]) / (out[2] - in[2]);
			const float clipped[3] = {in[0] + (out[0] - in[0]) * t, in[1] + (out[1] - in[1]) * t, (float)dst->pos[2]};

			LevelPositions_Set(&dst->pos[0], &dst->pos[0], clipped);
		}
		else
		{
			LevelPositions_Clear(&dst->pos[0]);
		}
	}
}

static u32 DrawLevelOvr1P_GetClipRecordJumpAddress(int count, u32 nearMask)
{
	u32 tableOffset = count == 4 ? DRAW_LEVEL_OVR1P_GT4_CLIP_RECORD_JUMP_TABLE_OFFSET : DRAW_LEVEL_OVR1P_GT3_CLIP_RECORD_JUMP_TABLE_OFFSET;

	return *CTR_SCRATCHPAD_PTR(u32, tableOffset + (int)nearMask);
}

static int Ovr226_800aa96c_DispatchGT3ClipRecordLabel(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, struct DrawLevelOvr1PScratchVertex *work,
                                                      const struct DrawLevelOvr1PClipRecord *record, u32 handlerAddress)
{
	int indices[4];

	// NOTE(aalhendi): Retail 0x800aa96c..0x800aaad0 jump labels branch back to
	// 0x800aa848 after advancing the clipped-record cursor by 0x30.
	//  Work records live at retail scratch 0x1b4/0x1c8/0x1dc/0x204/0x218.
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_NONE:
	{
		int tri[3] = {0, 1, 2};
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, tri, record);
	}
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		indices[0] = 1;
		indices[1] = 2;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		indices[0] = 2;
		indices[1] = 0;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		indices[0] = 2;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		indices[0] = 0;
		indices[1] = 1;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		indices[0] = 1;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		indices[0] = 0;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_ALL:
		return 1;
	default:
		return 1;
	}
}

static int DrawLevelOvr1P_EmitClipRecordGT3Table(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *work = DrawLevelOvr1P_GetClipRecordWorkspace();

	if (work != projected)
	{
		work[0] = projected[0];
		work[1] = projected[1];
		work[2] = projected[2];
	}

	// NOTE(aalhendi): Retail 0x800aa934..0x800aa968 reads the projected
	// scratch near bytes to select the GT3 table, then clears those bytes.
	u32 nearMask = DrawLevelOvr1P_GetClipRecordProjectedNearMask(work, 3);
	DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(work, 3);
	u32 handlerAddress = DrawLevelOvr1P_GetClipRecordJumpAddress(3, nearMask);

	return Ovr226_800aa96c_DispatchGT3ClipRecordLabel(pb, primMem, otEntry, work, record, handlerAddress);
}

static int DrawLevelOvr1P_EmitClipRecordTableTri(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *work,
                                                 const struct DrawLevelOvr1PClipRecord *record, int a, int b, int c)
{
	int indices[3] = {a, b, c};

	return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
}

static int DrawLevelOvr1P_EmitClipRecordTableQuad(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *work,
                                                  const struct DrawLevelOvr1PClipRecord *record, int a, int b, int c, int d)
{
	int indices[4] = {a, b, c, d};

	return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
}

static int Ovr226_800aaf70_DispatchGT4ClipRecordLabel(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, struct DrawLevelOvr1PScratchVertex *work,
                                                      const struct DrawLevelOvr1PClipRecord *record, u32 handlerAddress)
{
	// NOTE(aalhendi): Retail 0x800aaf70..0x800ab3d4 jump labels branch back to
	// 0x800aa848 after advancing the clipped-record cursor by 0x3c.
	//  Work records live at retail scratch 0x1b4..0x22c.
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_NONE:
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 2, 3);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 2, 1))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 3, 2, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 0, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 3, 2, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 2, 6, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[3], &work[2]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 3, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[3], &work[2]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 1, 5, 4))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 3, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 5, 4))
		{
			return 0;
		}
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[3], &work[1]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[3], &work[2]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[3]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 1, 2))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 1, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5))
		{
			return 0;
		}
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[3]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 2, 5, 4))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 0, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[2], &work[0]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 4, 2, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[1], &work[3]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 1, 6, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[1], &work[3]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 4, 1, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_ALL:
		return Ovr226_800ab3d4_EmptyGT4ClipRecordLabel();
	default:
		return 1;
	}
}

static int DrawLevelOvr1P_EmitClipRecordGT4Table(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *work = DrawLevelOvr1P_GetClipRecordWorkspace();

	if (work != projected)
	{
		work[0] = projected[0];
		work[1] = projected[1];
		work[2] = projected[2];
		work[3] = projected[3];
	}

	// NOTE(aalhendi): Retail 0x800aaf28..0x800aaf6c mirrors the GT3 path for
	// GT4 records, including the table-select clear of the source near bytes.
	u32 nearMask = DrawLevelOvr1P_GetClipRecordProjectedNearMask(work, 4);
	DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(work, 4);
	u32 handlerAddress = DrawLevelOvr1P_GetClipRecordJumpAddress(4, nearMask);

	return Ovr226_800aaf70_DispatchGT4ClipRecordLabel(pb, primMem, otEntry, work, record, handlerAddress);
}

static int Ovr226_800aaed4_ProjectFourthClipRecordAndDispatchGT4(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                                 const struct DrawLevelOvr1PClipRecord *record)
{
	u32 *otEntry = (u32 *)(u32)record->otEntry;

	Ovr226_800aa858_ProjectClipRecordRawVertex(&projected[3], &record->vertex[3]);
	DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(projected, 4);

	// NOTE(aalhendi): Retail 0x800aaf28..0x800aaf6c dispatches through scratch
	// 0x260; native keeps the handler bodies as C cases keyed by the copied
	// retail addresses.
	return DrawLevelOvr1P_EmitClipRecordGT4Table(pb, primMem, otEntry, projected, record);
}

static int DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(const struct PrimMem *primMem);

static int Ovr226_800aa848_ProjectFirstThreeClipRecordsAndDispatch(struct PushBuffer *pb, struct PrimMem *primMem,
                                                                   const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetClipRecordWorkspace();
	u32 header = record->header;

	// NOTE(aalhendi): Retail 0x800aa848 preflights primMem->end against
	// curr+0xd68 before each clipped record.
	if (!DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(primMem))
	{
		return 0;
	}

	DrawLevelOvr1P_SetClipRecordPageScratch(record);

	for (s32 vertexIndex = 0; vertexIndex < 3; vertexIndex++)
	{
		Ovr226_800aa858_ProjectClipRecordRawVertex(&projected[vertexIndex], &record->vertex[vertexIndex]);
	}

	// NOTE(aalhendi): Retail delay-slot stores the clipped-record header at
	// scratch 0x7c before selecting the GT3/GT4 consumer path.
	DrawLevelOvr1P_Scratch()->drawOrderOrHeader = header;

	if ((header & 1) != 0)
	{
		return Ovr226_800aaed4_ProjectFourthClipRecordAndDispatchGT4(pb, primMem, projected, record);
	}

	DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(projected, 3);
	// NOTE(aalhendi): Retail 0x800aa934..0x800aa968 dispatches through scratch
	// 0x240; native keeps the handler bodies as C cases keyed by copied addresses.
	return DrawLevelOvr1P_EmitClipRecordGT3Table(pb, primMem, (u32 *)(u32)record->otEntry, projected, record);
}

static void DrawLevelOvr1P_LoadView(const struct PushBuffer *pb, int bank)
{
	const MATRIX *matrix = &pb->matrix_ViewProj;
	NativeProjection_LoadTransform(matrix, &matrix->m[0][0], matrix->t, bank);
	NativeProjection_LoadTransform(matrix, &matrix->m[0][0], matrix->t, bank + 4);
}

static int Ovr226_800aa790_TerminalPreamble(struct PushBuffer *pb, const u8 *cursor, const u8 *end)
{
	s16 threshold = (s16)(((u32)pb->distanceToScreen_PREV >> 1) + 1);

	// NOTE(aalhendi): Retail saves the terminal call return address at scratch
	// 0x2a0 before the empty-queue branch. Native models the scratch side
	// effect with the retail return PC; the host ABI owns the real return.
	*DrawLevelOvr1P_TerminalReturnPcScratch() = DRAW_LEVEL_OVR_RETAIL_LABEL_TERMINAL_RETURN;

	if (cursor == end)
	{
		return 0;
	}


	// NOTE(aalhendi): Retail 0x800aa7f8 mirrors the clip threshold into the
	// temporary vertices used by the 0x800aab00 interpolation helper.
	for (s32 vertexIndex = 0; vertexIndex < 3; vertexIndex++)
	{
		struct DrawLevelOvr1PScratchVertex *vertex = DrawLevelOvr1P_TerminalClipVertex(vertexIndex);

		vertex->pos[2] = threshold;
		vertex->clipNear = 0;
	}
	DrawLevelOvr1P_Scratch()->clipWindowPacked = DrawLevelOvr1P_ReadWord(&pb->rect, 4);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Begin(pb, CameraView_Projection(pb));
		return 1;
	}

	for (s32 controlWordIndex = 0; controlWordIndex < 8; controlWordIndex++)
	{
		CTC2(DrawLevelOvr1P_ReadWord(&pb->matrix_ViewProj, controlWordIndex * 4), 8 + controlWordIndex);
	}

	DrawLevelOvr1P_LoadView(pb, 1);

	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);
	CTC2(0x1000, 0);
	CTC2(0, 1);
	CTC2(0x1000, 2);
	CTC2(0, 3);
	CTC2(0x1000, 4);
	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);
	NativeGte_BeginLevelView();

	return 1;
}

static int DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(const struct PrimMem *primMem)
{
	return (u8 *)primMem->cursor + DRAW_LEVEL_OVR1P_CLIP_RECORD_PRIM_RESERVE + sDrawLevelOvr1P_PrimReserveBias <= (u8 *)primMem->end;
}

static int DrawLevelOvr1P_HasBucketPrimReserve(const struct PrimMem *primMem, u32 reserve)
{
	u8 *curr = primMem->cursor;
	u8 *end = primMem->end;

	return curr <= end && (u32)(reserve + sDrawLevelOvr1P_PrimReserveBias) <= (u32)(end - curr);
}

static void DrawLevelOvr1P_SetPrimReserveBias(u32 bias)
{
	sDrawLevelOvr1P_PrimReserveBias = bias;
}

static void DrawLevelOvr1P_SetListHandlersSeedRenderedCursor(int enabled)
{
	sDrawLevelOvr1P_ListHandlersSeedRenderedCursor = enabled;
}

static int DrawLevelOvr1P_ConsumeClipRecords(struct PushBuffer *pb, struct PrimMem *primMem)
{
	u8 *start = DrawLevelOvr1P_GetClipRecordStart();
	u8 *cursor = start;
	u8 *end = DrawLevelOvr1P_GetClipRecordCursor();
	u8 *bufferEnd = DrawLevelOvr1P_GetClipRecordEnd();

	// Taken before the cursor is rewound below, so it is the frame's whole peak.
	if (start != NULL && bufferEnd != NULL && end != NULL && cursor >= start && end >= cursor && end <= bufferEnd)
	{
		NativeMemTrack_Observe(NATIVE_MEMTRACK_CLIP_RECORDS, (u32)(end - start), (u32)(bufferEnd - start));
	}

	if (start == NULL || end == NULL || bufferEnd == NULL)
	{
		return 1;
	}

	if (end < start || end > bufferEnd)
	{
		DrawLevelOvr1P_SetClipRecordCursor(start);
		return 1;
	}

	if (!Ovr226_800aa790_TerminalPreamble(pb, cursor, end))
	{
		return 1;
	}

	while (cursor < end)
	{
		struct DrawLevelOvr1PClipRecord *record = (struct DrawLevelOvr1PClipRecord *)cursor;
		int count = (record->header & 1) != 0 ? 4 : 3;
		u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);

		if (recordSize > (u32)(end - cursor))
		{
			break;
		}

		if (!Ovr226_800aa848_ProjectFirstThreeClipRecordsAndDispatch(pb, primMem, record))
		{
			return 0;
		}

		cursor += recordSize;
	}

	DrawLevelOvr1P_SetClipRecordCursor(start);
	return 1;
}

static int DrawLevelOvr1P_SelectDirectBit(s32 nclipResult, u32 tableWord, u32 drawOrderLow, int negateResult, u32 directBit)
{
	u32 resultBits;

	if (nclipResult == 0)
	{
		resultBits = 0;
	}
	else if (negateResult)
	{
		resultBits = (0u - (u32)nclipResult) ^ tableWord;
	}
	else
	{
		resultBits = (u32)nclipResult ^ tableWord;
	}

	if ((s32)(resultBits | drawOrderLow) < 0)
	{
		return directBit;
	}

	return 0;
}

static u32 DrawLevelOvr1P_SelectDirectMask(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                           u32 tableWord, u32 allowedMask)
{
	int primaryIndices[3] = {indices[0], indices[1], indices[2]};
	int secondaryNclipIndices[3] = {indices[3], indices[1], indices[2]};
	u32 drawOrderLow = DrawLevelOvr1P_GetActiveDrawOrderLow();
	u32 directMask;

	// NOTE(aalhendi): Retail derives direct offsets 4/8 from the GTE NCLIP
	// sign folded with scratch 0x7c and the selected scratch table word.
	(void)block;
	directMask = DrawLevelOvr1P_SelectDirectBit(DrawLevelOvr1P_NclipProjected(projected, primaryIndices), tableWord, drawOrderLow, 1,
	                                            DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY);
	directMask |= DrawLevelOvr1P_SelectDirectBit(DrawLevelOvr1P_NclipProjected(projected, secondaryNclipIndices), tableWord, drawOrderLow, 0,
	                                             DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY);

	return directMask & allowedMask;
}

static u32 DrawLevelOvr1P_SelectAndStoreDirectMask(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                   u32 tableWord, u32 allowedMask)
{
	u32 directMask = DrawLevelOvr1P_SelectDirectMask(block, projected, indices, tableWord, allowedMask);

	DrawLevelOvr1P_Scratch()->directMask = directMask;
	return directMask;
}

static int Ovr226_800a18c0_FullDynamicRecursiveGate(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask,
                                                    struct DrawLevelOvr1PFullDynamicRecursiveGate *gate)
{
	u32 tableWord = DrawLevelOvr1P_Scratch()->selected4x1TableWord;

	gate->directMask = 0;
	gate->forceDirect = 0;
	DrawLevelOvr1P_Scratch()->directMask = allowedMask;

	if (DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(projected, indices, 4))
	{
		return 0;
	}

	gate->directMask = DrawLevelOvr1P_SelectDirectMask(NULL, projected, indices, tableWord, allowedMask);
	DrawLevelOvr1P_Scratch()->directMask = gate->directMask;
	if (gate->directMask == 0)
	{
		return 0;
	}

	gate->forceDirect = projected == CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET);

	return 1;
}

static u32 DrawLevelOvr1P_GetDirectHandlerAddress(u32 directMask)
{
	if (directMask == 0)
	{
		return 0;
	}

	return *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_HANDLER_TABLE_OFFSET + (int)directMask);
}

static int DrawLevelOvr1P_EmitPreparedProjectedTriDirectCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                 int otIndexOverride, int primCodeOverride);
static int DrawLevelOvr1P_EmitSignedClipProjectedTriDirectAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                               int otIndexOverride, int primCodeOverride);
static int DrawLevelOvr1P_EmitNonzeroClipProjectedQuadDirectAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                 int otIndexOverride, int primCodeOverride);
static int DrawLevelOvr1P_EmitPreparedProjectedQuadDirectCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                  const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                  const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                  int otIndexOverride, int primCodeOverride);
static int DrawLevelOvr1P_EmitPreparedProjectedDirectMaskRawAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, u32 directMask, int otIndexOverride);
static int DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                              const struct TextureLayout *texture, u32 directMask, int writeClipBytes, int waterRenderedDirect,
                                                              int otIndexOverride);

static int DrawLevelOvr1P_IsRawListDirectHandlerAddress(u32 handlerAddress)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4:
		return 1;
	default:
		return 0;
	}
}

static int DrawLevelOvr1P_IsSignedClipTerminalTriHandlerAddress(u32 handlerAddress)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND:
		return 1;
	default:
		return 0;
	}
}

static int DrawLevelOvr1P_IsNonzeroClipTerminalQuadHandlerAddress(u32 handlerAddress)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4:
		return 1;
	default:
		return 0;
	}
}

static int DrawLevelOvr1P_IsTargetGridTerminalHandlerAddress(u32 handlerAddress)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4:
		return 1;
	default:
		return 0;
	}
}

static int DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                              const struct TextureLayout *texture, u32 directMask, int writeClipBytes, int waterRenderedDirect,
                                                              int otIndexOverride)
{
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress == 0)
	{
		return 1;
	}

	// NOTE(aalhendi): Retail list-bucket direct handlers outside the target
	// grid terminal family are raw packet writers after the caller's
	// cull/direct-mask checks. The target family keeps local terminal clip
	// checks even though list-projected clip bytes normally make them inert.
	if (writeClipBytes == DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST && !waterRenderedDirect && DrawLevelOvr1P_IsRawListDirectHandlerAddress(handlerAddress) &&
	    !DrawLevelOvr1P_IsTargetGridTerminalHandlerAddress(handlerAddress))
	{
		return DrawLevelOvr1P_EmitPreparedProjectedDirectMaskRawAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, otIndexOverride);
	}

	// NOTE(aalhendi): Retail direct table offsets 4/8/12 map to GT3 primary,
	// GT3 secondary, and GT4 handlers through the copied setup1 scratch slot.
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY:
	{
		int triIndices[3] = {indices[0], indices[1], indices[2]};
		int primCodeOverride = (handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226 ||
		                        handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_226)
		                           ? 0x36
		                           : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO;

		if (DrawLevelOvr1P_IsSignedClipTerminalTriHandlerAddress(handlerAddress))
		{
			return DrawLevelOvr1P_EmitSignedClipProjectedTriDirectAtOt(pb, primMem, block, projected, triIndices, faceIndex, texture, writeClipBytes,
			                                                           waterRenderedDirect, otIndexOverride, primCodeOverride);
		}

		return DrawLevelOvr1P_EmitPreparedProjectedTriDirectCodeAtOt(pb, primMem, block, projected, triIndices, faceIndex, texture, writeClipBytes,
		                                                             waterRenderedDirect, otIndexOverride, primCodeOverride);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND:
	{
		int triIndices[3] = {indices[1], indices[3], indices[2]};
		int primCodeOverride = (handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226 ||
		                        handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_226)
		                           ? 0x36
		                           : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO;

		if (DrawLevelOvr1P_IsSignedClipTerminalTriHandlerAddress(handlerAddress))
		{
			return DrawLevelOvr1P_EmitSignedClipProjectedTriDirectAtOt(pb, primMem, block, projected, triIndices, faceIndex, texture, writeClipBytes,
			                                                           waterRenderedDirect, otIndexOverride, primCodeOverride);
		}

		return DrawLevelOvr1P_EmitPreparedProjectedTriDirectCodeAtOt(pb, primMem, block, projected, triIndices, faceIndex, texture, writeClipBytes,
		                                                             waterRenderedDirect, otIndexOverride, primCodeOverride);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4:
	{
		int primCodeOverride = (handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226 ||
		                        handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_226)
		                           ? 0x3e
		                           : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO;

		if (DrawLevelOvr1P_IsNonzeroClipTerminalQuadHandlerAddress(handlerAddress))
		{
			return DrawLevelOvr1P_EmitNonzeroClipProjectedQuadDirectAtOt(pb, primMem, block, projected, indices, faceIndex, texture, writeClipBytes,
			                                                             waterRenderedDirect, otIndexOverride, primCodeOverride);
		}

		return DrawLevelOvr1P_EmitPreparedProjectedQuadDirectCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture, writeClipBytes,
		                                                              waterRenderedDirect, otIndexOverride, primCodeOverride);
	}

	default:
		return 1;
	}
}

static int DrawLevelOvr1P_EmitPreparedProjectedDirectMaskRawAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, u32 directMask, int otIndexOverride)
{
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress == 0)
	{
		return 1;
	}

	// NOTE(aalhendi): List direct helpers trust the caller's
	// offscreen/direct/near decisions and write raw packets.
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY:
	{
		int triIndices[3] = {indices[0], indices[1], indices[2]};

		return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(
		    pb, primMem, block, projected, triIndices, faceIndex, texture, DrawLevelOvr1P_GetProjectedTriMaxDepth(projected, triIndices), otIndexOverride,
		    handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226 ? 0x36 : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND:
	{
		int triIndices[3] = {indices[1], indices[3], indices[2]};

		return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(
		    pb, primMem, block, projected, triIndices, faceIndex, texture, DrawLevelOvr1P_GetProjectedTriMaxDepth(projected, triIndices), otIndexOverride,
		    handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226 ? 0x36 : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4:
		return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(
		    pb, primMem, block, projected, indices, faceIndex, texture, DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices), otIndexOverride,
		    handlerAddress == DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226 ? 0x3e : DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);

	default:
		return DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask,
		                                                          DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST, 0, otIndexOverride);
	}
}

static int DrawLevelOvr1P_EmitPreparedProjectedTriDirectCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                 int otIndexOverride, int primCodeOverride)
{
	(void)writeClipBytes;
	(void)waterRenderedDirect;

	// NOTE(aalhendi): Retail GT3 direct helpers use `bltz` on clip bytes that
	// the rendered/list projection paths store as 0/1, so GT3 stays direct here.
	// Terminal direct handlers write raw packets after the caller-side cull.

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture,
	                                                          DrawLevelOvr1P_GetProjectedTriMaxDepth(projected, indices), otIndexOverride, primCodeOverride);
}

static int DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	int value = (s8)projected[indices[0]].clipHalfNear;

	for (s32 vertexIndex = 1; vertexIndex < count; vertexIndex++)
	{
		value &= (s8)projected[indices[vertexIndex]].clipHalfNear;
	}

	return value < 0;
}

static int DrawLevelOvr1P_HasProjectedVertexNearSigned(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	int value = 0;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		value |= (s8)projected[indices[vertexIndex]].clipNear;
	}

	return value < 0;
}

static int DrawLevelOvr1P_EmitSignedClipProjectedTriDirectAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                               int otIndexOverride, int primCodeOverride)
{
	(void)writeClipBytes;

	// NOTE(aalhendi): Retail rendered/water GT3 terminals use signed `bltz`
	// gates; current projection bytes are 0/1, so these are normally inert.
	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, indices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, indices, 3))
	{
		if (waterRenderedDirect)
		{
			return DrawLevelOvr1P_WriteWaterRenderedClippedRecordAtOt(pb, block, projected, indices, 3, faceIndex, otIndexOverride);
		}

		return DrawLevelOvr1P_WriteRenderedClippedRecordAtOt(pb, block, projected, indices, 3, faceIndex, texture, otIndexOverride);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture,
	                                                          DrawLevelOvr1P_GetProjectedTriMaxDepth(projected, indices), otIndexOverride, primCodeOverride);
}

static int DrawLevelOvr1P_EmitNonzeroClipProjectedQuadDirectAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                 int otIndexOverride, int primCodeOverride)
{
	(void)writeClipBytes;

	// NOTE(aalhendi): Retail rendered/water GT4 terminals use `bnez` gates at
	// the terminal labels before raw packet or clipped-record emission.
	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		if (waterRenderedDirect)
		{
			return DrawLevelOvr1P_WriteWaterRenderedClippedRecordAtOt(pb, block, projected, indices, 4, faceIndex, otIndexOverride);
		}

		return DrawLevelOvr1P_WriteRenderedClippedRecordAtOt(pb, block, projected, indices, 4, faceIndex, texture, otIndexOverride);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture,
	                                                           DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices), otIndexOverride, primCodeOverride);
}

static int DrawLevelOvr1P_EmitPreparedProjectedQuadDirectCodeAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                  const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                  const struct TextureLayout *texture, int writeClipBytes, int waterRenderedDirect,
                                                                  int otIndexOverride, int primCodeOverride)
{
	// NOTE(aalhendi): Retail terminal GT4 helpers consume the current scratch
	// 0x80 clipped-record header; selector/rendered owners refresh it before
	// dispatch, while copied recursive helpers inherit it unchanged.
	if (writeClipBytes)
	{
		if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
		{
			return 1;
		}

		if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
		{
			if (waterRenderedDirect)
			{
				return DrawLevelOvr1P_WriteWaterRenderedClippedRecordAtOt(pb, block, projected, indices, 4, faceIndex, otIndexOverride);
			}

			return DrawLevelOvr1P_WriteRenderedClippedRecordAtOt(pb, block, projected, indices, 4, faceIndex, texture, otIndexOverride);
		}
	}

	// NOTE(aalhendi): Retail GT4 terminal direct handlers have no second
	// screen-space cull after the caller-side direct-mask reduction.
	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture,
	                                                           DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices), otIndexOverride, primCodeOverride);
}

static u32 DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(u32 nearMask, int writeClipBytes)
{
	u32 tableIndex = (nearMask >> 2) - 1;

	if (tableIndex >= 15)
	{
		return writeClipBytes ? DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_HELPER_DEFAULT : DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_HELPER_DEFAULT;
	}

	return *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_NEAR_SUBDIVISION_HANDLER_TABLE_OFFSET + (int)(tableIndex * sizeof(u32)));
}

static int DrawLevelOvr1P_GetNearSubdivisionTableSlot(u32 nearMask)
{
	u32 tableIndex = (nearMask >> 2) - 1;

	if (tableIndex >= 15)
	{
		return 5;
	}

	return (int)tableIndex;
}

static void DrawLevelOvr1P_SetPreviousRecursiveHandler(u32 handlerAddress)
{
	// NOTE(aalhendi): Retail stores the active recursive handler immediately
	// before jumping through the copied setup0 scratch table.
	DrawLevelOvr1P_Scratch()->previousDirectHandlerAddress = handlerAddress;
}

static struct DrawLevelOvr1PScratchVertex *DrawLevelOvr1P_GetSubdivisionFrame(int depth)
{
	subdivision.grid = NULL;
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex,
	                          DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET + ((depth + 1) * DRAW_LEVEL_OVR1P_RECURSION_FRAME_SIZE));
}

static void DrawLevelOvr1P_BuildGridSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                     const int *indices, int writeClipBytes);
static void DrawLevelOvr1P_BuildGridSubdivisionFrame4x4(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                        const int *indices, int writeClipBytes);

static int DrawLevelOvr1P_EmitDeepestProjectedDirectStoredMaskAtOt(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                   const struct TextureLayout *texture, u32 directMask, int writeClipBytes, int otIndexOverride)
{
	DrawLevelOvr1P_Scratch()->directMask = directMask;
	u32 directHandlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);
	if (directHandlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, directHandlerAddress);
	}

	int result = DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, writeClipBytes, 0,
	                                                                otIndexOverride);

	// NOTE(aalhendi): Retail deepest-frame dispatch restores saved UV scratch
	// after jumping through the current direct table mask.
	DrawLevelOvr1P_RestoreProjectedUvScratch();

	return result;
}

static int DrawLevelOvr1P_DispatchCopiedGridNear(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, u32 nearMask, int depth, int writeClipBytes, u32 allowedMask,
                                                 int inheritedOtIndex);

static int DrawLevelOvr1P_DispatchCopiedGridRenderedNearBranch(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, int depth, int writeClipBytes, int inheritedOtIndex)
{
	const u32 directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;

	DrawLevelOvr1P_Scratch()->directMask = directMask;

	// NOTE(aalhendi): Retail 0x800a8360/0x800a9f80 enters the deepest
	// handler from frame 0x324 before selecting another near child.
	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_EmitDeepestProjectedDirectStoredMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, writeClipBytes,
		                                                               inheritedOtIndex);
	}

	u32 nearMask = DrawLevelOvr1P_GetProjectedCopiedGridNearMask(projected, indices);
	if (nearMask != 0)
	{
		return DrawLevelOvr1P_DispatchCopiedGridNear(pb, primMem, block, projected, indices, faceIndex, texture, nearMask, depth, writeClipBytes, directMask,
		                                             inheritedOtIndex);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, writeClipBytes, 0,
	                                                          inheritedOtIndex);
}

static int DrawLevelOvr1P_CopiedGridDirectPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, int writeClipBytes, u32 allowedMask, int inheritedOtIndex)
{
	u32 directMask;

	// NOTE(aalhendi): Retail 0x800a82a0/0x800a9ec0 stores caller t2 before
	// packed-SXY/offscreen and NCLIP reduce it to the surviving direct mask.
	// List/default 0x800a7588/0x800a91a8 use this same branch shape.
	DrawLevelOvr1P_Scratch()->directMask = allowedMask;

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, projected, indices))
	{
		return 1;
	}

	// NOTE(aalhendi): Retail projected-grid helpers reduce scratch 0x70 before
	// near recursion, so child dispatch only sees the surviving direct cases.
	directMask = DrawLevelOvr1P_SelectAndStoreDirectMask(block, projected, indices, DrawLevelOvr1P_Scratch()->selected4x1TableWord, allowedMask);
	if (directMask == 0)
	{
		return 1;
	}

	// NOTE(aalhendi): The shared retail helper uses the deepest-frame direct
	// path for frame 0x324 even when no further near child is selected.
	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_EmitDeepestProjectedDirectStoredMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, writeClipBytes,
		                                                               inheritedOtIndex);
	}

	u32 nearMask = DrawLevelOvr1P_GetProjectedCopiedGridNearMask(projected, indices);
	if (nearMask != 0)
	{
		return DrawLevelOvr1P_DispatchCopiedGridNear(pb, primMem, block, projected, indices, faceIndex, texture, nearMask, depth, writeClipBytes, directMask,
		                                             inheritedOtIndex);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedDirectMaskAtOt(pb, primMem, block, projected, indices, faceIndex, texture, directMask, writeClipBytes, 0,
	                                                          inheritedOtIndex);
}

static int DrawLevelOvr1P_DispatchCopiedGridFace(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, int depth, int writeClipBytes, u32 allowedMask, int inheritedOtIndex)
{
	// NOTE(aalhendi): The branch-level retail split is modeled here:
	// 0x800a7588/0x800a91a8 skip clip bytes, while 0x800a825c/0x800a9e7c
	// test bytes 0x13/0x12 before the shared direct/near path.
	// Refreshed objdump 2026-06-01 checked the deepest branch handoff and the
	// non-deepest near continuations at 0x800a78a8/0x800a861c/0x800a94c8/0x800aa23c.
	// NOTE(aalhendi): Copied recursive/default grid helpers preserve inherited
	// UV/texture state. Texture-slot selection belongs to the selector entries
	// before this path, such as retail 0x800a7668, 0x800a8380, and 0x800a9fa0.
	if (writeClipBytes && DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	// NOTE(aalhendi): Rendered helpers branch on clip bytes before direct-mask
	// reduction. The clipped-record header scratch word is inherited here.
	if (writeClipBytes && DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return DrawLevelOvr1P_DispatchCopiedGridRenderedNearBranch(pb, primMem, block, projected, indices, faceIndex, texture, depth, writeClipBytes,
		                                                           inheritedOtIndex);
	}

	return DrawLevelOvr1P_CopiedGridDirectPreflight(pb, primMem, block, projected, indices, faceIndex, texture, depth, writeClipBytes, allowedMask,
	                                                inheritedOtIndex);
}

static int DrawLevelOvr1P_EmitProjectedGridFace(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                const struct TextureLayout *texture, int depth, int writeClipBytes, u32 allowedMask, int inheritedOtIndex)
{
	return DrawLevelOvr1P_DispatchCopiedGridFace(pb, primMem, block, projected, indices, faceIndex, texture, depth, writeClipBytes, allowedMask,
	                                             inheritedOtIndex);
}

static int DrawLevelOvr1P_IsDeepestSubdivisionFrame(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return projected == CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET);
}

static int DrawLevelOvr1P_HandlerUsesDeepestCompactGrid(u32 handlerAddress)
{
	// NOTE(aalhendi): Only the 0x60 generic-grid helper families branch from
	// scratch frame 0x324 back to the compact topology labels.
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_HELPER_DEFAULT:
		return 1;

	default:
		return 0;
	}
}

static int DrawLevelOvr1P_HandlerUses4x4GridFrame(u32 handlerAddress)
{
	// NOTE(aalhendi): Dynamic-rendered 0x800a7fac..0x800a810c keeps the
	// normal 3x3 builder despite wide slot strides.
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_HELPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_DEFAULT:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_HELPER_SLOT11:
		return 1;

	default:
		return 0;
	}
}

static const struct DrawLevelOvr1PNearSubdivisionCase *DrawLevelOvr1P_GetDeepestGridCompactCase(int slot)
{
	switch (slot)
	{
	case 0:
	case 1:
	case 2:
		return &sDrawLevelOvr1PDeepestGridSubdivisionCases[0];

	case 3:
	case 7:
	case 11:
		return &sDrawLevelOvr1PDeepestGridSubdivisionCases[1];

	default:
		return &sDrawLevelOvr1PDeepestGridSubdivisionCases[2];
	}
}

static int DrawLevelOvr1P_DispatchProjectedGridDeepestCompact(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                              const struct TextureLayout *texture, int writeClipBytes, u32 allowedMask, int slot,
                                                              int inheritedOtIndex)
{
	const struct DrawLevelOvr1PNearSubdivisionCase *subdivisionCase = DrawLevelOvr1P_GetDeepestGridCompactCase(slot);

	(void)allowedMask;

	for (s32 subdivisionIndex = 0; subdivisionIndex < 2; subdivisionIndex++)
	{
		int subIndices[4];

		for (s32 vertexIndex = 0; vertexIndex < 4; vertexIndex++)
		{
			subIndices[vertexIndex] = subdivisionCase->subIndices[subdivisionIndex][vertexIndex];
		}

		// NOTE(aalhendi): Retail deepest generic-grid handlers branch back to
		// the compact topology labels, including the special +0xb4 writes.
		if (subdivisionCase->slotWords[subdivisionIndex] != DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE)
		{
			DrawLevelOvr1P_SetGridFaceSlotWord(projected, subdivisionCase->slotWords[subdivisionIndex]);
		}

		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, subIndices, faceIndex, texture, depth, writeClipBytes,
		                                          subdivisionCase->directMasks[subdivisionIndex], inheritedOtIndex))
		{
			return 0;
		}
	}

	return 1;
}

static int DrawLevelOvr1P_DispatchProjectedGridHelper(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                      const struct TextureLayout *texture, u32 handlerAddress, int handlerSlot, int writeClipBytes,
                                                      u32 allowedMask, int inheritedOtIndex)
{
	int slot = handlerSlot;
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	if (DrawLevelOvr1P_HandlerUsesDeepestCompactGrid(handlerAddress) && DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_DispatchProjectedGridDeepestCompact(pb, primMem, block, projected, faceIndex, depth, texture, writeClipBytes, allowedMask, slot,
		                                                          inheritedOtIndex);
	}

	// NOTE(aalhendi): Non-4x1 ground helper tables share the 3x3 subdivision
	// topology used by water-rendered, but emit through ground direct handlers.
	// Retail child labels pass their own t2 immediates into the shared helper;
	// the parent's reduced scratch 0x70 is not intersected into those labels.
	switch (slot)
	{
	case 0:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	case 1:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                            writeClipBytes, allowedQuad, inheritedOtIndex);
	case 2:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
		                                          allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	case 3:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                            writeClipBytes, allowedQuad, inheritedOtIndex);
	case 4:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
		                                          allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	case 7:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	case 9:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
		                                          allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	case 11:
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                          writeClipBytes, allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
		                                          allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
		                                          allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, writeClipBytes,
		                                            allowedQuad, inheritedOtIndex);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, DrawLevelOvr1P_GetDefaultGridFaceSlotWord(handlerAddress, 0));
	if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, writeClipBytes,
	                                          allowedQuad, inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, DrawLevelOvr1P_GetDefaultGridFaceSlotWord(handlerAddress, 1));
	if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, writeClipBytes,
	                                          allowedQuad, inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, DrawLevelOvr1P_GetDefaultGridFaceSlotWord(handlerAddress, 2));
	if (!DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, writeClipBytes,
	                                          allowedQuad, inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, DrawLevelOvr1P_GetDefaultGridFaceSlotWord(handlerAddress, 3));
	return DrawLevelOvr1P_EmitProjectedGridFace(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, writeClipBytes,
	                                            allowedQuad, inheritedOtIndex);
}

static int DrawLevelOvr1P_DispatchCopiedGridNear(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, u32 nearMask, int depth, int writeClipBytes, u32 allowedMask,
                                                 int inheritedOtIndex)
{
	// NOTE(aalhendi): Retail reaches these continuations only after the caller's
	// deepest-frame branch has failed, then builds the next frame and jumps
	// through the copied near-handler table at scratch 0x148 + nearMask.
	u32 handlerAddress = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, writeClipBytes);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	if (DrawLevelOvr1P_HandlerUses4x4GridFrame(handlerAddress))
	{
		DrawLevelOvr1P_BuildGridSubdivisionFrame4x4(sub, projected, indices, writeClipBytes);
	}
	else
	{
		DrawLevelOvr1P_BuildGridSubdivisionFrame(sub, projected, indices, writeClipBytes);
	}

	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);
	return DrawLevelOvr1P_DispatchProjectedGridHelper(pb, primMem, block, sub, faceIndex, depth + 1, texture, handlerAddress, handlerSlot, writeClipBytes,
	                                                  allowedMask, inheritedOtIndex);
}

// A complete 4x4 mosaic has a fixed layout. Its children inherit one OT
// entry. The GPU projects the lattice without recursive GTE passes.
static bool DrawLevelOvr1P_SubmitTiles(struct PrimMem *memory, u32 *ot, const struct QuadBlock *block,
                                       const struct DrawLevelOvr1PScratchVertex *grid, const int *indices, u32 mask, bool wide)
{
	enum { ALL_CORNERS = 0x3c, TILE_BYTES = LEVEL_TILE_SIDE * LEVEL_TILE_SIDE * sizeof(struct TextureLayout) };
	if (mask != ALL_CORNERS || DrawLevelOvr1P_Scratch()->directMask != DRAW_LEVEL_OVR1P_DIRECT_QUAD ||
	    !LevelFaces_CanDrawUnsplit(block, grid, indices, false) ||
	    DrawLevelOvr1P_GetProjectedRecursiveNearMask(grid, indices) != ALL_CORNERS)
	{
		return false;
	}
	for (int i = 0; i < 4; i++)
	{
		if (grid[indices[i]].depth < DrawLevelOvr1P_GetDepthClipThreshold())
		{
			return false;
		}
	}
	const u32 helper = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + mask);
	const u32 direct = DrawLevelOvr1P_GetDirectHandlerAddress(DRAW_LEVEL_OVR1P_DIRECT_QUAD);
	u32 span;
	if (!DrawLevelOvr1P_GetDeepestMosaicReloadGate(direct, helper, &span) || span != TILE_BYTES)
	{
		return false;
	}
	u32 address = DrawLevelOvr1P_Scratch()->mosaicTextureWord;
	if ((s32)(DrawLevelOvr1P_Scratch()->selected4x1TableWord << 8) < 0)
	{
		address += span;
	}
	if (!DrawLevelOvr1P_IsNativeLevelSpan(address, span))
	{
		return false;
	}

	const u32 base = nativeLevelFaces.pointCount;
	struct NativeLevelPoint *points = NativeLevelFaces_AppendPoints(&nativeLevelFaces, LEVEL_TILE_POINTS);
	if (!points)
	{
		return false;
	}
	subdivision.grid = NULL;
	LevelFaces_BuildTiles(points, grid, indices, wide);
#if defined(CTR_DIAGNOSTICS)
	residentMesh.tileGrids++;
#endif
	struct NativeLevelCommand *cmd = memory->cursor;
	for (int tile = 0; tile < LEVEL_TILE_SIDE * LEVEL_TILE_SIDE; tile++, cmd++)
	{
		const int corner = tile + tile / LEVEL_TILE_SIDE;
		memcpy(cmd->uv, (const struct TextureLayout *)address + tile, sizeof(cmd->uv));
		const u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(cmd->uv[1], NATIVE_LEVEL_BLEND, 0);
		LevelFaces_SetCommand(cmd, base, 4, code);
		cmd->corners[0] = NATIVE_LEVEL_GENERATED | corner;
		cmd->corners[1] = corner + 1;
		cmd->corners[2] = corner + LEVEL_TILE_STRIDE + 1;
		cmd->corners[3] = corner + LEVEL_TILE_STRIDE;
		DrawLevelOvr1P_AddRawPrimToOt(memory, cmd, NativeCommand_Header(NATIVE_LEVEL_WORDS), ot);
	}
	memory->cursor = cmd;
	return true;
}

static int Ovr226_800a3eb0_Ground4x1NearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex);
static int Ovr226_800a3f74_DispatchGround4x1Deepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int inheritedOtIndex);
static int Ovr226_800a402c_DispatchGround4x1DirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int inheritedOtIndex);
static int Ovr226_800a46d0_Ground4x1RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry);
static int Ovr226_800a44e0_DispatchGround4x1RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                   const struct TextureLayout *texture, int depth, u32 handlerAddress, u32 *inheritedOtEntry);
static int Ovr226_800a4ad0_Ground4x1RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry);
static int Ovr226_800a4b54_DispatchGround4x1RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                            const struct TextureLayout *texture, u32 *inheritedOtEntry);
static int Ovr226_800a4c0c_DispatchGround4x1RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, u32 *inheritedOtEntry);

static int Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask,
                                                             u32 *directMask)
{
	int primaryIndices[3] = {indices[0], indices[1], indices[2]};
	int secondaryIndices[3] = {indices[3], indices[1], indices[2]};
	u32 tableWord = DrawLevelOvr1P_Scratch()->selected4x1TableWord;
	u32 drawOrderLow = DrawLevelOvr1P_GetActiveDrawOrderLow();

	// NOTE(aalhendi): Retail 0x800a3b90 leaves the caller mask in scratch 0x70
	// when the packed-SXY reject exits before final direct-mask storage.
	DrawLevelOvr1P_Scratch()->directMask = allowedMask;

	s32 primaryNclip = DrawLevelOvr1P_NclipProjected(projected, primaryIndices);
	s32 secondaryNclip = DrawLevelOvr1P_NclipProjected(projected, secondaryIndices);

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(NULL, projected, indices))
	{
		return 0;
	}

	*directMask = DrawLevelOvr1P_SelectDirectBit(primaryNclip, tableWord, drawOrderLow, 1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY);
	*directMask |= DrawLevelOvr1P_SelectDirectBit(secondaryNclip, tableWord, drawOrderLow, 0, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY);
	*directMask &= allowedMask;
	DrawLevelOvr1P_Scratch()->directMask = *directMask;

	return *directMask != 0;
}

static int Ovr226_800a3b90_Ground4x1DirectPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, int inheritedOtIndex)
{
	u32 directMask = 0;

	if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a3f74_DispatchGround4x1Deepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	return Ovr226_800a3eb0_Ground4x1NearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtIndex);
}

static int Ovr226_800a39c4_DispatchGround4x1HelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                           int depth, u32 handlerAddress, int inheritedOtIndex)
{
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GROUND_4X1_LIST_SUBDIV_A:
	{
		const int firstIndices[4] = {0, 4, 2, 3};
		const int secondIndices[4] = {1, 3, 4, 2};

		if (!Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                              inheritedOtIndex))
		{
			return 0;
		}

		return Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                                DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtIndex);
	}

	case OVR226_RETAIL_LABEL_GROUND_4X1_LIST_SUBDIV_B:
	{
		const int firstIndices[4] = {1, 8, 0, 2};
		const int secondIndices[4] = {0, 1, 8, 3};

		if (!Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                              inheritedOtIndex))
		{
			return 0;
		}

		return Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                                DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtIndex);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_HELPER_DEFAULT:
	{
		const int firstIndices[4] = {0, 4, 2, 8};
		const int secondIndices[4] = {4, 1, 8, 3};

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
		if (!Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                              inheritedOtIndex))
		{
			return 0;
		}

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
		return Ovr226_800a3b90_Ground4x1DirectPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                inheritedOtIndex);
	}

	default:
		return 1;
	}
}

static int Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 tableWord,
                                                                     u32 *directMask)
{
	int primaryIndices[3] = {indices[0], indices[1], indices[2]};
	int secondaryIndices[3] = {indices[3], indices[1], indices[2]};
	u32 drawOrderLow = DrawLevelOvr1P_GetActiveDrawOrderLow();

	s32 primaryNclip = DrawLevelOvr1P_NclipProjected(projected, primaryIndices);
	s32 secondaryNclip = DrawLevelOvr1P_NclipProjected(projected, secondaryIndices);

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(NULL, projected, indices))
	{
		return 0;
	}

	*directMask = DrawLevelOvr1P_SelectDirectBit(primaryNclip, tableWord, drawOrderLow, 1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY);
	*directMask |= DrawLevelOvr1P_SelectDirectBit(secondaryNclip, tableWord, drawOrderLow, 0, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY);
	DrawLevelOvr1P_Scratch()->directMask = *directMask;

	return *directMask != 0;
}

static int Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth,
                                                           int faceIndex)
{
	u32 slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
	s8 drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));
	s32 otIndex = (s32)(maxDepth >> 6) + drawOrder;

	// NOTE(aalhendi): Retail 0x800a3df4 clamps only negative GP/OT offsets
	// back to the OT base. There is no upper clamp in this selector span.
	return otIndex < 0 ? 0 : otIndex;
}

static struct TextureLayout *Ovr226_800a3e00_SelectGround4x1SelectorTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                            u32 maxDepth)
{
	struct TextureLayout *texture = DrawLevelOvr1P_ResolveProjectedMidTexture(block, projected);

	if (texture == NULL)
	{
		return NULL;
	}

	return DrawLevelOvr1P_SelectMidLod(texture, maxDepth);
}

static void Ovr226_800a3e44_WriteGround4x1SelectorUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                     u32 tableWord)
{
	DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
}

static int Ovr226_800a3eb0_Ground4x1NearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a402c_DispatchGround4x1DirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a3a78_BuildGround4x1ListSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a39c4_DispatchGround4x1HelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, inheritedOtIndex);
}

static void Ovr226_800a3f74_PrepareGround4x1DeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	if (projected != CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET))
	{
		return;
	}

	u32 mosaicBase = DrawLevelOvr1P_Scratch()->mosaicTextureWord;
	// NOTE(aalhendi): Retail dereferences scratch 0x84 directly. Native can
	// carry host-rebased level words here, so only follow pointer-shaped
	// values that belong to level texture data.
	if (mosaicBase == 0 || ((s32)mosaicBase < 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase)))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if ((s32)mosaicBase > 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if (DrawLevelOvr1P_Scratch()->previousDirectHandlerAddress != DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_HELPER_DEFAULT)
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	u32 sourceOffset = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_INDEX_OFFSET) << 1;
	if ((s32)(DrawLevelOvr1P_Scratch()->selected4x1TableWord << 8) < 0)
	{
		sourceOffset += 0x30;
	}
	sourceOffset += *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_BIAS_OFFSET);

	const u8 *source = (const u8 *)(u32)(mosaicBase + sourceOffset);
	u32 uv0 = DrawLevelOvr1P_ReadPackedWord(source + 0);
	u32 uv1 = DrawLevelOvr1P_ReadPackedWord(source + 4);

	struct DrawLevelOvr1PScratchVertex *mutableProjected = (struct DrawLevelOvr1PScratchVertex *)projected;
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv0;
	mutableProjected[indices[0]].flags = (u16)uv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv1;
	mutableProjected[indices[1]].flags = (u16)uv1;
	mutableProjected[indices[2]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 8);
	mutableProjected[indices[3]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 10);
}

static int Ovr226_800a3f74_DispatchGround4x1Deepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int inheritedOtIndex)
{
	Ovr226_800a3f74_PrepareGround4x1DeepestUv(projected, indices);
	int result = Ovr226_800a402c_DispatchGround4x1DirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static u32 *Ovr226_800a4158_ResolveGround4x1DirectOtEntry(struct PushBuffer *pb, int inheritedOtIndex)
{
	if (inheritedOtIndex < 0)
	{
		return NULL;
	}

	return &pb->ptrOT[inheritedOtIndex];
}

static int Ovr226_800a4034_EmitGround4x1GT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                               int inheritedOtIndex, int secondary)
{
	int triIndices[3];
	u32 *otEntry = Ovr226_800a4158_ResolveGround4x1DirectOtEntry(pb, inheritedOtIndex);

	(void)block;
	(void)texture;

	if (otEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, triIndices, 3);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x36, 0x34);

	DrawLevelOvr1P_EmitDirectFace(primMem, otEntry, block, projected, triIndices, 3, code, uv0, uv1, uv2);
	return 1;
}

static int Ovr226_800a40b8_EmitGround4x1GT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                               int inheritedOtIndex)
{
	u32 *otEntry = Ovr226_800a4158_ResolveGround4x1DirectOtEntry(pb, inheritedOtIndex);

	(void)block;
	(void)texture;

	if (otEntry == NULL)
	{
		return 1;
	}

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 4);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x3e, 0x3c);

	DrawLevelOvr1P_EmitDirectFace(primMem, otEntry, block, projected, indices, 4, code, uv0, uv1, uv2);
	return 1;
}

static int Ovr226_800a402c_DispatchGround4x1DirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int inheritedOtIndex)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY:
		return Ovr226_800a4034_EmitGround4x1GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND:
		return Ovr226_800a4034_EmitGround4x1GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4:
		return Ovr226_800a40b8_EmitGround4x1GT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
	default:
		return 1;
	}
}

static int Ovr226_800a3c70_Ground4x1SelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                     struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	int inheritedOtIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		Ovr226_800a3e44_WriteGround4x1SelectorUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a3eb0_Ground4x1NearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtIndex);
}

static u32 *Ovr226_800a4978_ResolveGround4x1RenderedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	int otIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);

	return &pb->ptrOT[otIndex];
}

static struct TextureLayout *Ovr226_800a49e0_SelectGround4x1RenderedTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                            u32 maxDepth)
{
	return Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
}

static void Ovr226_800a4a28_WriteGround4x1RenderedUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                     u32 tableWord)
{
	DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
}

static void Ovr226_800a4950_StoreGround4x1RenderedClipHeader(u32 tableWord)
{
	DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
}

static int Ovr226_800a4c14_EmitGround4x1RenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry, int secondary)
{
	int triIndices[3];

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800a4dcc_WriteGround4x1RenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, inheritedOtEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a4cc8_EmitGround4x1RenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a4dcc_WriteGround4x1RenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, inheritedOtEntry,
	                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a4c0c_DispatchGround4x1RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_PRIMARY:
		return Ovr226_800a4c14_EmitGround4x1RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_SECOND:
		return Ovr226_800a4c14_EmitGround4x1RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT4:
		return Ovr226_800a4cc8_EmitGround4x1RenderedGT4RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	default:
		return 1;
	}
}

static void Ovr226_800a4b54_PrepareGround4x1RenderedDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	if (projected != CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET))
	{
		return;
	}

	u32 mosaicBase = DrawLevelOvr1P_Scratch()->mosaicTextureWord;
	// NOTE(aalhendi): Native keeps this as a data-boundary guard for
	// host-rebased level texture words; non-native code follows retail.
	if (mosaicBase == 0 || ((s32)mosaicBase < 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase)))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if ((s32)mosaicBase > 0 && !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if (DrawLevelOvr1P_Scratch()->previousDirectHandlerAddress != DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_HELPER_DEFAULT)
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	u32 sourceOffset = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_INDEX_OFFSET) << 1;
	if ((s32)(DrawLevelOvr1P_Scratch()->selected4x1TableWord << 8) < 0)
	{
		sourceOffset += 0x30;
	}
	sourceOffset += *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_MOSAIC_SOURCE_BIAS_OFFSET);

	const u8 *source = (const u8 *)(u32)(mosaicBase + sourceOffset);
	u32 uv0 = DrawLevelOvr1P_ReadPackedWord(source + 0);
	u32 uv1 = DrawLevelOvr1P_ReadPackedWord(source + 4);

	struct DrawLevelOvr1PScratchVertex *mutableProjected = (struct DrawLevelOvr1PScratchVertex *)projected;
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv0;
	mutableProjected[indices[0]].flags = (u16)uv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv1;
	mutableProjected[indices[1]].flags = (u16)uv1;
	mutableProjected[indices[2]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 8);
	mutableProjected[indices[3]].flags = DrawLevelOvr1P_ReadPackedHalf(source + 10);
}

static int Ovr226_800a4b54_DispatchGround4x1RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                            const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	Ovr226_800a4b54_PrepareGround4x1RenderedDeepestUv(projected, indices);
	int result = Ovr226_800a4c0c_DispatchGround4x1RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a4ad0_Ground4x1RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a4c0c_DispatchGround4x1RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a4594_BuildGround4x1RenderedSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a44e0_DispatchGround4x1RenderedHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, inheritedOtEntry);
}

static int Ovr226_800a46d0_Ground4x1RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry)
{
	u32 directMask = 0;

	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a4b54_DispatchGround4x1RenderedDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	return Ovr226_800a4ad0_Ground4x1RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int Ovr226_800a44e0_DispatchGround4x1RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                   const struct TextureLayout *texture, int depth, u32 handlerAddress, u32 *inheritedOtEntry)
{
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GROUND_4X1_RENDERED_SUBDIV_A:
	{
		const int firstIndices[4] = {0, 4, 2, 3};
		const int secondIndices[4] = {1, 3, 4, 2};

		if (!Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                inheritedOtEntry))
		{
			return 0;
		}

		return Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                                  DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry);
	}

	case OVR226_RETAIL_LABEL_GROUND_4X1_RENDERED_SUBDIV_B:
	{
		const int firstIndices[4] = {1, 8, 0, 2};
		const int secondIndices[4] = {0, 1, 8, 3};

		if (!Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                inheritedOtEntry))
		{
			return 0;
		}

		return Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                                  DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry);
	}

	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_HELPER_DEFAULT:
	{
		const int firstIndices[4] = {0, 4, 2, 8};
		const int secondIndices[4] = {4, 1, 8, 3};

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
		if (!Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                inheritedOtEntry))
		{
			return 0;
		}

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
		return Ovr226_800a46d0_Ground4x1RenderedPreflight(pb, primMem, block, projected, secondIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                  inheritedOtEntry);
	}

	default:
		return 1;
	}
}

static int Ovr226_800a47f4_Ground4x1RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                             struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	Ovr226_800a4950_StoreGround4x1RenderedClipHeader(tableWord);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	u32 *inheritedOtEntry = Ovr226_800a4978_ResolveGround4x1RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a49e0_SelectGround4x1RenderedTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		Ovr226_800a4a28_WriteGround4x1RenderedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a4ad0_Ground4x1RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static int Ovr226_800a52bc_DispatchGround4x2HelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                           int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex);
static int Ovr226_800a5b2c_Ground4x2NearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex);
static int Ovr226_800a5c54_DispatchGround4x2Deepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int inheritedOtIndex);
static int Ovr226_800a5d0c_DispatchGround4x2DirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int inheritedOtIndex);

static int Ovr226_800a580c_Ground4x2DirectPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, int inheritedOtIndex)
{
	u32 directMask = 0;

	if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a5c54_DispatchGround4x2Deepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	return Ovr226_800a5b2c_Ground4x2NearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtIndex);
}

static int Ovr226_800a52bc_DispatchGround4x2DeepestCompact(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                           const struct TextureLayout *texture, int depth, int handlerSlot, int inheritedOtIndex)
{
	const struct DrawLevelOvr1PNearSubdivisionCase *subdivisionCase = DrawLevelOvr1P_GetDeepestGridCompactCase(handlerSlot);

	for (s32 subdivisionIndex = 0; subdivisionIndex < 2; subdivisionIndex++)
	{
		int subIndices[4];

		for (s32 vertexIndex = 0; vertexIndex < 4; vertexIndex++)
		{
			subIndices[vertexIndex] = subdivisionCase->subIndices[subdivisionIndex][vertexIndex];
		}

		if (subdivisionCase->slotWords[subdivisionIndex] != DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE)
		{
			DrawLevelOvr1P_SetGridFaceSlotWord(projected, subdivisionCase->slotWords[subdivisionIndex]);
		}

		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, subIndices, faceIndex, texture, depth,
		                                              subdivisionCase->directMasks[subdivisionIndex], inheritedOtIndex))
		{
			return 0;
		}
	}

	return 1;
}

static int Ovr226_800a52bc_DispatchGround4x2HelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                           int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	if (DrawLevelOvr1P_HandlerUsesDeepestCompactGrid(handlerAddress) && DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a52bc_DispatchGround4x2DeepestCompact(pb, primMem, block, projected, faceIndex, texture, depth, handlerSlot, inheritedOtIndex);
	}

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 1:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 2:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 3:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 4:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 7:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 9:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	case 11:
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x18);
	if (!Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x24);
	return Ovr226_800a580c_Ground4x2DirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex);
}

static int Ovr226_800a5b2c_Ground4x2NearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a5d0c_DispatchGround4x2DirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a56f4_BuildGround4x2ListSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a52bc_DispatchGround4x2HelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                       inheritedOtIndex);
}

static void Ovr226_800a5c54_PrepareGround4x2DeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800a5c54_DispatchGround4x2Deepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int inheritedOtIndex)
{
	Ovr226_800a5c54_PrepareGround4x2DeepestUv(projected, indices);
	int result = Ovr226_800a5d0c_DispatchGround4x2DirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static u32 *Ovr226_800a5e38_ResolveGround4x2DirectOtEntry(struct PushBuffer *pb, int inheritedOtIndex)
{
	if (inheritedOtIndex < 0)
	{
		return NULL;
	}

	return &pb->ptrOT[inheritedOtIndex];
}

static int Ovr226_800a5d14_EmitGround4x2GT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                               int inheritedOtIndex, int secondary)
{
	int triIndices[3];
	u32 *otEntry = Ovr226_800a5e38_ResolveGround4x2DirectOtEntry(pb, inheritedOtIndex);

	if (otEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, otEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a5d98_EmitGround4x2GT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                               int inheritedOtIndex)
{
	u32 *otEntry = Ovr226_800a5e38_ResolveGround4x2DirectOtEntry(pb, inheritedOtIndex);

	if (otEntry == NULL)
	{
		return 1;
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, otEntry, DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a5d0c_DispatchGround4x2DirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int inheritedOtIndex)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY:
		return Ovr226_800a5d14_EmitGround4x2GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND:
		return Ovr226_800a5d14_EmitGround4x2GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4:
		return Ovr226_800a5d98_EmitGround4x2GT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
	default:
		return 1;
	}
}

static int Ovr226_800a58ec_Ground4x2SelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                     struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	int inheritedOtIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a5b2c_Ground4x2NearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtIndex);
}

static int Ovr226_800a725c_DispatchDynamicListHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                             int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex);
static int Ovr226_800a78a8_DynamicListNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex);
static int Ovr226_800a79a0_DispatchDynamicListDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int inheritedOtIndex);
static int Ovr226_800a7a58_DispatchDynamicListDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int inheritedOtIndex);

static int Ovr226_800a7588_DynamicListDirectPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, int inheritedOtIndex)
{
	u32 directMask = 0;

	if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a79a0_DispatchDynamicListDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	return Ovr226_800a78a8_DynamicListNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtIndex);
}

static int Ovr226_800a725c_DispatchDynamicListHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                             int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	(void)handlerAddress;

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 1:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 2:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 3:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 4:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 7:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 9:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 11:
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x30);
	if (!Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x3c);
	return Ovr226_800a7588_DynamicListDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                  inheritedOtIndex);
}

static int Ovr226_800a78a8_DynamicListNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a7a58_DispatchDynamicListDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	if (!depth && nativeLevelFaces.direct && inheritedOtIndex >= 0 &&
	    DrawLevelOvr1P_SubmitTiles(primMem, &pb->ptrOT[inheritedOtIndex], block, projected, indices, nearMask, false))
	{
		return 1;
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a74a0_BuildDynamicListSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a725c_DispatchDynamicListHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                         inheritedOtIndex);
}

static void Ovr226_800a79a0_PrepareDynamicListDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800a79a0_DispatchDynamicListDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int inheritedOtIndex)
{
	Ovr226_800a79a0_PrepareDynamicListDeepestUv(projected, indices);
	int result = Ovr226_800a7a58_DispatchDynamicListDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a7a60_EmitDynamicListGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                 int inheritedOtIndex, int secondary)
{
	return Ovr226_800a5d14_EmitGround4x2GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, secondary);
}

static int Ovr226_800a7ae4_EmitDynamicListGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                 int inheritedOtIndex)
{
	return Ovr226_800a5d98_EmitGround4x2GT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
}

static int Ovr226_800a7a58_DispatchDynamicListDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int inheritedOtIndex)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY:
		return Ovr226_800a7a60_EmitDynamicListGT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND:
		return Ovr226_800a7a60_EmitDynamicListGT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4:
		return Ovr226_800a7ae4_EmitDynamicListGT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
	default:
		return 1;
	}
}

static int Ovr226_800a7668_DynamicListSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                       struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	int inheritedOtIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a78a8_DynamicListNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtIndex);
}

static int Ovr226_800a8e7c_DispatchWideDynamicHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                             int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex);
static int Ovr226_800a94c8_WideDynamicNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex);
static int Ovr226_800a95c0_DispatchWideDynamicDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int inheritedOtIndex);
static int Ovr226_800a9678_DispatchWideDynamicDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int inheritedOtIndex);

static int Ovr226_800a91a8_WideDynamicDirectPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, int inheritedOtIndex)
{
	u32 directMask = 0;

	if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a95c0_DispatchWideDynamicDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	return Ovr226_800a94c8_WideDynamicNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtIndex);
}

static int Ovr226_800a8e7c_DispatchWideDynamicHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, const struct TextureLayout *texture,
                                                             int depth, u32 handlerAddress, int handlerSlot, int inheritedOtIndex)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	(void)handlerAddress;

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 1:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 2:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 3:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 4:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 7:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 9:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	case 11:
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtIndex))
		{
			return 0;
		}
		if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtIndex))
		{
			return 0;
		}
		return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtIndex);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x30);
	if (!Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtIndex))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x3c);
	return Ovr226_800a91a8_WideDynamicDirectPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                  inheritedOtIndex);
}

static int Ovr226_800a94c8_WideDynamicNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, int inheritedOtIndex)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a9678_DispatchWideDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	if (!depth && nativeLevelFaces.direct && inheritedOtIndex >= 0 &&
	    DrawLevelOvr1P_SubmitTiles(primMem, &pb->ptrOT[inheritedOtIndex], block, projected, indices, nearMask, true))
	{
		return 1;
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a90c0_BuildWideDynamicSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a8e7c_DispatchWideDynamicHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                         inheritedOtIndex);
}

static void Ovr226_800a95c0_PrepareWideDynamicDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800a95c0_DispatchWideDynamicDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int inheritedOtIndex)
{
	Ovr226_800a95c0_PrepareWideDynamicDeepestUv(projected, indices);
	int result = Ovr226_800a9678_DispatchWideDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a9680_EmitWideDynamicGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                 int inheritedOtIndex, int secondary)
{
	return Ovr226_800a5d14_EmitGround4x2GT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, secondary);
}

static int Ovr226_800a9704_EmitWideDynamicGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                 int inheritedOtIndex)
{
	return Ovr226_800a5d98_EmitGround4x2GT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
}

static int Ovr226_800a9678_DispatchWideDynamicDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int inheritedOtIndex)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY:
		return Ovr226_800a9680_EmitWideDynamicGT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND:
		return Ovr226_800a9680_EmitWideDynamicGT3Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4:
		return Ovr226_800a9704_EmitWideDynamicGT4Raw(pb, primMem, block, projected, indices, texture, inheritedOtIndex);
	default:
		return 1;
	}
}

static int Ovr226_800a9288_WideDynamicSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                       struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	int inheritedOtIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a94c8_WideDynamicNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtIndex);
}

static int Ovr226_800a661c_Ground4x2RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry);
static int Ovr226_800a61c0_DispatchGround4x2RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                   const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                   u32 *inheritedOtEntry);
static int Ovr226_800a69dc_Ground4x2RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry);
static int Ovr226_800a6af4_DispatchGround4x2RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                            const struct TextureLayout *texture, u32 *inheritedOtEntry);
static int Ovr226_800a6bac_DispatchGround4x2RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, u32 *inheritedOtEntry);

static void Ovr226_800a689c_StoreGround4x2RenderedClipHeader(u32 tableWord)
{
	DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
}

static u32 *Ovr226_800a68c8_ResolveGround4x2RenderedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	return Ovr226_800a4978_ResolveGround4x1RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
}

static struct TextureLayout *Ovr226_800a6930_SelectGround4x2RenderedTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                            u32 maxDepth)
{
	return Ovr226_800a49e0_SelectGround4x1RenderedTexture(block, projected, maxDepth);
}

static void Ovr226_800a6970_WriteGround4x2RenderedUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                     u32 tableWord)
{
	DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
}

static int Ovr226_800a6bb4_EmitGround4x2RenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry, int secondary)
{
	int triIndices[3];

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800a6d6c_WriteGround4x2RenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, inheritedOtEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a6c68_EmitGround4x2RenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a6d6c_WriteGround4x2RenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, inheritedOtEntry,
	                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a6bac_DispatchGround4x2RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                               const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_PRIMARY:
		return Ovr226_800a6bb4_EmitGround4x2RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_SECOND:
		return Ovr226_800a6bb4_EmitGround4x2RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT4:
		return Ovr226_800a6c68_EmitGround4x2RenderedGT4RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	default:
		return 1;
	}
}

static void Ovr226_800a6af4_PrepareGround4x2RenderedDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800a6af4_DispatchGround4x2RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                            const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                            const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	Ovr226_800a6af4_PrepareGround4x2RenderedDeepestUv(projected, indices);
	int result = Ovr226_800a6bac_DispatchGround4x2RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a69dc_Ground4x2RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                         const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a6bac_DispatchGround4x2RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a6510_BuildGround4x2RenderedSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a61c0_DispatchGround4x2RenderedHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                               inheritedOtEntry);
}

static int Ovr226_800a661c_Ground4x2RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                      const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry)
{
	u32 directMask = 0;

	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a6af4_DispatchGround4x2RenderedDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	return Ovr226_800a69dc_Ground4x2RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int Ovr226_800a6260_DispatchGround4x2RenderedDeepestCompact(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                   const struct TextureLayout *texture, int depth, int handlerSlot, u32 *inheritedOtEntry)
{
	const struct DrawLevelOvr1PNearSubdivisionCase *subdivisionCase = DrawLevelOvr1P_GetDeepestGridCompactCase(handlerSlot);

	for (s32 subdivisionIndex = 0; subdivisionIndex < 2; subdivisionIndex++)
	{
		int subIndices[4];

		for (s32 vertexIndex = 0; vertexIndex < 4; vertexIndex++)
		{
			subIndices[vertexIndex] = subdivisionCase->subIndices[subdivisionIndex][vertexIndex];
		}

		if (subdivisionCase->slotWords[subdivisionIndex] != DRAW_LEVEL_OVR1P_SLOT_WORD_PRESERVE)
		{
			DrawLevelOvr1P_SetGridFaceSlotWord(projected, subdivisionCase->slotWords[subdivisionIndex]);
		}

		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, subIndices, faceIndex, texture, depth,
		                                                subdivisionCase->directMasks[subdivisionIndex], inheritedOtEntry))
		{
			return 0;
		}
	}

	return 1;
}

static int Ovr226_800a61c0_DispatchGround4x2RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                   struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                   const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                   u32 *inheritedOtEntry)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	if (DrawLevelOvr1P_HandlerUsesDeepestCompactGrid(handlerAddress) && DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a6260_DispatchGround4x2RenderedDeepestCompact(pb, primMem, block, projected, faceIndex, texture, depth, handlerSlot, inheritedOtEntry);
	}

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 1:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 2:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 3:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 4:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 7:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 9:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	case 11:
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                  allowedQuad, inheritedOtEntry);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x18);
	if (!Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x24);
	return Ovr226_800a661c_Ground4x2RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                  inheritedOtEntry);
}

static int Ovr226_800a6740_Ground4x2RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                             struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	Ovr226_800a689c_StoreGround4x2RenderedClipHeader(tableWord);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	u32 *inheritedOtEntry = Ovr226_800a68c8_ResolveGround4x2RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a6930_SelectGround4x2RenderedTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		Ovr226_800a6970_WriteGround4x2RenderedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a69dc_Ground4x2RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static int Ovr226_800a825c_DynamicRenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry);
static int Ovr226_800a7f0c_DispatchDynamicRenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                 const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                 u32 *inheritedOtEntry);
static int Ovr226_800a861c_DynamicRenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry);
static int Ovr226_800a8714_DispatchDynamicRenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                          const struct TextureLayout *texture, u32 *inheritedOtEntry);
static int Ovr226_800a87cc_DispatchDynamicRenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry);

static void Ovr226_800a84d0_StoreDynamicRenderedClipHeader(u32 tableWord)
{
	DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
}

static u32 *Ovr226_800a8504_ResolveDynamicRenderedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	return Ovr226_800a68c8_ResolveGround4x2RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
}

static struct TextureLayout *Ovr226_800a856c_SelectDynamicRenderedTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                          u32 maxDepth)
{
	return Ovr226_800a6930_SelectGround4x2RenderedTexture(block, projected, maxDepth);
}

static void Ovr226_800a85b0_WriteDynamicRenderedUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                   u32 tableWord)
{
	DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
}

static int Ovr226_800a87d4_EmitDynamicRenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                           const struct TextureLayout *texture, u32 *inheritedOtEntry, int secondary)
{
	int triIndices[3];

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800a898c_WriteDynamicRenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, inheritedOtEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a8888_EmitDynamicRenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                           const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a898c_WriteDynamicRenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, inheritedOtEntry,
	                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a87cc_DispatchDynamicRenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY:
		return Ovr226_800a87d4_EmitDynamicRenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND:
		return Ovr226_800a87d4_EmitDynamicRenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4:
		return Ovr226_800a8888_EmitDynamicRenderedGT4RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	default:
		return 1;
	}
}

static void Ovr226_800a8714_PrepareDynamicRenderedDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800a8714_DispatchDynamicRenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                          const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	Ovr226_800a8714_PrepareDynamicRenderedDeepestUv(projected, indices);
	int result = Ovr226_800a87cc_DispatchDynamicRenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a861c_DynamicRenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a87cc_DispatchDynamicRenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	if (!depth && nativeLevelFaces.direct && inheritedOtEntry &&
	    DrawLevelOvr1P_SubmitTiles(primMem, inheritedOtEntry, block, projected, indices, nearMask, false))
	{
		return 1;
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a8150_BuildDynamicRenderedSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a7f0c_DispatchDynamicRenderedHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                             inheritedOtEntry);
}

static int Ovr226_800a825c_DynamicRenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry)
{
	u32 directMask = 0;

	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a8714_DispatchDynamicRenderedDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	return Ovr226_800a861c_DynamicRenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int Ovr226_800a7f0c_DispatchDynamicRenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                 const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                 u32 *inheritedOtEntry)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	(void)handlerAddress;

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 1:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 2:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 3:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 4:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 7:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 9:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 11:
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x30);
	if (!Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x3c);
	return Ovr226_800a825c_DynamicRenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtEntry);
}

static int Ovr226_800a8380_DynamicRenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                           struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	Ovr226_800a84d0_StoreDynamicRenderedClipHeader(tableWord);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	u32 *inheritedOtEntry = Ovr226_800a8504_ResolveDynamicRenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800a856c_SelectDynamicRenderedTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		Ovr226_800a85b0_WriteDynamicRenderedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800a861c_DynamicRenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static int Ovr226_800a9e7c_Quad4x4RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry);
static int Ovr226_800a9b2c_DispatchQuad4x4RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                 const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                 u32 *inheritedOtEntry);
static int Ovr226_800aa23c_Quad4x4RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry);
static int Ovr226_800aa334_DispatchQuad4x4RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                          const struct TextureLayout *texture, u32 *inheritedOtEntry);
static int Ovr226_800aa3ec_DispatchQuad4x4RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry);

static void Ovr226_800aa0fc_StoreQuad4x4RenderedClipHeader(u32 tableWord)
{
	DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
}

static u32 *Ovr226_800aa124_ResolveQuad4x4RenderedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	return Ovr226_800a68c8_ResolveGround4x2RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
}

static struct TextureLayout *Ovr226_800aa18c_SelectQuad4x4RenderedTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                          u32 maxDepth)
{
	return Ovr226_800a6930_SelectGround4x2RenderedTexture(block, projected, maxDepth);
}

static void Ovr226_800aa1d0_WriteQuad4x4RenderedUv(struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                                   u32 tableWord)
{
	DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
}

static int Ovr226_800aa3f4_EmitQuad4x4RenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                           const struct TextureLayout *texture, u32 *inheritedOtEntry, int secondary)
{
	int triIndices[3];

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800aa5ac_WriteQuad4x4RenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, inheritedOtEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800aa4a8_EmitQuad4x4RenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                           const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800aa5ac_WriteQuad4x4RenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, inheritedOtEntry,
	                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800aa3ec_DispatchQuad4x4RenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	(void)faceIndex;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY:
		return Ovr226_800aa3f4_EmitQuad4x4RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND:
		return Ovr226_800aa3f4_EmitQuad4x4RenderedGT3RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4:
		return Ovr226_800aa4a8_EmitQuad4x4RenderedGT4RawOrClip(pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	default:
		return 1;
	}
}

static void Ovr226_800aa334_PrepareQuad4x4RenderedDeepestUv(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}
}

static int Ovr226_800aa334_DispatchQuad4x4RenderedDeepest(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                          const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                          const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	Ovr226_800aa334_PrepareQuad4x4RenderedDeepestUv(projected, indices);
	int result = Ovr226_800aa3ec_DispatchQuad4x4RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800aa23c_Quad4x4RenderedNearOrDirect(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                       const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                       const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset, u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800aa3ec_DispatchQuad4x4RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	if (!depth && nativeLevelFaces.direct && inheritedOtEntry &&
	    DrawLevelOvr1P_SubmitTiles(primMem, inheritedOtEntry, block, projected, indices, nearMask, true))
	{
		return 1;
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a9d70_BuildQuad4x4RenderedSubdivisionFrame(sub, projected, indices);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return Ovr226_800a9b2c_DispatchQuad4x4RenderedHelperWrappers(pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot,
	                                                             inheritedOtEntry);
}

static int Ovr226_800a9e7c_Quad4x4RenderedPreflight(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                    const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                    const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry)
{
	u32 directMask = 0;

	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800aa334_DispatchQuad4x4RenderedDeepest(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
	}

	return Ovr226_800aa23c_Quad4x4RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int Ovr226_800a9b2c_DispatchQuad4x4RenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                                 struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                                 const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot,
                                                                 u32 *inheritedOtEntry)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	(void)handlerAddress;

	switch (handlerSlot)
	{
	case 0:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 1:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 2:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 3:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 4:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 7:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 9:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	case 11:
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                              allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                              allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                              inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth,
		                                                allowedQuad, inheritedOtEntry);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x30);
	if (!Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                              inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x3c);
	return Ovr226_800a9e7c_Quad4x4RenderedPreflight(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                                inheritedOtEntry);
}

static int Ovr226_800a9fa0_Quad4x4RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                           struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (DrawLevelOvr1P_IsProjectedFaceFullyNear(projected, indices))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		directMask = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
		DrawLevelOvr1P_Scratch()->directMask = directMask;
	}
	else if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	Ovr226_800aa0fc_StoreQuad4x4RenderedClipHeader(tableWord);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	u32 *inheritedOtEntry = Ovr226_800aa124_ResolveQuad4x4RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = Ovr226_800aa18c_SelectQuad4x4RenderedTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		Ovr226_800aa1d0_WriteQuad4x4RenderedUv(projected, indices, texture, tableWord);
	}

	return Ovr226_800aa23c_Quad4x4RenderedNearOrDirect(pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static int DrawLevelOvr1P_Emit4x1ListSelectedFace(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                  struct QuadBlock *block, int faceIndex)
{
	// NOTE(aalhendi): Retail 0x800a3c70 owns selector decode, table-word
	// storage, offscreen/direct-mask preflight, texture/UV selection, and
	// near-mask dispatch for each 4x1 list face.
	return Ovr226_800a3c70_Ground4x1SelectorNearGate(pb, primMem, projected, block, faceIndex);
}

static void DrawLevelOvr1P_SetRenderedListCursor(struct QuadBlock **renderedList)
{
	DrawLevelOvr1P_Scratch()->renderedOverflowPtr32 = (u32)(u32)renderedList;
}

static void DrawLevelOvr1P_SetRenderedOverflowBase(struct QuadBlock **renderedList)
{
	sDrawLevelOvr1P_RenderedOverflowBase = renderedList;
}

static void DrawLevelOvr1P_SetViewportScratchContext(struct PushBuffer *pb, const int *visFaceList, u8 *clipStart, u8 *clipCursor,
                                                     struct QuadBlock **renderedOverflowBase)
{
	DrawLevelOvr1P_SetRenderedListCursor(renderedOverflowBase);
	DrawLevelOvr1P_SetClipRecordCursor(clipCursor);
	DrawLevelOvr1P_Scratch()->visFaceListPtr32 = (u32)(u32)visFaceList;
	DrawLevelOvr1P_SetClipRecordStart(clipStart);
	DrawLevelOvr1P_SetRenderedOverflowBase(renderedOverflowBase);
	Ovr226_800a0d34_SetEntryGteAndCameraScratch(pb);
}

static void DrawLevelOvr_ClearRenderedOverflowBase(int playerIndex)
{
	struct QuadBlock **renderedOverflowBase = (struct QuadBlock **)data.ptrRenderedQuadblockDestination_forEachPlayer[playerIndex];

	if (renderedOverflowBase != NULL)
	{
		*renderedOverflowBase = NULL;
	}
}

static int DrawLevelOvr_ConsumeClipRecordsForViewport(struct PushBuffer *pb, struct PrimMem *primMem, u8 *clipCursor, int playerIndex,
                                                      int (*consume)(struct PushBuffer *pb, struct PrimMem *primMem, u8 *clipCursor, int playerIndex))
{
	u8 *start = data.PtrClipBuffer[playerIndex];

	DrawLevelOvr1P_SetClipRecordStart(start);
	DrawLevelOvr1P_SetClipRecordCursor(clipCursor);
	return consume(pb, primMem, clipCursor, playerIndex);
}

static struct QuadBlock **DrawLevelOvr1P_GetRenderedOverflowBase(void)
{
	if (sDrawLevelOvr1P_RenderedOverflowBase != NULL)
	{
		return sDrawLevelOvr1P_RenderedOverflowBase;
	}

	return sdata_static.quadBlocksRendered;
}

static struct QuadBlock **DrawLevelOvr1P_GetRenderedListCursor(void)
{
	return (struct QuadBlock **)(u32)DrawLevelOvr1P_Scratch()->renderedOverflowPtr32;
}

static void DrawLevelOvr1P_AppendRenderedQuadBlock(struct QuadBlock *block)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListCursor();

	if (renderedList == NULL)
	{
		return;
	}

	*renderedList = block;
	DrawLevelOvr1P_SetRenderedListCursor(renderedList + 1);
}

static void DrawLevelOvr1P_TerminateRenderedListCursor(void)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListCursor();

	if (renderedList != NULL)
	{
		*renderedList = NULL;
		NativeMemTrack_ObserveRenderedQuadblocks(renderedList);
	}
}

static struct TextureLayout *Ovr226_800a1058_PrepareFullDynamicLowUv(struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	const int *indices = sDrawLevelOvr1PFullDynamicLowIndices;
	struct TextureLayout *texture = block->ptr_texture_low;

	// NOTE(aalhendi): Retail full-dynamic 0x800a0ef4 seeds low-LOD UVs before
	// choosing either the direct low quad or the near/transition helper table.
	DrawLevelOvr1P_Scratch()->selected4x1TableWord = 0;

	u32 uv0 = DrawLevelOvr1P_ReadWord(texture, 0);
	u32 uv1 = DrawLevelOvr1P_ReadWord(texture, 4);
	u32 uv2 = DrawLevelOvr1P_ReadWord(texture, 8);
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv1;
	DrawLevelOvr1P_Scratch()->uv.uv2.packed = uv2;
	projected[indices[0]].flags = (u16)uv0;
	projected[indices[1]].flags = (u16)uv1;
	projected[indices[2]].flags = (u16)uv2;
	projected[indices[3]].flags = (u16)(uv2 >> 16);

	return texture;
}

static u16 DrawLevelOvr1P_AverageFullDynamicUv(u16 uvA, u16 uvB)
{
	u8 u = (u8)((((u32)uvA & 0xff) + ((u32)uvB & 0xff)) >> 1);
	u8 v = (u8)((((u32)uvA >> 8) + ((u32)uvB >> 8)) >> 1);

	return DrawLevelOvr1P_PackUv(u, v);
}

static void DrawLevelOvr1P_AdjustFullDynamicMidUvs(struct DrawLevelOvr1PScratchVertex *projected)
{
	projected[4].flags = DrawLevelOvr1P_AverageFullDynamicUv(projected[0].flags, projected[1].flags);
	projected[5].flags = DrawLevelOvr1P_AverageFullDynamicUv(projected[0].flags, projected[2].flags);
	projected[6].flags = DrawLevelOvr1P_AverageFullDynamicUv(projected[1].flags, projected[2].flags);
	projected[7].flags = DrawLevelOvr1P_AverageFullDynamicUv(projected[1].flags, projected[3].flags);
	projected[8].flags = DrawLevelOvr1P_AverageFullDynamicUv(projected[2].flags, projected[3].flags);
}

static int DrawLevelOvr1P_DispatchFullDynamicHelperSequence(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                            struct DrawLevelOvr1PScratchVertex *projected, DrawLevelOvrRetailLabel handlerAddress,
                                                            struct TextureLayout *texture, int depth);

static int Ovr226_800a1ce8_EmitFullDynamicGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 struct TextureLayout *texture, int secondary)
{
	int triIndices[3];

	if (secondary)
	{
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOt(pb, primMem, block, projected, triIndices, faceIndex, texture, 0,
	                                                          sDrawLevelOvr1P_FullDynamicInheritedOtIndex, DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a1d6c_EmitFullDynamicGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                 struct TextureLayout *texture)
{
	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture, 0,
	                                                           sDrawLevelOvr1P_FullDynamicInheritedOtIndex, DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int Ovr226_800a1cc4_EmitFullDynamicDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                     struct TextureLayout *texture)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_229:
		return Ovr226_800a1ce8_EmitFullDynamicGT3Raw(pb, primMem, block, projected, indices, faceIndex, texture, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_229:
		return Ovr226_800a1ce8_EmitFullDynamicGT3Raw(pb, primMem, block, projected, indices, faceIndex, texture, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_229:
		return Ovr226_800a1d6c_EmitFullDynamicGT4Raw(pb, primMem, block, projected, indices, faceIndex, texture);
	default:
		return 1;
	}
}

static int Ovr226_800a1cc4_IsSplitGroundListADirectHandler(DrawLevelOvrRetailLabel handlerAddress)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_PRIMARY_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_229:
		return 1;
	default:
		return 0;
	}
}

static int Ovr226_800a1cc4_EmitFullDynamicDeepestDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                            struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                            struct TextureLayout *texture)
{
	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(DrawLevelOvr1P_Scratch()->directMask);

	if (!Ovr226_800a1cc4_IsSplitGroundListADirectHandler(handlerAddress))
	{
		return Ovr226_800a1cc4_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	int result = Ovr226_800a1cc4_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int Ovr226_800a1be8_DispatchFullDynamicNearSubdivision(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                              struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                              struct TextureLayout *texture, int depth, u32 directMask, u32 thresholdScratchOffset)
{
	(void)directMask;
	u32 nearMask = DrawLevelOvr1P_GetFaceSubdivisionMask(block, projected, indices, thresholdScratchOffset);
	if (nearMask == 0)
	{
		return Ovr226_800a1cc4_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	if (depth >= DRAW_LEVEL_OVR1P_MAX_NEAR_SUBDIV_DEPTH)
	{
		return Ovr226_800a1cc4_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	Ovr226_800a17d8_BuildFullDynamicSubdivisionFrame(sub, projected, indices);

	return DrawLevelOvr1P_DispatchFullDynamicHelperSequence(pb, primMem, block, sub, handlerAddress, texture, depth + 1);
}

static int DrawLevelOvr1P_EmitFullDynamicTerminalFaceSlotMode(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                              struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                              struct TextureLayout *texture, int depth, u32 allowedMask, int updateSlot)
{
	struct DrawLevelOvr1PFullDynamicRecursiveGate gate;

	if (updateSlot)
	{
		DrawLevelOvr1P_SetGridFaceSlot(projected, faceIndex);
	}

	// NOTE(aalhendi): Retail 0x800a18c0..0x800a19a8 owns the full-dynamic
	// packed-SXY cull, direct-mask fold, max-recursion direct handoff, and
	// recursive scratch 0x28 near-threshold selection.
	if (!Ovr226_800a18c0_FullDynamicRecursiveGate(projected, indices, allowedMask, &gate))
	{
		return 1;
	}

	if (gate.forceDirect)
	{
		return Ovr226_800a1cc4_EmitFullDynamicDeepestDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	return Ovr226_800a1be8_DispatchFullDynamicNearSubdivision(pb, primMem, block, projected, indices, faceIndex, texture, depth, gate.directMask, 0x28);
}

static int DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                                  struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                  struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFaceSlotMode(pb, primMem, block, projected, indices, faceIndex, texture, depth, allowedMask, 0);
}

static int Ovr226_800a19a8_SelectFullDynamicDirectSlot(struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int *indices,
                                                       struct TextureLayout **texture, u32 *directMask)
{
	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);

	if (DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(projected, indices, 4))
	{
		return 0;
	}

	*directMask = DrawLevelOvr1P_SelectDirectMask(block, projected, indices, tableWord, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
	DrawLevelOvr1P_Scratch()->directMask = *directMask;
	if (*directMask == 0)
	{
		return 0;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(block, projected, maxDepth, faceIndex);
	*texture = DrawLevelOvr1P_GetProjectedMidTexture(block, projected, faceIndex, maxDepth);

	if (*texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, *texture, tableWord);
	}

	return 1;
}

static int DrawLevelOvr1P_EmitFullDynamicSelectorFace(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                      struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth)
{
	struct TextureLayout *texture = NULL;
	int indices[4];
	u32 directMask;

	// NOTE(aalhendi): Retail 0x800a19a8..0x800a1be8 selects the top-level
	// full-dynamic face slot, rejects empty direct masks before texture/UV
	// selection, and uses scratch 0x24 for the first near-mask handoff.
	if (!Ovr226_800a19a8_SelectFullDynamicDirectSlot(block, projected, faceIndex, indices, &texture, &directMask))
	{
		return 1;
	}

	return Ovr226_800a1be8_DispatchFullDynamicNearSubdivision(pb, primMem, block, projected, indices, faceIndex, texture, depth, directMask, 0x24);
}

static int Ovr226_800a1534_EmitFullDynamicFace0(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], 0, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a1548_EmitFullDynamicFace1(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], 1, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a155c_EmitFullDynamicFace2(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], 2, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a1570_EmitFullDynamicFace3(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], 3, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a1584_EmitFullDynamicExtraFace0(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], 0, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a1598_EmitFullDynamicExtraFace1(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], 1, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a15ac_EmitFullDynamicExtraFace2(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], 2, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a15c0_EmitFullDynamicExtraFace3(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], 3, texture, depth,
	                                                              allowedMask);
}

static int Ovr226_800a15d4_FullDynamicHelperSlot0(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], 0, texture, depth,
	                                                            DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], 0, texture, depth,
	                                                            DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1534_EmitFullDynamicFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a1614_FullDynamicHelperSlot1(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a15ac_EmitFullDynamicExtraFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a15c0_EmitFullDynamicExtraFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a1634_FullDynamicHelperSlot3(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a1584_EmitFullDynamicExtraFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1598_EmitFullDynamicExtraFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a1654_FullDynamicHelperSlot7(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], 0, texture, depth,
	                                                            DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], 0, texture, depth,
	                                                            DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1570_EmitFullDynamicFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a1694_FullDynamicHelperSlot2(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a15c0_EmitFullDynamicExtraFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY))
	{
		return 0;
	}
	if (!Ovr226_800a1534_EmitFullDynamicFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a16bc_FullDynamicHelperSlot4(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a1598_EmitFullDynamicExtraFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY))
	{
		return 0;
	}
	if (!Ovr226_800a1534_EmitFullDynamicFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a16e4_FullDynamicHelperSlot9(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                  struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a15ac_EmitFullDynamicExtraFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY))
	{
		return 0;
	}
	if (!Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1570_EmitFullDynamicFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a170c_FullDynamicHelperSlot11(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                   struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (!Ovr226_800a1584_EmitFullDynamicExtraFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	if (!Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY))
	{
		return 0;
	}
	if (!Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	return Ovr226_800a1570_EmitFullDynamicFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int Ovr226_800a1734_FullDynamicDefaultHelper(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                    struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture, int depth)
{
	if (projected == CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET))
	{
		for (int faceIndex = 0; faceIndex < 4; faceIndex++)
		{
			if (!DrawLevelOvr1P_EmitFullDynamicSelectorFace(pb, primMem, block, projected, faceIndex, depth))
			{
				return 0;
			}
		}

		return 1;
	}

	DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
	if (!Ovr226_800a1534_EmitFullDynamicFace0(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 1);
	if (!Ovr226_800a1548_EmitFullDynamicFace1(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 2);
	if (!Ovr226_800a155c_EmitFullDynamicFace2(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 3);
	return Ovr226_800a1570_EmitFullDynamicFace3(pb, primMem, block, projected, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
}

static int DrawLevelOvr1P_DispatchFullDynamicHelperSequence(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                            struct DrawLevelOvr1PScratchVertex *projected, DrawLevelOvrRetailLabel handlerAddress,
                                                            struct TextureLayout *texture, int depth)
{
	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_229:
		return Ovr226_800a15d4_FullDynamicHelperSlot0(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_229:
		return Ovr226_800a1614_FullDynamicHelperSlot1(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_229:
		return Ovr226_800a1634_FullDynamicHelperSlot3(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_229:
		return Ovr226_800a1654_FullDynamicHelperSlot7(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_229:
		return Ovr226_800a1694_FullDynamicHelperSlot2(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_229:
		return Ovr226_800a16bc_FullDynamicHelperSlot4(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_229:
		return Ovr226_800a16e4_FullDynamicHelperSlot9(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_229:
		return Ovr226_800a170c_FullDynamicHelperSlot11(pb, primMem, block, projected, texture, depth);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_229:
		return Ovr226_800a1734_FullDynamicDefaultHelper(pb, primMem, block, projected, texture, depth);
	default:
		return 1;
	}
}

static u32 Ovr226_800a10dc_SelectFullDynamicTopNearMask(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, sDrawLevelOvr1PFullDynamicLowIndices, 0x14);
}

static int Ovr226_800a1338_DispatchFullDynamicLowDirect(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                        struct DrawLevelOvr1PScratchVertex *projected, struct TextureLayout *texture)
{
	const int *indices = sDrawLevelOvr1PFullDynamicLowIndices;
	u32 directMask;

	if (DrawLevelOvr1P_IsProjectedPolyOffscreenPacked(projected, indices, 4))
	{
		return 1;
	}

	directMask = DrawLevelOvr1P_SelectDirectMask(block, projected, indices, 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
	DrawLevelOvr1P_Scratch()->directMask = directMask;
	if (directMask == 0)
	{
		return 1;
	}

	return Ovr226_800a1cc4_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, -1, texture);
}

static void Ovr226_800a11e0_ProjectFullDynamicLastPair(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	struct LevVertex *vertex7 = &vertices[block->index[7]];
	struct LevVertex *vertex8 = &vertices[block->index[8]];
	u32 depth7;
	u32 depth8;

	DrawLevelOvr1P_CopySourceVertex(&projected[7], vertex7);
	DrawLevelOvr1P_CopySourceVertex(&projected[8], vertex8);

	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Vertex(0, block->index[7], &vertex7->pos);
		LevelProjection_Vertex(1, block->index[8], &vertex8->pos);
	}
	else
	{
		// NOTE(aalhendi): Retail 0x800a11e0 uses ldv01, preserving V2 from vertex 6.
		MTC2(DrawLevelOvr1P_ReadPackedWord(&vertex7->pos.x), 0);
		MTC2(DrawLevelOvr1P_ReadPackedWord(&vertex7->pos.z), 1);
		MTC2(DrawLevelOvr1P_ReadPackedWord(&vertex8->pos.x), 2);
		MTC2(DrawLevelOvr1P_ReadPackedWord(&vertex8->pos.z), 3);
		NativeGte_ProjectLevelTriple(block->index[7], block->index[8], block->index[6]);
	}
	LevelScreen_Store(&projected[7].posScreen[0], 0);
	LevelScreen_Store(&projected[8].posScreen[0], 1);
	depth7 = LevelScreen_Depth(0);
	depth8 = LevelScreen_Depth(1);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[7], depth7);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[8], depth8);
}

static void Ovr226_800a1128_ProjectFullDynamicHighGrid(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	Ovr226_800a0f78_ProjectVertexTripleFullDepth(vertices, block, projected, 4, 5, 6);
	Ovr226_800a11e0_ProjectFullDynamicLastPair(vertices, block, projected);
}

static int Ovr226_800a1128_DispatchFullDynamicTransitionGrid(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                             struct LevVertex *vertices, struct DrawLevelOvr1PScratchVertex *projected, u32 nearMask,
                                                             struct TextureLayout *texture)
{
	Ovr226_800a1128_ProjectFullDynamicHighGrid(vertices, block, projected);
	DrawLevelOvr1P_AdjustFullDynamicMidVertices(projected, vertices, block);
	DrawLevelOvr1P_AdjustFullDynamicMidUvs(projected);

	return DrawLevelOvr1P_DispatchFullDynamicHelperSequence(
	    pb, primMem, block, projected, DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST), texture, 0);
}

static const struct LevelSectorResult *preparedSurfaces;

static u32 DrawLevelOvr1P_SurfaceBlend(const struct TextureLayout *texture)
{
	return DrawLevelOvr1P_SelectRawPrimitiveCode((u32)texture->tpage << 16, NATIVE_LEVEL_BLEND, 0);
}

// Native static surfaces need only depth for the mixed scene's ordering table.
// The shader projects the resident corners. Transition grids still own near LOD.
static bool DrawLevelOvr1P_SubmitSurface(struct PushBuffer *pb, struct PrimMem *memory, const struct QuadBlock *block,
                                          const struct LevelSectorJob *job, enum LevelRepeat *transitionRepeat)
{
	size_t number;
	if (!LevelFaces_StaticBlock(block, &number) || number >= NATIVE_LEVEL_BASE_LIMIT / len(block->index))
	{
		return false;
	}

	const struct LevelSurfaceResult result = preparedSurfaces ? preparedSurfaces[number].surface : LevelSectors_Project(job, number, NULL);
	const int farthest = result.farthest;
	const enum LevelRepeat repeat = residentMesh.surfaces[number].repeat;
	if (!result.outside && (!farthest || repeat == LEVEL_REPEAT_GRID ||
	                        (repeat != LEVEL_REPEAT_NONE && result.first != result.second)))
	{
		*transitionRepeat = repeat;
		return false;
	}
	const bool first = result.first;
	const bool second = result.second;
	if (!first && !second)
	{
#if defined(CTR_DIAGNOSTICS)
		residentMesh.surfaceCulls++;
#endif
		return true;
	}

	static const int outer[] = {0, 1, 2, 3};
	struct NativeLevelCommand *cmd = memory->cursor;
	LevelFaces_GridCommand(cmd, number * len(block->index), outer, block->ptr_texture_low, first, second, false,
	                       DrawLevelOvr1P_SurfaceBlend(block->ptr_texture_low));
	const int slot = DrawLevelOvr1P_GetProjectedOtIndex(block, NULL, farthest, -1);
	if (first && second && repeat != LEVEL_REPEAT_NONE)
	{
		// Native quad order is perimeter order. Share the authored middle edge.
		static const u8 rows[2][4] = {{0, 1, 7, 5}, {5, 7, 3, 2}};
		static const u8 columns[2][4] = {{0, 4, 8, 2}, {4, 1, 3, 8}};
		const u8 (*tiles)[4] = repeat == LEVEL_REPEAT_ROWS ? rows : columns;
		memcpy(cmd->corners, tiles[0], sizeof(cmd->corners));
		DrawLevelOvr1P_AddRawPrimToOt(memory, cmd, NativeCommand_Header(NATIVE_LEVEL_WORDS), &pb->ptrOT[slot]);
		cmd[1] = cmd[0];
		cmd++;
		memcpy(cmd->corners, tiles[1], sizeof(cmd->corners));
#if defined(CTR_DIAGNOSTICS)
		residentMesh.surfaceDraws++;
#endif
	}
	DrawLevelOvr1P_AddRawPrimToOt(memory, cmd, NativeCommand_Header(NATIVE_LEVEL_WORDS), &pb->ptrOT[slot]);
	memory->cursor = cmd + 1;
#if defined(CTR_DIAGNOSTICS)
	residentMesh.surfaceDraws++;
#endif
	return true;
}

static int Ovr226_800a0f78_EmitFullDynamicQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                    struct LevVertex *vertices, const struct LevelSectorJob *job)
{
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	enum LevelRepeat repeat = LEVEL_REPEAT_NONE;
	if (drawingMesh && nativeLevelFaces.direct && DrawLevelOvr1P_SubmitSurface(pb, primMem, block, job, &repeat))
	{
		return 1;
	}
	Ovr226_800a0f78_ProjectFullDynamicLowQuad(vertices, block, projected);
	struct TextureLayout *texture = Ovr226_800a1058_PrepareFullDynamicLowUv(block, projected);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, sDrawLevelOvr1PFullDynamicLowIndices);
	DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(block, projected, maxDepth, -1);
	u32 nearMask = Ovr226_800a10dc_SelectFullDynamicTopNearMask(projected);
	nearMask = LevelSurface_TransitionMask(repeat, nearMask);

	if (nearMask == 0)
	{
		return Ovr226_800a1338_DispatchFullDynamicLowDirect(pb, primMem, block, projected, texture);
	}

	return Ovr226_800a1128_DispatchFullDynamicTransitionGrid(pb, primMem, block, vertices, projected, nearMask, texture);
}

static void Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(const int *visFaceList, const struct QuadBlock *block)
{
	u32 blockID = (u16)block->blockID;
	const u32 *word = (const u32 *)((const u8 *)visFaceList + ((blockID >> 3) & ~3u));

	DrawLevelOvr1P_Scratch()->visibilityWordPtr32 = (u32)(u32)word;
	DrawLevelOvr1P_Scratch()->visibilityBitIndex = blockID & 0x1f;
	DrawLevelOvr1P_Scratch()->visibilityWord = *word;
}

static int Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit(void)
{
	s32 bitIndex = DrawLevelOvr1P_Scratch()->visibilityBitIndex;
	u32 word = DrawLevelOvr1P_Scratch()->visibilityWord;
	u32 shifted;

	if (bitIndex < 0)
	{
		u32 *wordPtr = (u32 *)(u32)DrawLevelOvr1P_Scratch()->visibilityWordPtr32;

		bitIndex = 0x1f;
		word = wordPtr[1];
		wordPtr++;
		DrawLevelOvr1P_Scratch()->visibilityWordPtr32 = (u32)(u32)wordPtr;
		DrawLevelOvr1P_Scratch()->visibilityWord = word;
	}

	shifted = word << bitIndex;
	DrawLevelOvr1P_Scratch()->visibilityBitIndex = bitIndex - 1;
	return (s32)shifted < 0;
}

static int Ovr226_800a0ef4_DrawFullDynamicBspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                  const int *visFaceList)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct LevelSectorJob job = {0};
	if (drawingMesh && nativeLevelFaces.direct)
	{
		job.mesh = &residentMesh;
		job.vertices = residentVertices;
		job.matrix = pb->matrix_ViewProj;
		job.threshold = DrawLevelOvr1P_RenderScratch()->depthScale;
		job.view = residentMesh.surfaceView;
	}
	while (slot)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		if (quadCount > 0)
		{
			Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(visFaceList, block);
		}

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_FULL_DYNAMIC))
			{
				return 0;
			}

			if (Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit() && !Chaos_HideCameraQuadBlock(pb, block, mesh->ptrVertexArray))
			{
				if (!Ovr226_800a0f78_EmitFullDynamicQuadBlock(pb, primMem, block, vertices, &job))
				{
					return 0;
				}
			}

			block++;
			quadCount--;
			DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		}

		slot = slot->next;
	}
	return 1;
}

static void DrawLevelOvr1P_SetSplitGroundThresholdScratch(void)
{
	RenderLevelLod_InitSplitGround(DrawLevelOvr1P_RenderScratch(), g_config.increaseDrawDistance);
}

static int DrawLevelOvr1P_ProjectSplitGroundListALowGrid(struct LevVertex *vertices, const struct QuadBlock *block,
                                                         struct DrawLevelOvr1PScratchVertex *projected)
{
	DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
	if (DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 0, 1, 2, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS))
	{
		return 1;
	}

	DrawLevelOvr1P_SetActiveDrawOrderLow(block);
	return DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 3, 4, 5, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS);
}

static int DrawLevelOvr1P_ProjectSplitGroundListATransitionGrid(struct LevVertex *vertices, const struct QuadBlock *block,
                                                                struct DrawLevelOvr1PScratchVertex *projected)
{
	if (DrawLevelOvr1P_ProjectListVertexTriple(vertices, block, projected, 6, 7, 8, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS))
	{
		return 1;
	}

	DrawLevelOvr1P_AdjustFullDynamicMidUvs(projected);
	return 0;
}

static int DrawLevelOvr1P_EmitSplitGroundListAQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectSplitGroundListALowGrid(vertices, block, projected))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	struct TextureLayout *texture = Ovr226_800a1058_PrepareFullDynamicLowUv(block, projected);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, sDrawLevelOvr1PFullDynamicLowIndices);
	DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(block, projected, maxDepth, -1);
	u32 nearMask = Ovr226_800a10dc_SelectFullDynamicTopNearMask(projected);
	if (nearMask == 0)
	{
		return Ovr226_800a1338_DispatchFullDynamicLowDirect(pb, primMem, block, projected, texture);
	}

	if (DrawLevelOvr1P_ProjectSplitGroundListATransitionGrid(vertices, block, projected))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	return DrawLevelOvr1P_DispatchFullDynamicHelperSequence(
	    pb, primMem, block, projected, DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST), texture, 0);
}

static int DrawLevelOvr1P_DrawSplitGroundListABspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                      const int *visFaceList)
{
	DrawLevelOvr1P_SetSplitGroundThresholdScratch();

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
			{
				return 0;
			}

			if (Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit() && !Chaos_HideCameraQuadBlock(pb, block, mesh->ptrVertexArray))
			{
				if (!DrawLevelOvr1P_EmitSplitGroundListAQuadBlock(pb, primMem, mesh, block))
				{
					return 0;
				}
			}

			block++;
			quadCount--;
			DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		}

		slot = slot->next;
	}

	DrawLevelOvr1P_TerminateRenderedListCursor();
	return 1;
}

static int Ovr226_800a3738_EmitGround4x1ListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_FACE))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	for (int faceIndex = 0; faceIndex < 4; faceIndex++)
	{
		if (!DrawLevelOvr1P_Emit4x1ListSelectedFace(pb, primMem, projected, block, faceIndex))
		{
			return 0;
		}
	}

	return 1;
}

static u32 DrawLevelOvr1P_GetBspListReserve(int role)
{
	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X1;

	case DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X2;

	default:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT;
	}
}

static u32 DrawLevelOvr1P_GetNonWaterRenderedListReserve(int role)
{
	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X1;

	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_4X2;

	default:
		return DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT;
	}
}

static enum DrawLevelOvr1PGridSlotMode DrawLevelOvr1P_GetNonWaterRenderedListSlotMode(int role)
{
	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED:
	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
		return DRAW_LEVEL_OVR1P_GRID_SLOT_FACE;

	default:
		return DRAW_LEVEL_OVR1P_GRID_SLOT_WORD;
	}
}

static int DrawLevelOvr1P_NonWaterRenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                           struct QuadBlock *block, int faceIndex, int role)
{
	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED:
		return Ovr226_800a47f4_Ground4x1RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
		return Ovr226_800a6740_Ground4x2RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED:
		return Ovr226_800a8380_DynamicRenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	default:
		return Ovr226_800a9fa0_Quad4x4RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);
	}
}

static int DrawLevelOvr1P_DrawNonWaterRenderedList(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                   int role)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();
	u32 reserve = DrawLevelOvr1P_GetNonWaterRenderedListReserve(role);
	enum DrawLevelOvr1PGridSlotMode slotMode = DrawLevelOvr1P_GetNonWaterRenderedListSlotMode(role);

	if (renderedList == NULL)
	{
		return 1;
	}

	while (1)
	{
		struct QuadBlock *block = *renderedList;

		if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, reserve))
		{
			return 0;
		}

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0);
		if (block == NULL)
		{
			return 1;
		}

		DrawLevelOvr1P_ProjectRenderedGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, slotMode);

		for (int faceIndex = 0; faceIndex < 4; faceIndex++)
		{
			if (!DrawLevelOvr1P_NonWaterRenderedSelectorNearGate(pb, primMem, projected, block, faceIndex, role))
			{
				return 0;
			}
		}

		renderedList++;
	}
}

static int Ovr226_800a5030_EmitGround4x2ListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_FACE))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	for (int faceIndex = 0; faceIndex < 4; faceIndex++)
	{
		if (!Ovr226_800a58ec_Ground4x2SelectorNearGate(pb, primMem, projected, block, faceIndex))
		{
			return 0;
		}
	}

	return 1;
}

static int Ovr226_800a6fd0_EmitDynamicListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_WORD))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	for (int faceIndex = 0; faceIndex < 4; faceIndex++)
	{
		if (!Ovr226_800a7668_DynamicListSelectorNearGate(pb, primMem, projected, block, faceIndex))
		{
			return 0;
		}
	}

	return 1;
}

static int Ovr226_800a8bf0_EmitWideDynamicQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_WORD))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	for (int faceIndex = 0; faceIndex < 4; faceIndex++)
	{
		if (!Ovr226_800a9288_WideDynamicSelectorNearGate(pb, primMem, projected, block, faceIndex))
		{
			return 0;
		}
	}

	return 1;
}

static u32 DrawLevelOvr1P_GridMode(const struct QuadBlock *block, int face)
{
	return (block->draw_order_low >> sDrawLevelOvr1P4x1FaceSelectors[face].drawOrderShift) & 0x1f;
}

// A fourth inline layout can be sampled directly. Tiled detail uses
// the same slot for a pointer and needs the subdivision path.
static bool DrawLevelOvr1P_InlineDetail(const struct TextureLayout *texture)
{
	return DrawLevelOvr1P_IsNativeLevelSpan((u32)texture, sizeof(struct IconGroup4)) &&
	       !DrawLevelOvr1P_TreatAsRetailNegativeTextureWord(DrawLevelOvr1P_MosaicWord(texture));
}

static bool DrawLevelOvr1P_CanSubmitGrid(const struct QuadBlock *block, size_t number, struct LevelSurface *surface)
{
	if (number >= NATIVE_LEVEL_BASE_LIMIT / len(block->index))
	{
		return false;
	}
	surface->nearGrid = true;
	for (size_t face = 0; face < len(block->ptr_texture_mid); face++)
	{
		// Modes above seven are partial triangles with different topology.
		if (DrawLevelOvr1P_GridMode(block, face) > 7)
		{
			return false;
		}
		const u32 mid = (u32)block->ptr_texture_mid[face];
		if (mid & 1)
		{
			surface->animatedTexture = true;
		}
		else if ((mid & 3) || !DrawLevelOvr1P_IsNativeLevelSpan(mid, 3 * sizeof(struct TextureLayout)) ||
		         !DrawLevelOvr1P_IsPlausibleTextureLayout(block->ptr_texture_mid[face]))
		{
			return false;
		}
		else if (surface->nearGrid)
		{
			surface->nearGrid = DrawLevelOvr1P_InlineDetail(block->ptr_texture_mid[face]);
		}
	}
	return true;
}

// Resolve every animated slot before issuing the first command. A missing
// frame must leave the entire block available to the overlay.
static bool DrawLevelOvr1P_GridTextures(const struct QuadBlock *block, struct TextureLayout **textures, bool *inlineDetail)
{
	for (size_t face = 0; face < len(block->ptr_texture_mid); face++)
	{
		const u32 mid = (u32)block->ptr_texture_mid[face];
		// Static slots were validated by CanSubmitGrid. Reuse repeated animation
		// slots only within this block so the next draw sees the current frame.
		if (!(mid & 1))
		{
			textures[face] = block->ptr_texture_mid[face];
		}
		else if (face && block->ptr_texture_mid[face] == block->ptr_texture_mid[face - 1])
		{
			textures[face] = textures[face - 1];
		}
		else
		{
			textures[face] = DrawLevelOvr1P_ResolveTexturePointerChecked(mid, 3);
			if (!textures[face])
			{
				return false;
			}
			// Only the active animation frame determines this draw's detail.
			if (*inlineDetail)
			{
				*inlineDetail = DrawLevelOvr1P_InlineDetail(textures[face]);
			}
		}
	}
	return true;
}

static bool DrawLevelOvr1P_GridDepths(const struct PushBuffer *pb, const struct LevVertex *vertices, const u16 *indices,
                                      int nearDepth, u16 *depth)
{
	for (size_t i = 0; i < len(((struct QuadBlock *)0)->index); i++)
	{
		const s64 z = LevelSectors_Depth(&pb->matrix_ViewProj, &vertices[indices[i]].pos);
		if (z < nearDepth || z <= 0 || z > UINT16_MAX)
		{
			return false;
		}
		depth[i] = (u16)z;
	}
	return true;
}

static bool DrawLevelOvr1P_SubmitGrid(struct PushBuffer *pb, struct PrimMem *memory, const struct QuadBlock *block, size_t number)
{
	struct LevelSurface *surface = &residentMesh.surfaces[number];
	const u16 *indices = residentMesh.indices[number];
	const bool animated = residentMesh.animated[number];
	const struct LevVertex *vertices = animated ? drawingMesh->ptrVertexArray : residentVertices;
	u16 localDepth[len(block->index)];
	const u16 *depth = localDepth;
	const struct MainRenderLevelGeometryScratch *lod = DrawLevelOvr1P_RenderScratch();
	bool inlineDetail = surface->nearGrid && !animated;
	struct TextureLayout *textures[4];
	if (surface->animatedTexture && !DrawLevelOvr1P_GridTextures(block, textures, &inlineDetail))
	{
		return false;
	}
	const int minimum = inlineDetail ? DrawLevelOvr1P_GetDepthClipThreshold() : lod->topLevelNearDepthThreshold;
	if (preparedSurfaces && !animated)
	{
		const struct LevelSectorResult *result = &preparedSurfaces[number];
		if (!result->minimum || result->minimum < minimum)
		{
			return false;
		}
		depth = result->depth;
	}
	else if (!DrawLevelOvr1P_GridDepths(pb, vertices, indices, minimum, localDepth))
	{
		return false;
	}
	u32 base = number * len(block->index);
	if (animated)
	{
		LevelSurface_Build(surface, vertices, indices);
		if (LevelSurface_Outside(surface, &residentMesh.surfaceView))
		{
			return true;
		}
		base = nativeLevelFaces.pointCount;
		if (!LevelFaces_GridPoints(vertices, indices))
		{
			return false;
		}
#if defined(CTR_DIAGNOSTICS)
		residentMesh.animatedGrids++;
#endif
	}
#if defined(CTR_DIAGNOSTICS)
	residentMesh.animatedTextures += surface->animatedTexture;
#endif
	for (int face = 0; face < 4; face++)
	{
		const int *corners = sDrawLevelOvr1PGridFaceIndices[face];
		const SVec3 *anchor = &vertices[indices[corners[1]]].pos;
		const double *eye = residentMesh.surfaceView.eye;
		bool first = surface->doubleSided || LevelSurface_Front(surface->gridNormal[face][0], eye, anchor);
		bool second = surface->doubleSided || LevelSurface_Front(surface->gridNormal[face][1], eye, anchor);
		if (!first && !second)
		{
			continue;
		}
		int farthest = 0;
		for (int i = 0; i < 4; i++)
		{
			if (depth[corners[i]] > farthest)
			{
				farthest = depth[corners[i]];
			}
		}
		const u32 mode = DrawLevelOvr1P_GridMode(block, face);
		int ordered[4];
		bool mirror = false;
		if (mode)
		{
			const u32 word = R226.scratchInitTable[mode];
			LevelFaces_OrientGrid(word, corners, ordered, &first, &second);
			corners = ordered;
			mirror = (word & (1u << 23)) != 0;
#if defined(CTR_DIAGNOSTICS)
			residentMesh.orientedGrids++;
#endif
		}
		struct TextureLayout *mid = surface->animatedTexture ? textures[face] : block->ptr_texture_mid[face];
		const struct TextureLayout *texture = mid + LevelSurface_MidLod(lod, farthest, inlineDetail);
		struct NativeLevelCommand *cmd = memory->cursor;
		LevelFaces_GridCommand(cmd, base, corners, texture, first, second, mirror, DrawLevelOvr1P_SurfaceBlend(texture));
		if (animated)
		{
			cmd->corners[0] |= NATIVE_LEVEL_GENERATED;
		}
		const int slot = DrawLevelOvr1P_GetProjectedOtIndex(block, NULL, farthest, face);
		DrawLevelOvr1P_AddRawPrimToOt(memory, cmd, NativeCommand_Header(NATIVE_LEVEL_WORDS), &pb->ptrOT[slot]);
		memory->cursor = cmd + 1;
#if defined(CTR_DIAGNOSTICS)
		residentMesh.gridDraws++;
#endif
	}
	return true;
}

static int DrawLevelOvr1P_EmitBspListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block, int role)
{
	size_t number;
	if (drawingMesh && nativeLevelFaces.direct && LevelFaces_Block(block, &number))
	{
		if (!residentMesh.animated[number] &&
		    (preparedSurfaces ? preparedSurfaces[number].surface.outside : LevelSurface_Outside(&residentMesh.surfaces[number], &residentMesh.surfaceView)))
		{
#if defined(CTR_DIAGNOSTICS)
			residentMesh.surfaceCulls++;
#endif
			return 1;
		}
		if (residentMesh.surfaces[number].directGrid && DrawLevelOvr1P_SubmitGrid(pb, primMem, block, number))
		{
			return 1;
		}
	}

	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST:
		return Ovr226_800a3738_EmitGround4x1ListQuadBlock(pb, primMem, mesh, block);

	case DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST:
		return Ovr226_800a5030_EmitGround4x2ListQuadBlock(pb, primMem, mesh, block);

	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_LIST:
		return Ovr226_800a6fd0_EmitDynamicListQuadBlock(pb, primMem, mesh, block);

	default:
		return Ovr226_800a8bf0_EmitWideDynamicQuadBlock(pb, primMem, mesh, block);
	}
}

static int DrawLevelOvr1P_DrawBspListQuadBlocks(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                const int *visFaceList, int role)
{
	if (sDrawLevelOvr1P_ListHandlersSeedRenderedCursor)
	{
		DrawLevelOvr1P_SetRenderedListCursor(DrawLevelOvr1P_GetRenderedOverflowBase());
	}

	u32 reserve = DrawLevelOvr1P_GetBspListReserve(role);

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, reserve))
			{
				return 0;
			}

			if (Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit() && !Chaos_HideCameraQuadBlock(pb, block, mesh->ptrVertexArray))
			{
				if (!DrawLevelOvr1P_EmitBspListQuadBlock(pb, primMem, mesh, block, role))
				{
					return 0;
				}
			}

			block++;
			quadCount--;
			DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		}

		slot = slot->next;
	}

	DrawLevelOvr1P_TerminateRenderedListCursor();
	return 1;
}

static struct QuadBlock **DrawLevelOvr1P_GetRenderedListForRole(struct DrawLevelOvr1PRenderList *renderList, int role)
{
	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_FULL_DYNAMIC_LIST:
		// NOTE(aalhendi): Retail 0x800a0e7c clears 0x80096404 for every
		// empty bucket, including full-dynamic which has no rendered slot.
		return DrawLevelOvr1P_GetRenderedOverflowBase();
	case DRAW_LEVEL_OVR1P_BUCKET_4X4_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_4X4_RENDERED:
		return renderList->list[0].ptrQuadBlocksRendered;
	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED:
		return renderList->list[1].ptrQuadBlocksRendered;
	case DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
		return renderList->list[2].ptrQuadBlocksRendered;
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED:
		return renderList->list[3].ptrQuadBlocksRendered;
	case DRAW_LEVEL_OVR1P_BUCKET_WATER_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_WATER_RENDERED:
		return renderList->list[4].ptrQuadBlocksRendered;
	default:
		return NULL;
	}
}

static void DrawLevelOvr1P_ClearRenderedListForRole(struct DrawLevelOvr1PRenderList *renderList, int role)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListForRole(renderList, role);

	if (renderedList != NULL)
	{
		*renderedList = NULL;
	}
}

static u32 Ovr226_800a262c_SelectWaterDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask)
{
	u32 directMask = 0;

	// NOTE(aalhendi): Retail 0x800a261c..0x800a2658 tests full color words at
	// scratch vertex +0x8, then masks the two water GT3 direct bits through t2.
	if ((DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[0]]) | DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[1]]) |
	     DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[2]])) != 0)
	{
		directMask |= DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	}

	if ((DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[1]]) | DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[2]]) |
	     DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[3]])) != 0)
	{
		directMask |= DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;
	}

	return directMask & allowedMask;
}

static u32 Ovr226_800a262c_SelectAndStoreWaterDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask)
{
	u32 directMask = Ovr226_800a262c_SelectWaterDirectMask(projected, indices, allowedMask);

	DrawLevelOvr1P_Scratch()->directMask = directMask;
	return directMask;
}

static void DrawLevelOvr1P_BuildGridSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                     const int *indices, int writeClipBytes)
{
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]], writeClipBytes);
}

static void Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                            const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a24e8_BuildWaterListSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                           const int *indices)
{
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                                const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	DrawLevelOvr1P_ProjectMidpoint(dstMid, srcA, srcB, dstA, NULL);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	LevelScreen_Store(&dstMid->posScreen[0], 2);
	depth = LevelScreen_Depth(2);
	DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void Ovr226_800a2fe4_BuildWaterRenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                               const int *indices)
{
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void DrawLevelOvr1P_BuildGridSubdivisionFrame4x4(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                        const int *indices, int writeClipBytes)
{
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]], writeClipBytes);
	// NOTE(aalhendi): Retail 4x4 helpers build the center from edge midpoints.
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[4], &sub[6], &sub[4], &sub[8], writeClipBytes);
}

static int Ovr226_800a25d0_WaterListFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth, u32 allowedMask,
                                             u32 *inheritedOtEntry);

static const int *Ovr226_800a22a4_GetWaterListLeafWrapperIndices(DrawLevelOvrRetailLabel handlerLabel)
{
	// NOTE(aalhendi): Retail water-list leaf wrappers 0x800a22a4..0x800a2330
	// are contiguous 0x14-byte labels selecting Face[0..3], then Extra[0..3].
	if ((handlerLabel < DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_FACE0) || (handlerLabel > DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_EXTRA3))
	{
		return NULL;
	}

	u32 offset = handlerLabel - DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_FACE0;
	if ((offset % DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_STRIDE) != 0)
	{
		return NULL;
	}

	u32 index = offset / DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_STRIDE;
	if (index < 4)
	{
		return sDrawLevelOvr1PGridFaceIndices[index];
	}

	return sDrawLevelOvr1PGridExtraFaceIndices[index - 4];
}

static int Ovr226_800a22a4_DispatchWaterListHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                           DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	int slot = handlerSlot;
	const int *leafIndices = Ovr226_800a22a4_GetWaterListLeafWrapperIndices(handlerLabel);

	if (leafIndices != NULL)
	{
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, leafIndices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0_ALIAS_B:
		slot = 0;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1_ALIAS_B:
		slot = 1;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2_ALIAS_B:
		slot = 2;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3_ALIAS_B:
		slot = 3;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4_ALIAS_B:
		slot = 4;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7_ALIAS_B:
		slot = 7;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9_ALIAS_B:
		slot = 9;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11_ALIAS_B:
		slot = 11;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5_ALIAS_B:
		slot = 5;
		break;
	default:
		break;
	}

	// NOTE(aalhendi): Retail 0x800a22a4..0x800a24a4 wrappers are selected by
	// copied setup0 scratch addresses and pass their own t2 direct-mask
	// constants into shared face helper 0x800a25d0.
	switch (slot)
	{
	case 0:
		// 0x800a2344
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 1:
		// 0x800a2384
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 2:
		// 0x800a2404
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 3:
		// 0x800a23a4
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 4:
		// 0x800a242c
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 7:
		// 0x800a23c4
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 9:
		// 0x800a2454
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 11:
		// 0x800a247c
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	default:
		break;
	}

	// 0x800a24a4
	DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], 0, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 1);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], 1, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 2);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], 2, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 3);
	return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], 3, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                         inheritedOtEntry);
}

static int Ovr226_800a27dc_EmitWaterListGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int secondary,
                                               u32 *inheritedOtEntry)
{
	int triIndices[3];

	(void)pb;
	(void)faceIndex;

	if (secondary)
	{
		// NOTE(aalhendi): Retail label 0x800a27d4 does `s3=s4; s4=s6`
		// before falling through to the fixed-code GT3 writer at 0x800a27dc.
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, triIndices, 3);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	DrawLevelOvr1P_EmitDirectFace(primMem, inheritedOtEntry, block, projected, triIndices, 3, 0x36, uv0, uv1, uv2);
	return 1;
}

static int Ovr226_800a2850_EmitWaterListGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, u32 *inheritedOtEntry)
{
	(void)pb;
	(void)faceIndex;

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 4);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	DrawLevelOvr1P_EmitDirectFace(primMem, inheritedOtEntry, block, projected, indices, 4, 0x3e, uv0, uv1, uv2);
	return 1;
}

static int Ovr226_800a27b8_EmitWaterListDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	// NOTE(aalhendi): 227/228/229 water-list direct tables use shifted retail
	// labels with the same packet ABI; alias them to the owned native writers.
	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_229:
		return Ovr226_800a27dc_EmitWaterListGT3Raw(pb, primMem, block, projected, indices, faceIndex, 0, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_229:
		return Ovr226_800a27dc_EmitWaterListGT3Raw(pb, primMem, block, projected, indices, faceIndex, 1, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_229:
		return Ovr226_800a2850_EmitWaterListGT4Raw(pb, primMem, block, projected, indices, faceIndex, inheritedOtEntry);
	default:
		return 1;
	}
}

static int Ovr226_800a2660_WaterListNearDispatch(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		// NOTE(aalhendi): Retail 0x800a265c preserves the current t2 mask,
		// and 0x800a2668 jumps directly to the direct table at 0x800a27b8
		// when the recursion frame reaches scratch 0x324.
		DrawLevelOvr1P_Scratch()->directMask = allowedMask;
		return Ovr226_800a27b8_EmitWaterListDirectTail(pb, primMem, block, projected, indices, faceIndex, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	// NOTE(aalhendi): Retail 0x800a272c..0x800a27a4 advances by 0xb8,
	// builds five 0x800a24e8 midpoint pairs, then jumps through scratch 0x148.
	Ovr226_800a24e8_BuildWaterListSubdivisionFrame(sub, projected, indices);

	return Ovr226_800a22a4_DispatchWaterListHelperWrappers(pb, primMem, block, sub, faceIndex, depth + 1, handlerLabel, handlerSlot, allowedMask,
	                                                       inheritedOtEntry);
}

static int Ovr226_800a25d0_WaterListFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth, u32 allowedMask,
                                             u32 *inheritedOtEntry)
{
	// NOTE(aalhendi): Retail 0x800a25d0..0x800a27b8 owns the shared water-list
	// face gate: packed rectangle reject, color-derived direct mask, top-frame
	// OT inheritance, near-mask selection, and recursive child dispatch.
	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, projected, indices))
	{
		return 1;
	}

	u32 directMask = Ovr226_800a262c_SelectAndStoreWaterDirectMask(projected, indices, allowedMask);
	if (directMask == 0)
	{
		return 1;
	}

	u32 *faceOtEntry = Ovr226_800a2690_ResolveWaterListInheritedOtEntry(pb, block, projected, indices, faceIndex, inheritedOtEntry);
	u32 nearMask = DrawLevelOvr1P_GetProjectedWaterNearMask(projected, indices);
	if (nearMask != 0)
	{
		DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST);
		int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);

		return Ovr226_800a2660_WaterListNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, handlerLabel, handlerSlot, directMask,
		                                             faceOtEntry);
	}

	return Ovr226_800a27b8_EmitWaterListDirectTail(pb, primMem, block, projected, indices, faceIndex, faceOtEntry);
}

static void Ovr226_800a1e30_SeedWaterListState(void)
{
	const struct TextureLayout *waterEnvMap = (const struct TextureLayout *)(u32)DrawLevelOvr1P_Scratch()->waterEnvMapPtr32;

	// NOTE(aalhendi): Retail 0x800a1e30 uses the global 1P retry list, not the
	// current render-list field, before walking the water BSP list.
	if (sDrawLevelOvr1P_ListHandlersSeedRenderedCursor)
	{
		DrawLevelOvr1P_SetRenderedListCursor(DrawLevelOvr1P_GetRenderedOverflowBase());
	}
	if (g_config.renderer != RENDERER_NATIVE)
	{
		CTC2(0, 21);
		CTC2(0, 22);
		CTC2(0, 23);
	}
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = DrawLevelOvr1P_ReadPackedWord((const u8 *)waterEnvMap + 0);
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = DrawLevelOvr1P_ReadPackedWord((const u8 *)waterEnvMap + 4);
}

static void Ovr226_800a1e74_SeedWaterVisibilityScratch(const int *visFaceList, const struct QuadBlock *block)
{
	Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(visFaceList, block);
}

static int Ovr226_800a1eb0_ConsumeWaterVisibilityBit(void)
{
	return Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit();
}

// Water uses animated UVs, per-vertex fading and its own OT depth rule.
// Only draw a complete unsplit grid here. Near faces still use the water wrappers.
static bool DrawLevelOvr1P_SubmitWaterGrid(struct PushBuffer *pb, struct PrimMem *memory, const struct QuadBlock *block,
                                            const struct LevVertex *vertices, struct DrawLevelOvr1PScratchVertex *grid)
{
	u16 depth[len(block->index)];
	const int nearDepth = DrawLevelOvr1P_SubdivisionThreshold(0x24);
	if (!DrawLevelOvr1P_GridDepths(pb, vertices, block->index, nearDepth, depth))
	{
		return false;
	}
	for (size_t i = 0; i < len(block->index); i++)
	{
		DrawLevelOvr1P_CopyProjectedSource(&vertices[block->index[i]], &grid[i], DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS, 1);
		grid[i].depth = depth[i];
	}
	Ovr226_800a211c_ApplyWaterListColorFades(grid);
	const struct TextureLayout *env = (const struct TextureLayout *)(uintptr_t)DrawLevelOvr1P_Scratch()->waterEnvMapPtr32;
	const u32 base = nativeLevelFaces.pointCount;
	struct NativeLevelPoint *points = NULL;
	for (int face = 0; face < 4; face++)
	{
		const int *corners = sDrawLevelOvr1PGridFaceIndices[face];
		const u32 mask = Ovr226_800a262c_SelectWaterDirectMask(grid, corners, DRAW_LEVEL_OVR1P_DIRECT_QUAD);
		if (!mask)
		{
			continue;
		}
		if (!points)
		{
			points = LevelFaces_GridPoints(vertices, block->index);
			if (!points)
			{
				return false;
			}
			for (size_t i = 0; i < len(block->index); i++)
			{
				memcpy(points[i].rgb, grid[i].color_hi, sizeof(points[i].rgb));
			}
#if defined(CTR_DIAGNOSTICS)
			residentMesh.waterGrids++;
#endif
		}
		DrawLevelOvr1P_SetGridFaceSlot(grid, face);
		u32 *ot = Ovr226_800a2690_ResolveWaterListInheritedOtEntry(pb, block, grid, corners, face, NULL);
		struct TextureLayout texture = {.clut = env->clut, .tpage = env->tpage};
		CTR_WriteU16LE(&texture.u0, grid[corners[0]].flags);
		CTR_WriteU16LE(&texture.u1, grid[corners[1]].flags);
		CTR_WriteU16LE(&texture.u2, grid[corners[2]].flags);
		CTR_WriteU16LE(&texture.u3, grid[corners[3]].flags);
		struct NativeLevelCommand *cmd = memory->cursor;
		LevelFaces_GridCommand(cmd, base, corners, &texture, mask & DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY,
		                       mask & DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, false, NATIVE_LEVEL_BLEND);
		cmd->corners[0] |= NATIVE_LEVEL_GENERATED;
		DrawLevelOvr1P_AddRawPrimToOt(memory, cmd, NativeCommand_Header(NATIVE_LEVEL_WORDS), ot);
		memory->cursor = cmd + 1;
	}
	return true;
}

static int Ovr226_800a1ee0_EmitWaterListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (drawingMesh && nativeLevelFaces.direct && DrawLevelOvr1P_SubmitWaterGrid(pb, primMem, block, vertices, projected))
	{
		return 1;
	}
	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_FACE))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	Ovr226_800a211c_ApplyWaterListColorFades(projected);

	return Ovr226_800a22a4_DispatchWaterListHelperWrappers(pb, primMem, block, projected, 0, 0, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5, 5,
	                                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, NULL);
}

static int Ovr226_800a1e30_DrawWaterBspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                            const int *visFaceList)
{
	Ovr226_800a1e30_SeedWaterListState();

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		Ovr226_800a1e74_SeedWaterVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
			{
				return 0;
			}

			if (Ovr226_800a1eb0_ConsumeWaterVisibilityBit() && !Chaos_HideCameraQuadBlock(pb, block, mesh->ptrVertexArray))
			{
				if (!Ovr226_800a1ee0_EmitWaterListQuadBlock(pb, primMem, mesh, block))
				{
					return 0;
				}
			}

			block++;
			quadCount--;
			DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		}

		slot = slot->next;
	}

	DrawLevelOvr1P_TerminateRenderedListCursor();
	return 1;
}

static int Ovr226_800a30f0_WaterRenderedFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 u32 allowedMask, u32 *inheritedOtEntry);

static const int *Ovr226_800a2da0_GetWaterRenderedLeafWrapperIndices(DrawLevelOvrRetailLabel handlerLabel)
{
	DrawLevelOvrRetailLabel baseLabel;

	if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0) && (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0;
	}
	else if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_A) &&
	         (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3_ALIAS_A))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_A;
	}
	else if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_B) &&
	         (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3_ALIAS_B))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_B;
	}
	else
	{
		return NULL;
	}

	u32 offset = handlerLabel - baseLabel;
	if ((offset % DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_STRIDE) != 0)
	{
		return NULL;
	}

	u32 index = offset / DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_STRIDE;
	if (index < 4)
	{
		return sDrawLevelOvr1PGridFaceIndices[index];
	}

	return sDrawLevelOvr1PGridExtraFaceIndices[index - 4];
}

static int Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                               DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	const int *leafIndices = Ovr226_800a2da0_GetWaterRenderedLeafWrapperIndices(handlerLabel);

	(void)handlerSlot;

	// NOTE(aalhendi): Retail 0x800a2da0..0x800a2fe4 wrapper labels either
	// select four projected scratch records and tail-call 0x800a30f0, or call
	// those leaf labels in a fixed sequence before branching to the final leaf.
	// Native uses the C call stack for the retail t9/ra scratch return stack, but
	// preserves the label order, frame+0xb4 writes, and t2 direct-mask constants.
	// 228/229 water-rendered RDATA uses shifted copies of this wrapper table;
	// those labels alias to the same owned helper sequences after target checks.
	if (leafIndices != NULL)
	{
		return Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, leafIndices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0_ALIAS_B:
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7_ALIAS_B:
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1,
		                                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1,
		                                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5_ALIAS_B:
		DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 0, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 1);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 1, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 2);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 2, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 3);
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(
		    pb, primMem, block, projected, 3, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	default:
		return 1;
	}
}

static u32 *Ovr226_800a31f0_ResolveWaterRenderedInheritedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 u32 *inheritedOtEntry)
{
	if (inheritedOtEntry != NULL)
	{
		return inheritedOtEntry;
	}

	// NOTE(aalhendi): Retail 0x800a31f0..0x800a3238 computes GP only on the
	// top water-rendered scratch frame. Recursive children inherit the pointer.
	if (projected != DrawLevelOvr1P_GetScratchVertices())
	{
		return NULL;
	}

	u32 selectedDepth = DrawLevelOvr1P_GetWaterTopFrameOtDepth(projected, indices);
	u32 slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
	s8 drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));
	s32 otIndex = (s32)(selectedDepth >> 6) + drawOrder;

	return &pb->ptrOT[otIndex];
}

static int Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int secondary,
                                                         u32 *inheritedOtEntry)
{
	int triIndices[3];

	(void)block;

	if (secondary)
	{
		// NOTE(aalhendi): Retail label 0x800a3334 does `s3=s4; s4=s6`
		// before falling through to the water-rendered GT3 terminal at 0x800a333c.
		triIndices[0] = indices[1];
		triIndices[1] = indices[3];
		triIndices[2] = indices[2];
	}
	else
	{
		triIndices[0] = indices[0];
		triIndices[1] = indices[1];
		triIndices[2] = indices[2];
	}

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800a34d4_WriteWaterRenderedClippedRecordAtOtEntry(pb, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, NULL, inheritedOtEntry, 0x36);
}

static int Ovr226_800a33e0_EmitWaterRenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 *inheritedOtEntry)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a34d4_WriteWaterRenderedClippedRecordAtOtEntry(pb, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, NULL, inheritedOtEntry, 0x3e);
}

static int Ovr226_800a3318_DispatchWaterRenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	// NOTE(aalhendi): 228/229 water-rendered direct tables use shifted retail
	// labels with the same raw/clip packet ABI; alias them to the owned writers.
	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_229:
		return Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(pb, primMem, block, projected, indices, 0, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_229:
		return Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(pb, primMem, block, projected, indices, 1, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_229:
		return Ovr226_800a33e0_EmitWaterRenderedGT4RawOrClip(pb, primMem, block, projected, indices, inheritedOtEntry);
	default:
		return 1;
	}
}

static int Ovr226_800a31bc_WaterRenderedNearDispatch(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                     u32 allowedMask, u32 *inheritedOtEntry)
{
	DrawLevelOvr1P_Scratch()->directMask = allowedMask;

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a3318_DispatchWaterRenderedDirectTail(pb, primMem, block, projected, indices, inheritedOtEntry);
	}

	u32 *faceOtEntry = Ovr226_800a31f0_ResolveWaterRenderedInheritedOtEntry(pb, block, projected, indices, faceIndex, inheritedOtEntry);
	u32 nearMask = DrawLevelOvr1P_GetProjectedWaterNearMask(projected, indices);
	if (nearMask == 0)
	{
		return Ovr226_800a3318_DispatchWaterRenderedDirectTail(pb, primMem, block, projected, indices, faceOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	// NOTE(aalhendi): Retail 0x800a31c0 builds the water 3x3 subdivision
	// frame before jumping through the copied recursive-handler table.
	Ovr226_800a2fe4_BuildWaterRenderedSubdivisionFrame(sub, projected, indices);

	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, sub, faceIndex, depth + 1, handlerAddress, handlerSlot, allowedMask,
	                                                           faceOtEntry);
}

static int Ovr226_800a30f0_WaterRenderedFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 u32 allowedMask, u32 *inheritedOtEntry)
{
	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a31bc_WaterRenderedNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, projected, indices))
	{
		return 1;
	}

	u32 directMask = Ovr226_800a262c_SelectAndStoreWaterDirectMask(projected, indices, allowedMask);
	if (directMask == 0)
	{
		return 1;
	}

	return Ovr226_800a31bc_WaterRenderedNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, directMask, inheritedOtEntry);
}

static int DrawLevelOvr1P_DrawRenderedWaterQuadBlockWithDefaultHandler(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh,
                                                                       struct QuadBlock *block, DrawLevelOvrRetailLabel defaultHandlerAddress)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	DrawLevelOvr1P_ProjectRenderedGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_NONE);
	Ovr226_800a2c4c_ApplyWaterRenderedColorFades(projected);

	// NOTE(aalhendi): Retail water-rendered helper dispatch enters the current
	// overlay's default wrapper with no inherited GP/OT pointer.
	return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 0, 0, defaultHandlerAddress, 5, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                                           NULL);
}

static int Ovr226_800a2904_DrawWaterRenderedListWithDefaultHandler(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh,
                                                                   struct PrimMem *primMem, DrawLevelOvrRetailLabel defaultHandlerAddress)
{
	if (renderedList == NULL)
	{
		return 1;
	}

	while (1)
	{
		struct QuadBlock *block = *renderedList;

		if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
		{
			return 0;
		}

		if (block == NULL)
		{
			*CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_WATER_RENDERED_SENTINEL_OFFSET) = 0;
			return 1;
		}

		if (!DrawLevelOvr1P_DrawRenderedWaterQuadBlockWithDefaultHandler(pb, primMem, mesh, block, defaultHandlerAddress))
		{
			return 0;
		}

		renderedList++;
	}
}

static int Ovr226_800a2904_DrawWaterRenderedList(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem)
{
	return Ovr226_800a2904_DrawWaterRenderedListWithDefaultHandler(renderedList, pb, mesh, primMem, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5);
}

static int DrawLevelOvr1P_DrawRenderedQuadBlocks(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                 int role)
{
	if (renderedList == NULL)
	{
		return 1;
	}

	switch (role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_RENDERED:
	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED:
	case DRAW_LEVEL_OVR1P_BUCKET_4X4_RENDERED:
		return DrawLevelOvr1P_DrawNonWaterRenderedList(renderedList, pb, mesh, primMem, role);

	case DRAW_LEVEL_OVR1P_BUCKET_WATER_RENDERED:
		return Ovr226_800a2904_DrawWaterRenderedList(renderedList, pb, mesh, primMem);

	default:
		return 0;
	}
}

static void *DrawLevelOvr1P_GetRenderListBucketValue(struct DrawLevelOvr1PRenderList *renderList, const struct DrawLevelOvr1PBucket *bucket)
{
	int renderListOffset = bucket->renderListOffset;

	if (renderListOffset == offsetof(struct DrawLevelOvr1PRenderList, bspListStart_FullDynamic))
	{
		return renderList->bspListStart_FullDynamic;
	}

	if (renderListOffset == offsetof(struct DrawLevelOvr1PRenderList, ptrQuadBlocksRendered_FullDynamic))
	{
		return renderList->ptrQuadBlocksRendered_FullDynamic;
	}

	u32 slotIndex = (u32)renderListOffset / sizeof(renderList->list[0]);

	if (slotIndex >= DRAW_LEVEL_OVR1P_RENDER_LIST_SLOT_COUNT)
	{
		return NULL;
	}

	if (bucket->kind == DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED)
	{
		return renderList->list[slotIndex].ptrQuadBlocksRendered;
	}

	return renderList->list[slotIndex].bspListStart;
}

static void Ovr226_800a0d34_SetEntryGteAndCameraScratch(struct PushBuffer *pb)
{
	DrawLevelOvr1P_Scratch()->projectedCenter = pb->frustumReferencePoint;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		LevelProjection_Begin(pb, CameraView_Projection(pb));
	}
	else
	{
		for (s32 controlWordIndex = 0; controlWordIndex < 8; controlWordIndex++)
		{
			CTC2(DrawLevelOvr1P_ReadWord(&pb->matrix_ViewProj, (u32)(controlWordIndex * 4)), controlWordIndex);
		}

		DrawLevelOvr1P_LoadView(pb, 0);

		CTC2((u32)(s32)pb->rect.w << 15, 24);
		CTC2((u32)(s32)pb->rect.h << 15, 25);
		CTC2((u32)pb->distanceToScreen_PREV, 26);
		NativeGte_BeginLevelView();
	}

	// NOTE(aalhendi): Retail stores `(distanceToScreen_PREV >> 1) + 1` at scratch 0x5c for 4x1 depth clip flags.
	DrawLevelOvr1P_Scratch()->depthClipThreshold = (pb->distanceToScreen_PREV >> 1) + 1;
	DrawLevelOvr1P_Scratch()->clipWindowPacked = DrawLevelOvr1P_ReadWord(&pb->rect, 4);
}

static const struct DrawLevelOvr1PBucket *Ovr226_800a0e78_FindBucketByHandler(u32 handlerAddress)
{
	for (s32 bucketIndex = 0; bucketIndex < OVR226_BUCKET_COUNT; bucketIndex++)
	{
		if (R226.bucketHandlerAddresses[bucketIndex] == handlerAddress)
		{
			return &sDrawLevelOvr1PBuckets[bucketIndex];
		}
	}

	return NULL;
}

static int Ovr226_800a0e78_DispatchBucketHandler(u32 handlerAddress, void *bucketValue, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                                 const int *visFaceList)
{
	const struct DrawLevelOvr1PBucket *bucket = Ovr226_800a0e78_FindBucketByHandler(handlerAddress);

	if (bucket == NULL)
	{
		return 0;
	}

	if (bucket->kind == DRAW_LEVEL_OVR1P_BUCKET_QUADBLOCKS_RENDERED)
	{
		return DrawLevelOvr1P_DrawRenderedQuadBlocks((struct QuadBlock **)bucketValue, pb, mesh, primMem, bucket->role);
	}

	if (bucket->role == DRAW_LEVEL_OVR1P_BUCKET_FULL_DYNAMIC_LIST)
	{
		return Ovr226_800a0ef4_DrawFullDynamicBspList((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList);
	}

	if (bucket->role == DRAW_LEVEL_OVR1P_BUCKET_WATER_LIST)
	{
		return Ovr226_800a1e30_DrawWaterBspList((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList);
	}

	// NOTE(aalhendi): Overlay 226 consumes VisMem BSP-list nodes: word zero is
	// next, word one is the BSP pointer preserved by VisMem initialization.
	switch (bucket->role)
	{
	case DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_LIST:
	case DRAW_LEVEL_OVR1P_BUCKET_4X4_LIST:
		return DrawLevelOvr1P_DrawBspListQuadBlocks((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList, bucket->role);

	default:
		return 0;
	}
}

static int Ovr226_800a0e10_DispatchBucketTable(struct DrawLevelOvr1PRenderList *renderList, struct PushBuffer *pb, struct mesh_info *mesh,
                                                struct PrimMem *primMem, const int *visFaceList)
{
	for (s32 renderListOffset = DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_FULL_DYNAMIC_LIST; renderListOffset >= 0; renderListOffset -= (s32)sizeof(u32))
	{
		u32 bucketIndex = (u32)renderListOffset / sizeof(u32);
		const struct DrawLevelOvr1PBucket *bucket = &sDrawLevelOvr1PBuckets[bucketIndex];
		void *bucketValue = DrawLevelOvr1P_GetRenderListBucketValue(renderList, bucket);
		u32 setupAddress = R226.bucketSetupAddresses[bucketIndex];
		u32 handlerAddress = R226.bucketHandlerAddresses[bucketIndex];

		DrawLevelOvr1P_Scratch()->currentBucketOffset = (u32)renderListOffset;

		if (bucketValue == NULL)
		{
			// NOTE(aalhendi): Retail 0x800a0e7c clears the shared rendered
			// quadblock destination before advancing past an empty bucket.
			DrawLevelOvr1P_ClearRenderedListForRole(renderList, bucket->role);
			continue;
		}

		Ovr226_800a0e44_ApplyBucketSetup(setupAddress);

		if (!Ovr226_800a0e78_DispatchBucketHandler(handlerAddress, bucketValue, pb, mesh, primMem, visFaceList))
		{
			return 0;
		}
	}

	return 1;
}

void DrawLevelOvr1P_DrawMultiViewport(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem,
                                      const int *const *visFaceLists, int numViewports, const struct TextureLayout *waterEnvMap)
{
	struct DrawLevelOvr1PRenderList *renderLists = LevRenderList;
	struct mesh_info *mesh = (struct mesh_info *)bspList;
	u8 *clipCursors[4];
	u32 hostStackAnchor;

	if ((numViewports < 1) || (numViewports > 4) || (mesh->ptrQuadBlockArray == NULL))
	{
		return;
	}

	for (int playerIndex = 0; playerIndex < numViewports; playerIndex++)
	{
		if (visFaceLists[playerIndex] == NULL)
		{
			return;
		}

		clipCursors[playerIndex] = data.PtrClipBuffer[playerIndex];
		DrawLevelOvr1P_Scratch()->visFaceListArgPtr32[playerIndex] = (u32)(u32)visFaceLists[playerIndex];
		DrawLevelOvr1P_Scratch()->pushBufferPtr32[playerIndex] = (u32)(u32)&pb[playerIndex];
		DrawLevelOvr1P_Scratch()->entry.clip.playerClipCursorPtr32[playerIndex] = (u32)(u32)clipCursors[playerIndex];
	}

	DrawLevelOvr1P_Scratch()->savedStackPtr32 = (u32)(u32)&hostStackAnchor;
	DrawLevelOvr1P_Scratch()->primMemEndPtr32 = (u32)(u32)primMem->end;
	DrawLevelOvr1P_Scratch()->waterEnvMapPtr32 = (u32)(u32)waterEnvMap;
	DrawLevelOvr1P_Scratch()->renderListPtr32 = (u32)(u32)LevRenderList;
	DrawLevelOvr1P_SetPrimReserveBias(0);
	DrawLevelOvr1P_SetListHandlersSeedRenderedCursor(0);
	Ovr226_800a0dc4_ClearProjectedScratch();
	Ovr226_800a0ddc_CopyScratchInitTable();

	for (s32 renderListOffset = DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_FULL_DYNAMIC_LIST; renderListOffset >= 0; renderListOffset -= (s32)sizeof(u32))
	{
		u32 bucketIndex = (u32)renderListOffset / sizeof(u32);
		const struct DrawLevelOvr1PBucket *bucket = &sDrawLevelOvr1PBuckets[bucketIndex];
		int setupApplied = 0;

		DrawLevelOvr1P_Scratch()->currentBucketOffset = (u32)renderListOffset;
		for (int playerIndex = 0; playerIndex < numViewports; playerIndex++)
		{
			void *bucketValue = DrawLevelOvr1P_GetRenderListBucketValue(&renderLists[playerIndex], bucket);
			struct QuadBlock **overflowBase = (struct QuadBlock **)data.ptrRenderedQuadblockDestination_forEachPlayer[playerIndex];

			if (bucketValue == NULL)
			{
				DrawLevelOvr_ClearRenderedOverflowBase(playerIndex);
				continue;
			}

			if (!setupApplied)
			{
				Ovr226_800a0e44_ApplyBucketSetup(R226.bucketSetupAddresses[bucketIndex]);
				setupApplied = 1;
			}

			LevelFaces_SelectView(playerIndex);
			DrawLevelOvr1P_SetViewportScratchContext(&pb[playerIndex], visFaceLists[playerIndex], data.PtrClipBuffer[playerIndex], clipCursors[playerIndex], overflowBase);
			if (!Ovr226_800a0e78_DispatchBucketHandler(R226.bucketHandlerAddresses[bucketIndex], bucketValue, &pb[playerIndex], mesh, primMem,
			                                          visFaceLists[playerIndex]))
			{
				return;
			}

			clipCursors[playerIndex] = DrawLevelOvr1P_GetClipRecordCursor();
			DrawLevelOvr1P_Scratch()->entry.clip.playerClipCursorPtr32[playerIndex] = (u32)(u32)clipCursors[playerIndex];
		}
	}

	Ovr226_800ab3dc_CopyClipRecordJumpTable();
	for (int playerIndex = 0; playerIndex < numViewports; playerIndex++)
	{
		LevelFaces_SelectView(playerIndex);
		DrawLevelOvr1P_SetClipRecordStart(data.PtrClipBuffer[playerIndex]);
		DrawLevelOvr1P_SetClipRecordCursor(clipCursors[playerIndex]);
		if (!DrawLevelOvr1P_ConsumeClipRecords(&pb[playerIndex], primMem))
		{
			return;
		}
	}
}

void DrawLevelOvr1P(void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList, struct PrimMem *primMem, const int *visFaceList,
                    const struct TextureLayout *waterEnvMap)
{
	struct DrawLevelOvr1PRenderList *renderList = LevRenderList;
	struct mesh_info *mesh = (struct mesh_info *)bspList;
	u32 hostStackAnchor;

	// NOTE(aalhendi): Retail 0x800a0cf0 saves `sp` in scratch 0x38 and
	// restores it at 0x800a0eb8. Native records a stack anchor only so later
	// scratch users see the same entry-owned word; the host ABI owns SP.
	DrawLevelOvr1P_Scratch()->savedStackPtr32 = (u32)(u32)&hostStackAnchor;

	DrawLevelOvr1P_Scratch()->primMemEndPtr32 = (u32)(u32)primMem->end;
	DrawLevelOvr1P_Scratch()->visFaceListPtr32 = (u32)(u32)visFaceList;

	if (visFaceList == NULL)
	{
		return;
	}

	DrawLevelOvr1P_Scratch()->waterEnvMapPtr32 = (u32)(u32)waterEnvMap;

	if (mesh->ptrQuadBlockArray == NULL)
	{
		return;
	}

	DrawLevelOvr1P_SetClipRecordStart(data.PtrClipBuffer[0]);
	DrawLevelOvr1P_SetRenderedOverflowBase(data.ptrRenderedQuadblockDestination_forEachPlayer[0]);
	DrawLevelOvr1P_SetPrimReserveBias(0);
	DrawLevelOvr1P_SetListHandlersSeedRenderedCursor(1);
	Ovr226_800a0d20_SeedEntryScratchPointers(renderList, pb);
	Ovr226_800a0d34_SetEntryGteAndCameraScratch(pb);
	Ovr226_800a0dc4_ClearProjectedScratch();
	Ovr226_800a0ddc_CopyScratchInitTable();

	if (!Ovr226_800a0e10_DispatchBucketTable(renderList, pb, mesh, primMem, visFaceList))
	{
		return;
	}

	// NOTE(aalhendi): Retail 0x800a0e98 reloads 0x800ab910 into scratch
	// 0x240 immediately before 0x800aa790 consumes clipped records.
	Ovr226_800ab3dc_CopyClipRecordJumpTable();
	if (!DrawLevelOvr1P_ConsumeClipRecords(pb, primMem))
	{
		return;
	}
}
