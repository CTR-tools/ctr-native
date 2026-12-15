enum DrawLevelGridSubdivisionMode
{
	DRAW_LEVEL_SUBDIV_GROUND_4X2_LIST,
	DRAW_LEVEL_SUBDIV_GROUND_4X2_RENDERED,
	DRAW_LEVEL_SUBDIV_DYNAMIC,
	DRAW_LEVEL_SUBDIV_WIDE_DYNAMIC,
};

struct DrawLevelGridBucketConfig
{
	u32 gt3PrimaryLabel;
	u32 gt3SecondLabel;
	u32 gt4Label;
	enum DrawLevelGridSubdivisionMode subdivisionMode;
	int isRendered;
	int useDeepestCompact;
};

static int DrawLevelOvr1P_GridBucketNearOrDirect(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                 const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                 int faceIndex, const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset,
                                                 u32 *inheritedOtEntry);

static int DrawLevelOvr1P_EmitGridGT3(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                      u32 *inheritedOtEntry, int secondary, int isRendered)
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

	if (isRendered)
	{
		if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
		{
			return 1;
		}

		if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
		{
			return DrawLevelOvr1P_WriteRenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, inheritedOtEntry);
		}
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, inheritedOtEntry,
	                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int DrawLevelOvr1P_EmitGridGT4(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                      u32 *inheritedOtEntry, int isRendered)
{
	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (isRendered)
	{
		if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
		{
			return 1;
		}

		if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
		{
			return DrawLevelOvr1P_WriteRenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, inheritedOtEntry);
		}
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, inheritedOtEntry,
	                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int DrawLevelOvr1P_GridBucketDirectTail(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                               const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                               const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress == cfg->gt3PrimaryLabel)
	{
		return DrawLevelOvr1P_EmitGridGT3(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0, cfg->isRendered);
	}

	if (handlerAddress == cfg->gt3SecondLabel)
	{
		return DrawLevelOvr1P_EmitGridGT3(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1, cfg->isRendered);
	}

	if (handlerAddress == cfg->gt4Label)
	{
		return DrawLevelOvr1P_EmitGridGT4(pb, primMem, block, projected, indices, texture, inheritedOtEntry, cfg->isRendered);
	}

	return 1;
}

static int DrawLevelOvr1P_GridBucketDeepest(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                            const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                            const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress != 0)
	{
		DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	}

	int result = DrawLevelOvr1P_GridBucketDirectTail(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int DrawLevelOvr1P_GridBucketPreflight(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                              const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                              int faceIndex, const struct TextureLayout *texture, int depth, u32 allowedMask, u32 *inheritedOtEntry)
{
	u32 directMask = 0;

	if (cfg->isRendered)
	{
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
	}
	else if (!Ovr226_800a3b90_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_GridBucketDeepest(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	}

	return DrawLevelOvr1P_GridBucketNearOrDirect(cfg, pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int DrawLevelOvr1P_GridBucketDeepestCompact(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                   const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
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

		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, subIndices, faceIndex, texture, depth,
		                                        subdivisionCase->directMasks[subdivisionIndex], inheritedOtEntry))
		{
			return 0;
		}
	}

	return 1;
}

static int DrawLevelOvr1P_GridBucketHelperWrappers(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                   const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                   const struct TextureLayout *texture, int depth, u32 handlerAddress, int handlerSlot, u32 *inheritedOtEntry)
{
	const u32 allowedQuad = DRAW_LEVEL_OVR1P_DIRECT_QUAD;
	const u32 allowedTriPrimary = DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	const u32 allowedTriSecondary = DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;

	if (cfg->useDeepestCompact && DrawLevelOvr1P_HandlerUsesDeepestCompactGrid(handlerAddress) && DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_GridBucketDeepestCompact(cfg, pb, primMem, block, projected, faceIndex, texture, depth, handlerSlot, inheritedOtEntry);
	}

	switch (handlerSlot)
	{
	case 0:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	case 1:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                          allowedQuad, inheritedOtEntry);
	case 2:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                        allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	case 3:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                          allowedQuad, inheritedOtEntry);
	case 4:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                        allowedTriPrimary, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	case 7:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	case 9:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth,
		                                        allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	case 11:
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, texture, depth,
		                                        allowedQuad, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth,
		                                        allowedTriSecondary, inheritedOtEntry))
		{
			return 0;
		}
		if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
		                                        inheritedOtEntry))
		{
			return 0;
		}
		return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
		                                          inheritedOtEntry);
	default:
		break;
	}

	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
	if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, texture, depth, allowedQuad,
	                                        inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
	if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, texture, depth, allowedQuad,
	                                        inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x30);
	if (!DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, texture, depth, allowedQuad,
	                                        inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x3c);
	return DrawLevelOvr1P_GridBucketPreflight(cfg, pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, texture, depth, allowedQuad,
	                                          inheritedOtEntry);
}

