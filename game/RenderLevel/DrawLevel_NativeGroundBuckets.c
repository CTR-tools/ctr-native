struct DrawLevelGround4x1Config
{
	u32 subdivALabel;
	u32 subdivBLabel;
	u32 helperDefaultLabel;
	u32 gt3PrimaryLabel;
	u32 gt3SecondLabel;
	u32 gt4Label;
	int isRendered;
};

static int DrawLevelOvr1P_Ground4x1NearOrDirect(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                int faceIndex, const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset,
                                                u32 *inheritedOtEntry);

static int DrawLevelOvr1P_SelectAndStoreGround4x1DirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask,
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

static int DrawLevelOvr1P_SelectAndStoreGround4x1SelectorDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 tableWord,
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

static int DrawLevelOvr1P_ResolveGround4x1SelectorOtIndex(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth,
                                                          int faceIndex)
{
	u32 slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
	s8 drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));
	s32 otIndex = (s32)(maxDepth >> 6) + drawOrder;

	// NOTE(aalhendi): Retail 0x800a3df4 clamps only negative GP/OT offsets
	// back to the OT base. There is no upper clamp in this selector span.
	return otIndex < 0 ? 0 : otIndex;
}

static u32 *DrawLevelOvr1P_ResolveGround4x1RenderedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, u32 maxDepth, int faceIndex)
{
	int otIndex = DrawLevelOvr1P_ResolveGround4x1SelectorOtIndex(block, projected, maxDepth, faceIndex);

	return &pb->ptrOT[otIndex];
}

static struct TextureLayout *DrawLevelOvr1P_SelectGround4x1SelectorTexture(const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                           u32 maxDepth)
{
	struct TextureLayout *texture = DrawLevelOvr1P_ResolveProjectedMidTexture(block, projected);

	if (texture == NULL)
	{
		return NULL;
	}

	u32 mosaicWord = CTR_ReadU32LE((const u8 *)texture + 0x24);
	DrawLevelOvr1P_Scratch()->mosaicTextureWord = mosaicWord;

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold0)
	{
		texture++;
	}

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold1)
	{
		texture++;
	}

	if ((s32)maxDepth < DrawLevelOvr1P_RenderScratch()->topLevelNearDepthThreshold && !DrawLevelOvr1P_TreatAsRetailNegativeTextureWord(mosaicWord))
	{
		texture++;
	}

	return texture;
}

static int DrawLevelOvr1P_WriteRenderedClippedRecordAtOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, u32 *otEntry)
{
	u8 *cursor = DrawLevelOvr1P_GetClipRecordCursor();
	u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);

	(void)pb;

	if (otEntry == NULL)
	{
		return 1;
	}

	if (!DrawLevelOvr1P_ShouldWriteRenderedClippedRecord(projected, indices, count))
	{
		return 1;
	}

	if (!DrawLevelOvr1P_CanWriteClipRecord(cursor, recordSize))
	{
		return 1;
	}

	struct DrawLevelOvr1PClipRecord *record = (struct DrawLevelOvr1PClipRecord *)cursor;
	record->header = DrawLevelOvr1P_GetRenderedClipRecordHeader(block, count);
	record->otEntry = (u32)otEntry;
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
}

static void DrawLevelOvr1P_PrepareGround4x1DeepestUv(const struct DrawLevelGround4x1Config *cfg, const struct DrawLevelOvr1PScratchVertex *projected,
                                                     const int *indices)
{
	if (projected != CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_DEEPEST_PROJECTED_FRAME_OFFSET))
	{
		return;
	}

	u32 mosaicBase = DrawLevelOvr1P_Scratch()->mosaicTextureWord;
	// NOTE(aalhendi): Retail dereferences scratch 0x84 directly. Native can
	// carry host-rebased level words here, so only follow pointer-shaped
	// values that belong to level texture data.
	if (mosaicBase == 0 || !DrawLevelOvr1P_IsNativeLevelTexturePointer(mosaicBase))
	{
		DrawLevelOvr1P_RestoreProjectedUvScratch();
		return;
	}

	if (DrawLevelOvr1P_Scratch()->previousDirectHandlerAddress != cfg->helperDefaultLabel)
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

	const u8 *source = (const u8 *)(mosaicBase + sourceOffset);
	u32 uv0 = CTR_ReadU32LE(source + 0);
	u32 uv1 = CTR_ReadU32LE(source + 4);

	struct DrawLevelOvr1PScratchVertex *mutableProjected = (struct DrawLevelOvr1PScratchVertex *)projected;
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = uv0;
	mutableProjected[indices[0]].flags = (u16)uv0;
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = uv1;
	mutableProjected[indices[1]].flags = (u16)uv1;
	mutableProjected[indices[2]].flags = CTR_ReadU16LE(source + 8);
	mutableProjected[indices[3]].flags = CTR_ReadU16LE(source + 10);
}

