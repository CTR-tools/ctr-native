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

static int Ovr226_800a6d6c_WriteGround4x2RenderedClippedRecordAtOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                                        const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count,
                                                                        u32 *otEntry)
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

	struct DrawLevelOvr1PClipRecord *record = (struct DrawLevelOvr1PClipRecord *)cursor;
	record->header = DrawLevelOvr1P_GetRenderedClipRecordHeader(block, count);
	record->otEntry = (u32)(u32)otEntry;
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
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
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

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

static int Ovr226_800a898c_WriteDynamicRenderedClippedRecordAtOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count,
                                                                      u32 *otEntry)
{
	struct DrawLevelOvr1PClipRecord *record;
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

	record = (struct DrawLevelOvr1PClipRecord *)cursor;
	record->header = DrawLevelOvr1P_GetRenderedClipRecordHeader(block, count);
	record->otEntry = (u32)(u32)otEntry;
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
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
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800a87cc_DispatchDynamicRenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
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

static int Ovr226_800aa5ac_WriteQuad4x4RenderedClippedRecordAtOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                                      const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count,
                                                                      u32 *otEntry)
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

	struct DrawLevelOvr1PClipRecord *record = (struct DrawLevelOvr1PClipRecord *)cursor;
	record->header = DrawLevelOvr1P_GetRenderedClipRecordHeader(block, count);
	record->otEntry = (u32)(u32)otEntry;
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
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
	u32 nearMask = DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, thresholdScratchOffset);

	if (nearMask == 0)
	{
		return Ovr226_800aa3ec_DispatchQuad4x4RenderedDirectTail(pb, primMem, block, projected, indices, faceIndex, texture, inheritedOtEntry);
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
