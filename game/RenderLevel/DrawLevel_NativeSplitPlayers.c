#include <common.h>
#include "DrawLevelOvr_shared.h"

enum DrawLevelOvrSplitSetupIndices
{
	DRAW_LEVEL_SPLIT_GROUND_RENDERED_A_SETUP_INDEX = 3,
	DRAW_LEVEL_SPLIT_GROUND_LIST_B_SETUP_INDEX = 4,
	DRAW_LEVEL_SPLIT_GROUND_RENDERED_B_SETUP_INDEX = 5,
	DRAW_LEVEL_SPLIT_WIDE_DYNAMIC_SETUP_INDEX = 6,
	DRAW_LEVEL_SPLIT_QUAD_4X4_RENDERED_SETUP_INDEX = 7,
	DRAW_LEVEL_SPLIT_CANONICAL_GROUND_4X2_LIST_SETUP_INDEX = 5,
	DRAW_LEVEL_SPLIT_CANONICAL_GROUND_4X2_RENDERED_SETUP_INDEX = 6,
	DRAW_LEVEL_SPLIT_CANONICAL_DYNAMIC_RENDERED_SETUP_INDEX = 8,
	DRAW_LEVEL_SPLIT_CANONICAL_WIDE_DYNAMIC_SETUP_INDEX = 9,
	DRAW_LEVEL_SPLIT_CANONICAL_QUAD_4X4_RENDERED_SETUP_INDEX = 10,
};

static u32 sDrawLevelOvrSplitTerminalReserveBias;

static int DrawLevelOvrSplit_DispatchBucketHandler(const struct DrawLevelOvrSplitConfig *cfg, u32 handlerAddress, void *bucketValue, struct PushBuffer *pb,
                                                   struct mesh_info *mesh, struct PrimMem *primMem, const int *visFaceList);

static const struct DrawLevelOvrBucketSetupRecord *DrawLevelOvrSplit_FindBucketSetupRecord(const struct DrawLevelOvrSplitConfig *cfg, u32 setupAddress,
                                                                                           int *setupIndex)
{
	for (s32 bucketIndex = 0; bucketIndex < DRAW_LEVEL_OVR_SPLIT_BUCKET_COUNT; bucketIndex++)
	{
		u32 recordAddress = cfg->bucketSetupBase + (u32)(bucketIndex * sizeof(cfg->rdata->bucketSetups[0]));

		if (recordAddress == setupAddress)
		{
			if (setupIndex != NULL)
			{
				*setupIndex = bucketIndex;
			}

			return &cfg->rdata->bucketSetups[bucketIndex];
		}
	}

	return NULL;
}

static const u32 *DrawLevelOvrSplit_GetBucketSetupCopySource(const struct DrawLevelOvrSplitConfig *cfg, const struct DrawLevelOvrBucketSetupRecord *setup,
                                                             int setupIndex, const struct DrawLevelOvrBucketSetupCopy *copy)
{
	u32 recordAddress = cfg->bucketSetupBase + (u32)(setupIndex * sizeof(cfg->rdata->bucketSetups[0]));
	u32 copy0Address = recordAddress + OFFSETOF(struct DrawLevelOvrBucketSetupRecord, copy0);
	u32 copy1Address = recordAddress + OFFSETOF(struct DrawLevelOvrBucketSetupRecord, copy1);

	if (copy->sourceAddress == copy0Address)
	{
		return setup->copy0;
	}

	if (copy->sourceAddress == copy1Address)
	{
		return setup->copy1;
	}

	return NULL;
}