static int DrawLevelOvr1P_EmitGround4x1GT3(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                           u32 *otEntry, int secondary, int isRendered)
{
	int triIndices[3];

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

	if (isRendered)
	{
		if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
		{
			return 1;
		}

		if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
		{
			return DrawLevelOvr1P_WriteRenderedClippedRecordAtOtEntry(pb, block, projected, triIndices, 3, otEntry);
		}

		return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, texture, otEntry,
		                                                               DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
	}

	POLY_GT3 *prim = primMem->cursor;
	POLY_GT3 *nextPrim = prim + 1;

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, triIndices, 3);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x36, 0x34);

	DrawLevelOvr1P_WriteProjectedGT3(prim, projected, triIndices, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 9, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int DrawLevelOvr1P_EmitGround4x1GT4(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, const struct TextureLayout *texture,
                                           u32 *otEntry, int isRendered)
{
	if (otEntry == NULL)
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
			return DrawLevelOvr1P_WriteRenderedClippedRecordAtOtEntry(pb, block, projected, indices, 4, otEntry);
		}

		return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, texture, otEntry,
		                                                                DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
	}

	POLY_GT4 *prim = primMem->cursor;
	POLY_GT4 *nextPrim = prim + 1;

	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 4);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x3e, 0x3c);

	DrawLevelOvr1P_WriteProjectedGT4(prim, projected, indices, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 12, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int DrawLevelOvr1P_Ground4x1DirectTail(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                              const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                              const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	u32 handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	if (handlerAddress == cfg->gt3PrimaryLabel)
	{
		return DrawLevelOvr1P_EmitGround4x1GT3(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 0, cfg->isRendered);
	}

	if (handlerAddress == cfg->gt3SecondLabel)
	{
		return DrawLevelOvr1P_EmitGround4x1GT3(pb, primMem, block, projected, indices, texture, inheritedOtEntry, 1, cfg->isRendered);
	}

	if (handlerAddress == cfg->gt4Label)
	{
		return DrawLevelOvr1P_EmitGround4x1GT4(pb, primMem, block, projected, indices, texture, inheritedOtEntry, cfg->isRendered);
	}

	return 1;
}

static int DrawLevelOvr1P_Ground4x1Deepest(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                           const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                           const struct TextureLayout *texture, u32 *inheritedOtEntry)
{
	DrawLevelOvr1P_PrepareGround4x1DeepestUv(cfg, projected, indices);
	int result = DrawLevelOvr1P_Ground4x1DirectTail(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);

	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static int DrawLevelOvr1P_Ground4x1Preflight(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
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
		else if (!DrawLevelOvr1P_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
		{
			return 1;
		}
	}
	else if (!DrawLevelOvr1P_SelectAndStoreGround4x1DirectMask(projected, indices, allowedMask, &directMask))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return DrawLevelOvr1P_Ground4x1Deepest(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	}

	return DrawLevelOvr1P_Ground4x1NearOrDirect(cfg, pb, primMem, block, projected, indices, faceIndex, texture, depth, 0x28, inheritedOtEntry);
}

static int DrawLevelOvr1P_Ground4x1HelperWrappers(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                  const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected, int faceIndex,
                                                  const struct TextureLayout *texture, int depth, u32 handlerAddress, u32 *inheritedOtEntry)
{
	if (handlerAddress == cfg->subdivALabel)
	{
		const int firstIndices[4] = {0, 4, 2, 3};
		const int secondIndices[4] = {1, 3, 4, 2};

		if (!DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}

		return DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry);
	}

	if (handlerAddress == cfg->subdivBLabel)
	{
		const int firstIndices[4] = {1, 8, 0, 2};
		const int secondIndices[4] = {0, 1, 8, 3};

		if (!DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}

		return DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, secondIndices, faceIndex, texture, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry);
	}

	if (handlerAddress == cfg->helperDefaultLabel)
	{
		const int firstIndices[4] = {0, 4, 2, 8};
		const int secondIndices[4] = {4, 1, 8, 3};

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0x0);
		if (!DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, firstIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}

		DrawLevelOvr1P_SetGridFaceSlotWord(projected, 0xc);
		return DrawLevelOvr1P_Ground4x1Preflight(cfg, pb, primMem, block, projected, secondIndices, faceIndex, texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                         inheritedOtEntry);
	}

	return 1;
}

