#include <common.h>

#include "../RenderLevel/DrawLevel_NativeScratch.c"
#include "../RenderLevel/DrawLevel_NativeProject.c"
#include "../RenderLevel/DrawLevel_NativeClipRecords.c"
#include "../RenderLevel/DrawLevel_NativeDirectGrid.c"
#include "../RenderLevel/DrawLevel_NativeGroundBuckets.c"
#include "../RenderLevel/DrawLevel_NativeDynamicList.c"
#include "../RenderLevel/DrawLevel_NativeRenderedBuckets.c"
#include "../RenderLevel/DrawLevel_NativeFullDynamic.c"
#include "../RenderLevel/DrawLevel_NativeWater.c"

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
	for (s32 controlWordIndex = 0; controlWordIndex < 8; controlWordIndex++)
	{
		CTC2(DrawLevelOvr1P_ReadWord(&pb->matrix_ViewProj, (u32)(controlWordIndex * 4)), controlWordIndex);
	}

	DrawLevelOvr1P_Scratch()->projectedCenter = pb->frustumReferencePoint;

	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);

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

	DrawLevelOvr1P_SetClipRecordStart(PtrClipBuffer[0]);
	DrawLevelOvr1P_SetRenderedOverflowBase(quadBlocksRendered);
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