static u32 DrawLevelOvrSplit_TranslateCopiedWord(int setupIndex, const struct DrawLevelOvrBucketSetupCopy *copy, u32 wordIndex, u32 value)
{
	int canonicalSetupIndex = -1;

	if (setupIndex == DRAW_LEVEL_SPLIT_GROUND_RENDERED_A_SETUP_INDEX)
	{
		canonicalSetupIndex = DRAW_LEVEL_SPLIT_CANONICAL_DYNAMIC_RENDERED_SETUP_INDEX;
	}
	else if (setupIndex == DRAW_LEVEL_SPLIT_GROUND_LIST_B_SETUP_INDEX)
	{
		canonicalSetupIndex = DRAW_LEVEL_SPLIT_CANONICAL_GROUND_4X2_LIST_SETUP_INDEX;
	}
	else if (setupIndex == DRAW_LEVEL_SPLIT_GROUND_RENDERED_B_SETUP_INDEX)
	{
		canonicalSetupIndex = DRAW_LEVEL_SPLIT_CANONICAL_GROUND_4X2_RENDERED_SETUP_INDEX;
	}
	else if (setupIndex == DRAW_LEVEL_SPLIT_WIDE_DYNAMIC_SETUP_INDEX)
	{
		canonicalSetupIndex = DRAW_LEVEL_SPLIT_CANONICAL_WIDE_DYNAMIC_SETUP_INDEX;
	}
	else if (setupIndex == DRAW_LEVEL_SPLIT_QUAD_4X4_RENDERED_SETUP_INDEX)
	{
		canonicalSetupIndex = DRAW_LEVEL_SPLIT_CANONICAL_QUAD_4X4_RENDERED_SETUP_INDEX;
	}
	else
	{
		return value;
	}

	// NOTE(aalhendi): Some 228/229 helper/direct labels overlap each other's
	// virtual addresses. Keep R228/R229 exact and alias copied scratch setup
	// words to canonical 226 helper tables.
	if ((copy->scratchOffset == DRAW_LEVEL_OVR_COPIED_SETUP0_SCRATCH_OFFSET) && (wordIndex < DRAW_LEVEL_OVR_COPIED_SETUP0_WORD_COUNT))
	{
		return R226.bucketSetups[canonicalSetupIndex].copy0[wordIndex];
	}

	if ((copy->scratchOffset == DRAW_LEVEL_OVR_COPIED_SETUP1_SCRATCH_OFFSET) && (wordIndex < DRAW_LEVEL_OVR_COPIED_SETUP1_WORD_COUNT))
	{
		return R226.bucketSetups[canonicalSetupIndex].copy1[wordIndex];
	}

	return value;
}

static u32 DrawLevelOvrSplit_TranslateClipRecordLabel(const struct DrawLevelOvrSplitConfig *cfg, u32 address)
{
	for (s32 jumpWordIndex = 0; jumpWordIndex < DRAW_LEVEL_OVR_CLIP_RECORD_JUMP_WORD_COUNT; jumpWordIndex++)
	{
		if (cfg->rdata->clipRecordJumpTable[jumpWordIndex] == address)
		{
			return R226.clipRecordJumpTable[jumpWordIndex];
		}
	}

	return address;
}

static void DrawLevelOvrSplit_CopyScratchWords(const struct DrawLevelOvrSplitConfig *cfg, const struct DrawLevelOvrBucketSetupRecord *setup, int setupIndex,
                                               const struct DrawLevelOvrBucketSetupCopy *copy)
{
	const u32 *source = DrawLevelOvrSplit_GetBucketSetupCopySource(cfg, setup, setupIndex, copy);
	u32 *scratch = CTR_SCRATCHPAD_PTR(u32, copy->scratchOffset);

	if (source == NULL)
	{
		return;
	}

	for (u32 scratchWordIndex = 0; scratchWordIndex <= copy->lastWordIndex; scratchWordIndex++)
	{
		scratch[scratchWordIndex] = DrawLevelOvrSplit_TranslateCopiedWord(setupIndex, copy, scratchWordIndex, source[scratchWordIndex]);
	}
}