static int DrawLevelOvr1P_Ground4x1NearOrDirect(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                const struct QuadBlock *block, const struct DrawLevelOvr1PScratchVertex *projected, const int *indices,
                                                int faceIndex, const struct TextureLayout *texture, int depth, u32 thresholdScratchOffset,
                                                u32 *inheritedOtEntry)
{
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return DrawLevelOvr1P_Ground4x1DirectTail(cfg, pb, primMem, block, projected, indices, texture, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	DrawLevelOvr1P_BuildGround4x1SubdivisionFrame(sub, projected, indices, cfg->isRendered);

	u32 handlerAddress = *CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_DIRECT_NEAR_HANDLER_TABLE_OFFSET + nearMask);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	return DrawLevelOvr1P_Ground4x1HelperWrappers(cfg, pb, primMem, block, sub, faceIndex, texture, depth + 1, handlerAddress, inheritedOtEntry);
}

static int DrawLevelOvr1P_Ground4x1SelectorNearGate(const struct DrawLevelGround4x1Config *cfg, struct PushBuffer *pb, struct PrimMem *primMem,
                                                    struct DrawLevelOvr1PScratchVertex *projected, struct QuadBlock *block, int faceIndex)
{
	int indices[4];
	u32 directMask = 0;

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
		else if (!DrawLevelOvr1P_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
		{
			return 1;
		}

		DrawLevelOvr1P_StoreRenderedClipRecordHeader(tableWord);
	}
	else if (!DrawLevelOvr1P_SelectAndStoreGround4x1SelectorDirectMask(projected, indices, tableWord, &directMask))
	{
		return 1;
	}

	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, indices);
	u32 *inheritedOtEntry = DrawLevelOvr1P_ResolveGround4x1RenderedOtEntry(pb, block, projected, maxDepth, faceIndex);
	struct TextureLayout *texture = DrawLevelOvr1P_SelectGround4x1SelectorTexture(block, projected, maxDepth);
	if (texture != NULL)
	{
		DrawLevelOvr1P_WriteProjectedUv(projected, indices, texture, tableWord);
	}

	return DrawLevelOvr1P_Ground4x1NearOrDirect(cfg, pb, primMem, block, projected, indices, faceIndex, texture, 0, 0x24, inheritedOtEntry);
}

static const struct DrawLevelGround4x1Config sDrawLevelGround4x1ListBucket = {
    .subdivALabel = OVR226_RETAIL_LABEL_GROUND_4X1_LIST_SUBDIV_A,
    .subdivBLabel = OVR226_RETAIL_LABEL_GROUND_4X1_LIST_SUBDIV_B,
    .helperDefaultLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_HELPER_DEFAULT,
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_LIST_DIRECT_GT4,
    .isRendered = 0,
};

static const struct DrawLevelGround4x1Config sDrawLevelGround4x1RenderedBucket = {
    .subdivALabel = OVR226_RETAIL_LABEL_GROUND_4X1_RENDERED_SUBDIV_A,
    .subdivBLabel = OVR226_RETAIL_LABEL_GROUND_4X1_RENDERED_SUBDIV_B,
    .helperDefaultLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_HELPER_DEFAULT,
    .gt3PrimaryLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_PRIMARY,
    .gt3SecondLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT3_SECOND,
    .gt4Label = DRAW_LEVEL_OVR_RETAIL_LABEL_GROUND_4X1_RENDERED_DIRECT_GT4,
    .isRendered = 1,
};

static int DrawLevelOvr1P_Ground4x1ListSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                        struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_Ground4x1SelectorNearGate(&sDrawLevelGround4x1ListBucket, pb, primMem, projected, block, faceIndex);
}

static int DrawLevelOvr1P_Ground4x1RenderedSelectorNearGate(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                            struct QuadBlock *block, int faceIndex)
{
	return DrawLevelOvr1P_Ground4x1SelectorNearGate(&sDrawLevelGround4x1RenderedBucket, pb, primMem, projected, block, faceIndex);
}
