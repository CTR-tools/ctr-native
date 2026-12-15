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
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a7a58_DispatchDynamicListDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	DrawLevelOvr1P_BuildDynamicSubdivisionFrame(sub, projected, indices, 0, 0);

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
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a9678_DispatchWideDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtIndex);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	DrawLevelOvr1P_BuildDynamicSubdivisionFrame(sub, projected, indices, 1, 0);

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