static void DrawLevelOvrSplit_ApplyBucketSetup(const struct DrawLevelOvrSplitConfig *cfg, u32 setupAddress, u32 handlerAddress)
{
	int setupIndex = -1;
	const struct DrawLevelOvrBucketSetupRecord *setup = DrawLevelOvrSplit_FindBucketSetupRecord(cfg, setupAddress, &setupIndex);

	if (setup != NULL)
	{
		for (s32 copyIndex = 0; copyIndex < 2; copyIndex++)
		{
			const struct DrawLevelOvrBucketSetupCopy *copy = &setup->copies[copyIndex];

			if (copy->lastWordIndex == 0)
			{
				break;
			}

			DrawLevelOvrSplit_CopyScratchWords(cfg, setup, setupIndex, copy);
		}
	}

	DrawLevelOvr1P_Scratch()->currentHandlerAddress = handlerAddress;
}

static void DrawLevelOvrSplit_CopyScratchInitTable(const struct DrawLevelOvrSplitConfig *cfg)
{
	u32 *scratch = CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_SCRATCH_INIT_TABLE_OFFSET);

	for (s32 scratchWordIndex = 0; scratchWordIndex < DRAW_LEVEL_OVR_SCRATCH_INIT_WORD_COUNT; scratchWordIndex++)
	{
		scratch[scratchWordIndex] = cfg->rdata->scratchInitTable[scratchWordIndex];
	}
}

static void DrawLevelOvrSplit_CopyClipRecordJumpTable(const struct DrawLevelOvrSplitConfig *cfg)
{
	u32 *clipRecordJumpTable = CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_GT3_CLIP_RECORD_JUMP_TABLE_OFFSET);

	for (s32 jumpWordIndex = 0; jumpWordIndex < DRAW_LEVEL_OVR_CLIP_RECORD_JUMP_WORD_COUNT; jumpWordIndex++)
	{
		clipRecordJumpTable[jumpWordIndex] = DrawLevelOvrSplit_TranslateClipRecordLabel(cfg, cfg->rdata->clipRecordJumpTable[jumpWordIndex]);
	}
}

static int DrawLevelOvrSplit_DrawViewportBucket(const struct DrawLevelOvrSplitConfig *cfg, struct DrawLevelOvr1PRenderList *renderList, s32 renderListOffset,
                                                struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem, const int *visFaceList, u8 **clipCursor,
                                                int playerIndex, int applySetup, int *didDispatch)
{
	u32 bucketIndex = (u32)renderListOffset / sizeof(u32);
	const struct DrawLevelOvr1PBucket *bucket = &sDrawLevelOvr1PBuckets[bucketIndex];
	void *bucketValue = DrawLevelOvr1P_GetRenderListBucketValue(renderList, bucket);
	u32 setupAddress = cfg->rdata->bucketSetupAddresses[bucketIndex];
	u32 handlerAddress = cfg->rdata->bucketHandlerAddresses[bucketIndex];
	struct QuadBlock **renderedOverflowBase = (struct QuadBlock **)ptrRenderedQuadblockDestination_forEachPlayer[playerIndex];

	*didDispatch = 0;

	if (bucketValue == NULL)
	{
		DrawLevelOvr_ClearRenderedOverflowBase(playerIndex);
		return 1;
	}

	if (applySetup)
	{
		DrawLevelOvrSplit_ApplyBucketSetup(cfg, setupAddress, handlerAddress);
	}

	DrawLevelOvr1P_SetViewportScratchContext(pb, visFaceList, PtrClipBuffer[playerIndex], *clipCursor, renderedOverflowBase);
	if (!DrawLevelOvrSplit_DispatchBucketHandler(cfg, handlerAddress, bucketValue, pb, mesh, primMem, visFaceList))
	{
		return 0;
	}

	*clipCursor = DrawLevelOvr1P_GetClipRecordCursor();
	*didDispatch = 1;
	return 1;
}

