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
	DRAW_LEVEL_OVR1P_CLIP_RECORD_GT3_SIZE = 0x30,
	DRAW_LEVEL_OVR1P_CLIP_RECORD_GT4_SIZE = 0x3c,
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

static const int sDrawLevelOvr1PGridFaceIndices[4][4] = {
    {0, 4, 5, 6},
    {4, 1, 6, 7},
    {5, 6, 2, 8},
    {6, 7, 8, 3},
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
CTR_STATIC_ASSERT(sizeof(struct DrawLevelOvrBucketSetupRecord) == 0x64);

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

	for (s32 jumpWordIndex = 0; jumpWordIndex < DRAW_LEVEL_OVR_CLIP_RECORD_JUMP_WORD_COUNT; jumpWordIndex++)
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

	for (s32 scratchWordIndex = 0; scratchWordIndex < DRAW_LEVEL_OVR_SCRATCH_INIT_WORD_COUNT; scratchWordIndex++)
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
	struct GameTracker *gGT = GAME_TRACKER;

	// PtrMempack can point at inactive mask/podium loads while level1 renders.
	if ((gGT == NULL) || ((gGT->gameMode2 & LEV_SWAP) == 0))
	{
		const struct Mempack *mainPack = &mempack[0];

		return DrawLevelOvr1P_MempackContains(mainPack, ptr, NULL) ? mainPack : NULL;
	}

	for (s32 packIndex = 0; packIndex < 4; packIndex++)
	{
		const struct Mempack *pack = &mempack[packIndex];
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

	u32 end = ptr + size;
	if (end < ptr)
	{
		return 0;
	}

	u32 span;
	if (!DrawLevelOvr1P_MempackContains(pack, ptr, &span))
	{
		return 0;
	}

	return end <= (u32)pack->start + span;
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
	const u32 psxRamSize = 0x200000u;
	u32 hostPtr = (u32)hostWord;
	const struct Mempack *pack = DrawLevelOvr1P_FindMempackContaining(hostPtr);
	if (pack == NULL || pack->endOfMemory == NULL)
	{
		return 0;
	}

	u32 hostEnd = (u32)pack->endOfMemory;
	if (hostEnd < psxRamSize)
	{
		return 0;
	}

	u32 hostBase = hostEnd - psxRamSize;
	if (hostPtr < hostBase || hostPtr >= hostEnd)
	{
		return 0;
	}

	*psxWord = psxRamBase + (u32)(hostPtr - hostBase);
	return 1;
}

static struct TextureLayout *DrawLevelOvr1P_ResolveTexturePointerChecked(u32 texturePtr)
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

	if (!DrawLevelOvr1P_IsNativeLevelSpan((u32)texture, sizeof(*texture)))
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
	return DrawLevelOvr1P_ResolveTexturePointerChecked((u32) * (void *const *)((const u8 *)block + 0x1c + slotWord));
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

	u32 mosaicWord = DrawLevelOvr1P_ReadPackedWord((const u8 *)texture + 0x24);

	// NOTE(aalhendi): Retail stores texture+0x24 at scratch 0x84 for the
	// deepest-frame UV reload path.
	DrawLevelOvr1P_Scratch()->mosaicTextureWord = mosaicWord;

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold0)
	{
		texture++;
	}

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold1)
	{
		texture++;
	}

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->topLevelNearDepthThreshold)
	{
		// NOTE(aalhendi): Retail tests this word as signed PS1 data. Pointer-map
		// rebasing turns valid 0x80xxxxxx hi-texture pointers into positive native
		// addresses, so keep those on the retail negative path.
		if (!DrawLevelOvr1P_TreatAsRetailNegativeTextureWord(mosaicWord))
		{
			texture++;
		}
	}

	return texture;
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

	return PtrClipBuffer[0];
}

static void DrawLevelOvr1P_SetClipRecordStart(u8 *start)
{
	sDrawLevelOvr1P_ClipRecordStart = start;
}

static u8 *DrawLevelOvr1P_GetClipRecordEnd(void)
{
	u8 *start = DrawLevelOvr1P_GetClipRecordStart();
	struct GameTracker *gGT = GAME_TRACKER;

	if (start == NULL || gGT == NULL)
	{
		return start;
	}

	return start + ((u32)MainDB_GetClipSize(gGT->levelID, gGT->numPlyrCurrGame) << 2);
}

static u32 DrawLevelOvr1P_GetClipRecordSize(int count)
{
	return count == 4 ? DRAW_LEVEL_OVR1P_CLIP_RECORD_GT4_SIZE : DRAW_LEVEL_OVR1P_CLIP_RECORD_GT3_SIZE;
}

static int DrawLevelOvr1P_HasClipRecordSpace(u32 size)
{
	u8 *start = DrawLevelOvr1P_GetClipRecordStart();
	u8 *cursor = DrawLevelOvr1P_GetClipRecordCursor();
	u8 *end = DrawLevelOvr1P_GetClipRecordEnd();

	return start != NULL && cursor != NULL && end != NULL && cursor >= start && cursor <= end && size <= (u32)(end - cursor);
}

static u8 DrawLevelOvr1P_MipsSubuSignBit(u32 lhs, u32 rhs)
{
	return (u8)((lhs - rhs) >> 31);
}

static void DrawLevelOvr1P_CopyColorWord(u8 *dst, const u8 *src)
{
	DrawLevelOvr1P_WritePackedWord(dst, DrawLevelOvr1P_ReadPackedWord(src));
}

static void DrawLevelOvr1P_CopySourcePosFlags(struct DrawLevelOvr1PScratchVertex *projected, const struct LevVertex *vertex)
{
	CTR_COPY_VEC3(projected->pos, CTR_VECTOR_DATA(&vertex->pos));
	projected->flags = vertex->flags;
}

static void DrawLevelOvr1P_CopySourceVertex(struct DrawLevelOvr1PScratchVertex *projected, const struct LevVertex *vertex)
{
	DrawLevelOvr1P_CopySourcePosFlags(projected, vertex);
	DrawLevelOvr1P_CopyColorWord(projected->color_hi, vertex->color_hi);
}

static void DrawLevelOvr1P_CopyProjectedScreenDepth(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *src)
{
	dst->posScreen[0] = src->posScreen[0];
	dst->posScreen[1] = src->posScreen[1];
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

	CTR_GteLoadSVec3V3(&vertex0->pos, &vertex1->pos, &vertex2->pos);
	gte_rtpt();
	CTR_GteStoreSXY3(&projected[index0].posScreen[0], &projected[index1].posScreen[0], &projected[index2].posScreen[0]);
	gte_stsz3(&depth0, &depth1, &depth2);

	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index0], depth0);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index1], depth1);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[index2], depth2);
}