static int DrawLevelOvr1P_GridBucketNearOrDirect(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                 const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                 int faceIndex, const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset,
                                                 u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return DrawLevelOvr1P_GridBucketDirectTail(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	switch (cfg->subdivisionMode)
	{
	case DRAW_LEVEL_SUBDIV_GROUND_4X2_LIST:
		Ovr226_800a56f4_BuildGround4x2ListSubdivisionFrame(sub, projected, indices);
		break;
	case DRAW_LEVEL_SUBDIV_GROUND_4X2_RENDERED:
		Ovr226_800a6510_BuildGround4x2RenderedSubdivisionFrame(sub, projected, indices);
		break;
	case DRAW_LEVEL_SUBDIV_DYNAMIC:
		DrawLevelOvr1P_BuildDynamicSubdivisionFrame(sub, projected, indices, 0, cfg->isRendered);
		break;
	case DRAW_LEVEL_SUBDIV_WIDE_DYNAMIC:
		DrawLevelOvr1P_BuildDynamicSubdivisionFrame(sub, projected, indices, 1, cfg->isRendered);
		break;
	}

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return DrawLevelOvr1P_GridBucketHelperWrappers(cfg, pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, handlerSlot, inheritedOtEntry);
}

static int DrawLevelOvr1P_GridBucketSelectorNearGate(const struct DrawLevelGridBucketConfig *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                     struct DrawLevelOvr1PScratchVertex *projected, struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;
	u32 *inheritedOtEntry;
	struct TextureLayout *texture;

	u32 tableWord = DrawLevelOvr1P_Select4x1ProjectedFace(projected, block, faceIndex, indices);
	if (cfg->isRendered)
	{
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

		DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
		u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
		inheritedOtEntry = Ovr226_800a4978_ResolveGround4x1RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
		texture = Ovr226_800a49e0_SelectGround4x1RenderedTexture(block, projected, maxDepth);
	}
	else
	{
		if (!Ovr226_800a3c70_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
		{
			return 1;
		}

		u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
		int inheritedOtIndex = Ovr226_800a3d98_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);
		inheritedOtEntry = (inheritedOtIndex < 0) ? NULL : &pb->ptrOT[inheritedOtIndex];
		texture = Ovr226_800a3e00_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	}

	if (texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
	}

	return DrawLevelOvr1P_GridBucketNearOrDirect(cfg, pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static const struct DrawLevelGridBucketConfig sDrawLevelGround4x2ListBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_LIST_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_GROUND_4X2_LIST,
    .isRendered = 0,
    .useDeepestCompact = 1,
};

static const struct DrawLevelGridBucketConfig sDrawLevelDynamicListBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_LIST_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_DYNAMIC,
    .isRendered = 0,
    .useDeepestCompact = 0,
};

static const struct DrawLevelGridBucketConfig sDrawLevelWideDynamicBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_LIST_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_WIDE_DYNAMIC,
    .isRendered = 0,
    .useDeepestCompact = 0,
};

static const struct DrawLevelGridBucketConfig sDrawLevelGround4x2RenderedBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X2_RENDERED_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_GROUND_4X2_RENDERED,
    .isRendered = 1,
    .useDeepestCompact = 1,
};

static const struct DrawLevelGridBucketConfig sDrawLevelDynamicRenderedBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_DYNAMIC_RENDERED_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_DYNAMIC,
    .isRendered = 1,
    .useDeepestCompact = 0,
};

static const struct DrawLevelGridBucketConfig sDrawLevelQuad4x4RenderedBucket = {
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_QUAD_4X4_RENDERED_DIRECT_GT4,
    .subdivisionMode = DRAW_LEVEL_SUBDIV_WIDE_DYNAMIC,
    .isRendered = 1,
    .useDeepestCompact = 0,
};

static int Ovr226_800a58ec_Ground4x2SelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                     struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelGround4x2ListBucket, pb, primMem, projected, block, faceIndex);
}

static int Ovr226_800a7668_DynamicListSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                       struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelDynamicListBucket, pb, primMem, projected, block, faceIndex);
}

static int Ovr226_800a9288_WideDynamicSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                       struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelWideDynamicBucket, pb, primMem, projected, block, faceIndex);
}

static int Ovr226_800a6740_Ground4x2RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                             struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelGround4x2RenderedBucket, pb, primMem, projected, block, faceIndex);
}

static int Ovr226_800a8380_DynamicRenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                           struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelDynamicRenderedBucket, pb, primMem, projected, block, faceIndex);
}

static int Ovr226_800a9fa0_Quad4x4RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                           struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_GridBucketSelectorNearGate(&sDrawLevelQuad4x4RenderedBucket, pb, primMem, projected, block, faceIndex);
}