static int DrawLevelOvrSplit_DispatchBucketTable(const struct DrawLevelOvrSplitConfig *cfg, int playerCount, struct DrawLevelOvr1PRenderList *renderLists,
                                                 struct PushBuffer *pushBuffers, struct mesh_info *mesh, struct PrimMem *primMem,
                                                 const int *const *visFaceLists, u8 **clipCursors)
{
	for (s32 renderListOffset = DRAW_LEVEL_OVR1P_RENDER_LIST_OFFSET_4X1_LIST; renderListOffset >= 0; renderListOffset -= (s32)sizeof(u32))
	{
		int setupApplied = 0;

		DrawLevelOvr1P_Scratch()->currentBucketOffset = (u32)renderListOffset;

		for (int player = 0; player < playerCount; player++)
		{
			int didDispatch = 0;

			if (!DrawLevelOvrSplit_DrawViewportBucket(cfg, &renderLists[player], renderListOffset, &pushBuffers[player], mesh, primMem, visFaceLists[player],
			                                          &clipCursors[player], player, !setupApplied, &didDispatch))
			{
				return 0;
			}
			setupApplied |= didDispatch;
		}
	}

	return 1;
}

static int DrawLevelOvrSplit_DispatchBucketHandler(const struct DrawLevelOvrSplitConfig *cfg, u32 handlerAddress, void *bucketValue, struct PushBuffer *pb,
                                                   struct mesh_info *mesh, struct PrimMem *primMem, const int *visFaceList)
{
	if (handlerAddress == cfg->waterBspListHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		return Ovr226_800a1e30_DrawWaterBspList((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList);
	}

	if (handlerAddress == cfg->waterRenderedHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		return Ovr226_800a2904_DrawWaterRenderedListWithDefaultHandler((struct QuadBlock **)bucketValue, pb, mesh, primMem, cfg->waterRenderedDefaultWrapper);
	}

	if (handlerAddress == cfg->splitGroundListAHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		return DrawLevelOvr1P_DrawSplitGroundListABspList((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList);
	}

	if (handlerAddress == cfg->splitGroundRenderedAHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		DrawLevelOvr1P_SetSplitGroundThresholdScratch();
		return DrawLevelOvr1P_DrawRenderedQuadBlocks((struct QuadBlock **)bucketValue, pb, mesh, primMem, DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED);
	}

	if (handlerAddress == cfg->splitGroundListBHandler)
	{
		int result;

		DrawLevelOvr1P_SetPrimReserveBias(cfg->splitGroundListBPrimReserveBias);
		DrawLevelOvr1P_SetSplitGroundThresholdScratch();
		DrawLevelOvr1P_SetMosaicReloadSpanOverride(DRAW_LEVEL_OVR1P_SPLIT_GROUND_MOSAIC_RELOAD_SPAN);
		result =
		    DrawLevelOvr1P_DrawBspListQuadBlocks((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList, DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST);
		DrawLevelOvr1P_SetMosaicReloadSpanOverride(0);
		return result;
	}

	if (handlerAddress == cfg->splitGroundRenderedBHandler)
	{
		int result;

		DrawLevelOvr1P_SetPrimReserveBias(cfg->splitGroundListBPrimReserveBias);
		DrawLevelOvr1P_SetSplitGroundThresholdScratch();
		DrawLevelOvr1P_SetMosaicReloadSpanOverride(DRAW_LEVEL_OVR1P_SPLIT_GROUND_MOSAIC_RELOAD_SPAN);
		result = DrawLevelOvr1P_DrawRenderedQuadBlocks((struct QuadBlock **)bucketValue, pb, mesh, primMem, DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED);
		DrawLevelOvr1P_SetMosaicReloadSpanOverride(0);
		return result;
	}

	if (handlerAddress == cfg->wideDynamicHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		DrawLevelOvr1P_SetSplitGroundThresholdScratch();
		return DrawLevelOvr1P_DrawBspListQuadBlocks((struct VisMemBspListNode *)bucketValue, pb, mesh, primMem, visFaceList, DRAW_LEVEL_OVR1P_BUCKET_4X4_LIST);
	}

	if (handlerAddress == cfg->quad4x4RenderedHandler)
	{
		DrawLevelOvr1P_SetPrimReserveBias(cfg->waterBspListPrimReserveBias);
		DrawLevelOvr1P_SetSplitGroundThresholdScratch();
		return DrawLevelOvr1P_DrawRenderedQuadBlocks((struct QuadBlock **)bucketValue, pb, mesh, primMem, DRAW_LEVEL_OVR1P_BUCKET_4X4_RENDERED);
	}

	// NOTE(aalhendi): Reject handler addresses absent from the recovered table.
	return 0;
}

static int DrawLevelOvrSplit_ConsumeClipRecords(struct PushBuffer *pb, struct PrimMem *primMem, u8 *clipCursor, int playerIndex)
{
	(void)clipCursor;
	(void)playerIndex;

	DrawLevelOvr1P_SetPrimReserveBias(sDrawLevelOvrSplitTerminalReserveBias);
	return DrawLevelOvr1P_ConsumeClipRecords(pb, primMem);
}

void DrawLevelOvrSplit_Run(const struct DrawLevelOvrSplitConfig *cfg, int playerCount, void *LevRenderList, struct PushBuffer *pb, struct BSP *bspList,
                           struct PrimMem *primMem, const int *const *visFaceLists, const struct TextureLayout *waterEnvMap)
{
	struct DrawLevelOvr1PRenderList *renderLists = LevRenderList;
	struct mesh_info *mesh = (struct mesh_info *)bspList;
	u8 *clipCursors[4];
	u32 hostStackAnchor;

	DrawLevelOvr1P_Scratch()->savedStackPtr32 = (u32)&hostStackAnchor;
	for (int player = 0; player < playerCount; player++)
	{
		DrawLevelOvr1P_Scratch()->visFaceListArgPtr32[player] = (u32)visFaceLists[player];
		if (visFaceLists[player] == NULL)
		{
			return;
		}
	}

	DrawLevelOvr1P_Scratch()->waterEnvMapPtr32 = (u32)waterEnvMap;
	DrawLevelOvr1P_Scratch()->primMemEndPtr32 = (u32)primMem->end;

	if (mesh->ptrQuadBlockArray == NULL)
	{
		return;
	}

	for (int player = 0; player < playerCount; player++)
	{
		clipCursors[player] = PtrClipBuffer[player];
		DrawLevelOvr1P_Scratch()->pushBufferPtr32[player] = (u32)&pb[player];
		DrawLevelOvr1P_Scratch()->entry.clip.playerClipCursorPtr32[player] = (u32)clipCursors[player];
	}

	DrawLevelOvr1P_SetPrimReserveBias(0);
	DrawLevelOvr1P_SetListHandlersSeedRenderedCursor(0);
	Ovr226_800a0dc4_ClearProjectedScratch();
	DrawLevelOvrSplit_CopyScratchInitTable(cfg);
	DrawLevelOvr1P_Scratch()->renderListPtr32 = (u32)LevRenderList;

	if (!DrawLevelOvrSplit_DispatchBucketTable(cfg, playerCount, renderLists, pb, mesh, primMem, visFaceLists, clipCursors))
	{
		return;
	}

	for (int player = 0; player < playerCount; player++)
	{
		DrawLevelOvr1P_Scratch()->entry.clip.playerClipCursorPtr32[player] = (u32)clipCursors[player];
	}

	DrawLevelOvrSplit_CopyClipRecordJumpTable(cfg);
	sDrawLevelOvrSplitTerminalReserveBias = cfg->terminalPrimReserveBias;
	for (int player = 0; player < playerCount; player++)
	{
		if (!DrawLevelOvr_ConsumeClipRecordsForViewport(&pb[player], primMem, clipCursors[player], player, DrawLevelOvrSplit_ConsumeClipRecords))
		{
			return;
		}
	}
}
