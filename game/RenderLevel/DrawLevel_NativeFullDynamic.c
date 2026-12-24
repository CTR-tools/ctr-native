static int DrawLevelOvr1P_Emit4x1ListSelectedFace(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                  struct QuadBlock *block, int faceIndex)
{
	// NOTE(aalhendi): Retail 0x800a3c70 owns selector decode, table-word
	// storage, offscreen/direct-mask preflight, texture/UV selection, and
	// near-mask dispatch for each 4x1 list face.
	return DrawLevelOvr1P_Ground4x1ListSelectorNearGate(pb, primMem, projected, block, faceIndex);
}

static void DrawLevelOvr1P_SetRenderedListCursor(struct QuadBlock **renderedList)
{
	DrawLevelOvr1P_Scratch()->renderedOverflowPtr32 = (u32)renderedList;
}

static void DrawLevelOvr1P_SetRenderedOverflowBase(struct QuadBlock **renderedList)
{
	sDrawLevelOvr1P_RenderedOverflowBase = renderedList;
}

void DrawLevelOvr1P_SetViewportScratchContext(struct PushBuffer *pb, const int *visFaceList, u8 *clipStart, u8 *clipCursor,
                                              struct QuadBlock **renderedOverflowBase)
{
	DrawLevelOvr1P_SetRenderedListCursor(renderedOverflowBase);
	DrawLevelOvr1P_SetClipRecordCursor(clipCursor);
	DrawLevelOvr1P_Scratch()->visFaceListPtr32 = (u32)visFaceList;
	DrawLevelOvr1P_SetClipRecordStart(clipStart);
	DrawLevelOvr1P_SetRenderedOverflowBase(renderedOverflowBase);
	DrawLevelOvr1P_SetEntryGteAndCameraScratch(pb);
}

void DrawLevelOvr_ClearRenderedOverflowBase(int playerIndex)
{
	struct QuadBlock **renderedOverflowBase = (struct QuadBlock **)ptrRenderedQuadblockDestination_forEachPlayer[playerIndex];

	if (renderedOverflowBase != NULL)
	{
		*renderedOverflowBase = NULL;
	}
}

int DrawLevelOvr_ConsumeClipRecordsForViewport(struct PushBuffer *pb, struct PrimMem *primMem, u8 *clipCursor, int playerIndex,
                                               int (*consume)(struct PushBuffer *pb, struct PrimMem *primMem, u8 *clipCursor, int playerIndex))
{
	u8 *start = PtrClipBuffer[playerIndex];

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

	return quadBlocksRendered;
}

static struct QuadBlock **DrawLevelOvr1P_GetRenderedListCursor(void)
{
	return (struct QuadBlock **)(u32)DrawLevelOvr1P_Scratch()->renderedOverflowPtr32;
}

static struct QuadBlock **DrawLevelOvr1P_GetRenderedOverflowEnd(struct QuadBlock **base)
{
	struct QuadBlock **arrayEnd = &quadBlocksRendered[sizeof(quadBlocksRendered) / sizeof(quadBlocksRendered[0])];
	struct GameTracker *gGT = GAME_TRACKER;

	if (base == NULL)
	{
		return NULL;
	}

	if ((gGT != NULL) && (gGT->numPlyrCurrGame <= 1) && (base == quadBlocksRendered))
	{
		return arrayEnd;
	}

	struct QuadBlock **sliceEnd = base + 0x40;
	if ((base >= quadBlocksRendered) && (base < arrayEnd) && (sliceEnd > arrayEnd))
	{
		return arrayEnd;
	}

	return sliceEnd;
}

static void DrawLevelOvr1P_AppendRenderedQuadBlock(struct QuadBlock *block)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListCursor();
	struct QuadBlock **base = DrawLevelOvr1P_GetRenderedOverflowBase();
	struct QuadBlock **end = DrawLevelOvr1P_GetRenderedOverflowEnd(base);

	if ((renderedList == NULL) || (base == NULL) || (renderedList < base) || (renderedList >= end - 1))
	{
		return;
	}

	*renderedList = block;
	DrawLevelOvr1P_SetRenderedListCursor(renderedList + 1);
}

static void DrawLevelOvr1P_TerminateRenderedListCursor(void)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListCursor();
	struct QuadBlock **base = DrawLevelOvr1P_GetRenderedOverflowBase();
	struct QuadBlock **end = DrawLevelOvr1P_GetRenderedOverflowEnd(base);

	if ((renderedList == NULL) || (base == NULL) || (renderedList < base))
	{
		return;
	}

	if (renderedList >= end)
	{
		end[-1] = NULL;
		return;
	}

	*renderedList = NULL;
}

static struct TextureLayout *DrawLevelOvr1P_PrepareFullDynamicLowUv(struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	const int *indices = sDrawLevelOvr1PFullDynamicLowIndices;
	struct TextureLayout *texture = DrawLevelOvr1P_ResolveTexturePointer((u32)block->ptr_texture_low);

	// NOTE(aalhendi): Retail full-dynamic 0x800a0ef4 seeds low-LOD UVs before
	// choosing either the direct low quad or the near/transition helper table.
	// Retail cave1/4P leaves one non-water quadblock with ptr_texture_low == NULL
	// (PS1 silently reads low RAM at 0x00000000); fall back to a mid texture or
	// zeroed UVs so native never dereferences NULL.
	DrawLevelOvr1P_Scratch()->selected4x1TableWord = 0;

	if (texture == NULL)
	{
		for (int faceIndex = 0; faceIndex < 4 && texture == NULL; faceIndex++)
		{
			texture = DrawLevelOvr1P_ResolveMidTexture(block, faceIndex);
		}
	}

	u32 uv0 = 0;
	u32 uv1 = 0;
	u32 uv2 = 0;
	if (texture != NULL)
	{
		uv0 = CTR_ReadU32At(texture, 0);
		uv1 = CTR_ReadU32At(texture, 4);
		uv2 = CTR_ReadU32At(texture, 8);
	}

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

static int DrawLevelOvr1P_EmitFullDynamicGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, struct TextureLayout *texture,
                                                int secondary)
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

static int DrawLevelOvr1P_EmitFullDynamicGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, struct TextureLayout *texture)
{
	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOt(pb, primMem, block, projected, indices, faceIndex, texture, 0,
	                                                           sDrawLevelOvr1P_FullDynamicInheritedOtIndex, DRAW_LEVEL_OVR1P_PRIM_CODE_AUTO);
}

static int DrawLevelOvr1P_EmitFullDynamicDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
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
		return DrawLevelOvr1P_EmitFullDynamicGT3Raw(pb, primMem, block, projected, indices, faceIndex, texture, 0);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT3_SECOND_229:
		return DrawLevelOvr1P_EmitFullDynamicGT3Raw(pb, primMem, block, projected, indices, faceIndex, texture, 1);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_DIRECT_GT4_229:
		return DrawLevelOvr1P_EmitFullDynamicGT4Raw(pb, primMem, block, projected, indices, faceIndex, texture);
	default:
		return 1;
	}
}

static int DrawLevelOvr1P_IsSplitGroundListADirectHandler(DrawLevelOvrRetailLabel handlerAddress)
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

static int DrawLevelOvr1P_EmitFullDynamicDeepestDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                           struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                           struct TextureLayout *texture)
{
	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetDirectHandlerAddress(DrawLevelOvr1P_Scratch()->directMask);

	if (!DrawLevelOvr1P_IsSplitGroundListADirectHandler(handlerAddress))
	{
		return DrawLevelOvr1P_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	DrawLevelOvr1P_PrepareDeepestMosaicUv(projected, indices, handlerAddress);
	int result = DrawLevelOvr1P_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	DrawLevelOvr1P_RestoreProjectedUvScratch();
	return result;
}

static u32 DrawLevelOvr1P_SelectFullDynamicNearMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 scratchOffset)
{
	return DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, indices, scratchOffset);
}

static int DrawLevelOvr1P_DispatchFullDynamicNearSubdivision(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                             struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                             struct TextureLayout *texture, int depth, u32 directMask, u32 thresholdScratchOffset)
{
	(void)directMask;
	u32 nearMask = DrawLevelOvr1P_SelectFullDynamicNearMask(projected, indices, thresholdScratchOffset);
	if (nearMask == 0)
	{
		return DrawLevelOvr1P_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	if (depth >= DRAW_LEVEL_OVR1P_MAX_NEAR_SUBDIV_DEPTH)
	{
		return DrawLevelOvr1P_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST);
	DrawLevelOvr1P_SetPreviousRecursiveHandler(handlerAddress);

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	DrawLevelOvr1P_BuildDynamicSubdivisionFrame(sub, projected, indices, 0, 0);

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
	if (!DrawLevelOvr1P_FullDynamicRecursiveGate(projected, indices, allowedMask, &gate))
	{
		return 1;
	}

	if (gate.forceDirect)
	{
		return DrawLevelOvr1P_EmitFullDynamicDeepestDirectTail(pb, primMem, block, projected, indices, faceIndex, texture);
	}

	return DrawLevelOvr1P_DispatchFullDynamicNearSubdivision(pb, primMem, block, projected, indices, faceIndex, texture, depth, gate.directMask, 0x28);
}

static int DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                                  struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                  struct TextureLayout *texture, int depth, u32 allowedMask)
{
	return DrawLevelOvr1P_EmitFullDynamicTerminalFaceSlotMode(pb, primMem, block, projected, indices, faceIndex, texture, depth, allowedMask, 0);
}

static int DrawLevelOvr1P_SelectFullDynamicDirectSlot(struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int *indices,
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
	if (!DrawLevelOvr1P_SelectFullDynamicDirectSlot(block, projected, faceIndex, indices, &texture, &directMask))
	{
		return 1;
	}

	return DrawLevelOvr1P_DispatchFullDynamicNearSubdivision(pb, primMem, block, projected, indices, faceIndex, texture, depth, directMask, 0x24);
}

static int DrawLevelOvr1P_DispatchFullDynamicHelperSequence(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                            struct DrawLevelOvr1PScratchVertex *projected, DrawLevelOvrRetailLabel handlerAddress,
                                                            struct TextureLayout *texture, int depth)
{
	int slot;

	switch (handlerAddress)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT0_229:
		slot = 0;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT1_229:
		slot = 1;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT2_229:
		slot = 2;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT3_229:
		slot = 3;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT4_229:
		slot = 4;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT7_229:
		slot = 7;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT9_229:
		slot = 9;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_SLOT11_229:
		slot = 11;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_FULL_DYNAMIC_HELPER_DEFAULT_229:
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
		for (int faceIndex = 0; faceIndex < 4; faceIndex++)
		{
			DrawLevelOvr1P_SetGridFaceSlot(projected, faceIndex);
			if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[faceIndex], faceIndex,
			                                                            texture, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD))
			{
				return 0;
			}
		}
		return 1;
	default:
		return 1;
	}

	const struct DrawLevelGridWrapperSeq *seq = DrawLevelOvr1P_GetGridWrapperSeq(slot);
	for (int step = 0; step < seq->count; step++)
	{
		if (!DrawLevelOvr1P_EmitFullDynamicTerminalFacePreserveSlot(pb, primMem, block, projected, seq->steps[step].indices,
		                                                            seq->steps[step].fullDynamicFaceIndex, texture, depth, seq->steps[step].allowedMask))
		{
			return 0;
		}
	}
	return 1;
}

static u32 DrawLevelOvr1P_SelectFullDynamicTopNearMask(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return DrawLevelOvr1P_GetProjectedNearMaskAtScratchOffset(projected, sDrawLevelOvr1PFullDynamicLowIndices, 0x14);
}

static int DrawLevelOvr1P_DispatchFullDynamicLowDirect(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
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

	return DrawLevelOvr1P_EmitFullDynamicDirectTail(pb, primMem, block, projected, indices, -1, texture);
}

static void DrawLevelOvr1P_ProjectFullDynamicLastPair(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	struct LevVertex *vertex7 = &vertices[block->index[7]];
	struct LevVertex *vertex8 = &vertices[block->index[8]];
	s16 unusedSxy[2];
	u32 depth7;
	u32 depth8;
	u32 unusedDepth;

	DrawLevelOvr1P_CopySourceVertex(&projected[7], vertex7);
	DrawLevelOvr1P_CopySourceVertex(&projected[8], vertex8);

	// NOTE(aalhendi): Retail 0x800a11e0 uses ldv01, preserving V2 from vertex 6.
	MTC2(CTR_ReadU32LE(&vertex7->pos.x), 0);
	MTC2(CTR_ReadU32LE(&vertex7->pos.z), 1);
	MTC2(CTR_ReadU32LE(&vertex8->pos.x), 2);
	MTC2(CTR_ReadU32LE(&vertex8->pos.z), 3);
	gte_rtpt();
	CTR_GteStoreSXY3(&projected[7].posScreen[0], &projected[8].posScreen[0], &unusedSxy[0]);
	gte_stsz3(&depth7, &depth8, &unusedDepth);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[7], depth7);
	DrawLevelOvr1P_StoreProjectedDepthWord(&projected[8], depth8);
}

static void DrawLevelOvr1P_ProjectFullDynamicHighGrid(struct LevVertex *vertices, const struct QuadBlock *block, struct DrawLevelOvr1PScratchVertex *projected)
{
	DrawLevelOvr1P_ProjectVertexTripleFullDepth(vertices, block, projected, 4, 5, 6);
	DrawLevelOvr1P_ProjectFullDynamicLastPair(vertices, block, projected);
}

static int DrawLevelOvr1P_DispatchFullDynamicTransitionGrid(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block, struct LevVertex *vertices,
                                                            struct DrawLevelOvr1PScratchVertex *projected, u32 nearMask, struct TextureLayout *texture)
{
	DrawLevelOvr1P_ProjectFullDynamicHighGrid(vertices, block, projected);
	DrawLevelOvr1P_AdjustFullDynamicMidVertices(projected, vertices, block);
	DrawLevelOvr1P_AdjustFullDynamicMidUvs(projected);

	return DrawLevelOvr1P_DispatchFullDynamicHelperSequence(
	    pb, primMem, block, projected, DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST), texture, 0);
}

static int DrawLevelOvr1P_EmitFullDynamicQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block, struct LevVertex *vertices)
{
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	DrawLevelOvr1P_ProjectFullDynamicLowQuad(vertices, block, projected);
	struct TextureLayout *texture = DrawLevelOvr1P_PrepareFullDynamicLowUv(block, projected);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, sDrawLevelOvr1PFullDynamicLowIndices);
	DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(block, projected, maxDepth, -1);
	u32 nearMask = DrawLevelOvr1P_SelectFullDynamicTopNearMask(projected);

	if (nearMask == 0)
	{
		return DrawLevelOvr1P_DispatchFullDynamicLowDirect(pb, primMem, block, projected, texture);
	}

	return DrawLevelOvr1P_DispatchFullDynamicTransitionGrid(pb, primMem, block, vertices, projected, nearMask, texture);
}

static void DrawLevelOvr1P_SeedFullDynamicVisibilityScratch(const int *visFaceList, const struct QuadBlock *block)
{
	u32 blockID = (u16)block->blockID;
	const u32 *word = (const u32 *)((const u8 *)visFaceList + ((blockID >> 3) & 0x1fc));

	DrawLevelOvr1P_Scratch()->visibilityWordPtr32 = (u32)word;
	DrawLevelOvr1P_Scratch()->visibilityBitIndex = blockID & 0x1f;
	DrawLevelOvr1P_Scratch()->visibilityWord = *word;
}

static int DrawLevelOvr1P_ConsumeFullDynamicVisibilityBit(void)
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
		DrawLevelOvr1P_Scratch()->visibilityWordPtr32 = (u32)wordPtr;
		DrawLevelOvr1P_Scratch()->visibilityWord = word;
	}

	shifted = word << bitIndex;
	DrawLevelOvr1P_Scratch()->visibilityBitIndex = bitIndex - 1;
	return (s32)shifted < 0;
}

int DrawLevelOvr1P_DrawFullDynamicBspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                          const int *visFaceList)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		if (quadCount > 0)
		{
			DrawLevelOvr1P_SeedFullDynamicVisibilityScratch(visFaceList, block);
		}

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_FULL_DYNAMIC))
			{
				return 0;
			}

			if (DrawLevelOvr1P_ConsumeFullDynamicVisibilityBit())
			{
				if (!DrawLevelOvr1P_EmitFullDynamicQuadBlock(pb, primMem, block, vertices))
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

void DrawLevelOvr1P_SetSplitGroundThresholdScratch(void)
{
	DrawLevelOvr1P_RenderScratch()->depthScale = 0x780;
	DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold0 = 0x640;
	DrawLevelOvr1P_RenderScratch()->textureLodDepthThreshold1 = 0x500;
	DrawLevelOvr1P_RenderScratch()->topLevelNearDepthThreshold = 0x280;
	DrawLevelOvr1P_RenderScratch()->recursiveNearDepthThreshold = 0x140;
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

	struct TextureLayout *texture = DrawLevelOvr1P_PrepareFullDynamicLowUv(block, projected);
	u32 maxDepth = DrawLevelOvr1P_GetProjectedMaxDepth(projected, sDrawLevelOvr1PFullDynamicLowIndices);
	DrawLevelOvr1P_SetFullDynamicInheritedOtIndex(block, projected, maxDepth, -1);
	u32 nearMask = DrawLevelOvr1P_SelectFullDynamicTopNearMask(projected);
	if (nearMask == 0)
	{
		return DrawLevelOvr1P_DispatchFullDynamicLowDirect(pb, primMem, block, projected, texture);
	}

	if (DrawLevelOvr1P_ProjectSplitGroundListATransitionGrid(vertices, block, projected))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	return DrawLevelOvr1P_DispatchFullDynamicHelperSequence(
	    pb, primMem, block, projected, DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST), texture, 0);
}

int DrawLevelOvr1P_DrawSplitGroundListABspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                               const int *visFaceList)
{
	DrawLevelOvr1P_SetSplitGroundThresholdScratch();

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		DrawLevelOvr1P_SeedFullDynamicVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
			{
				return 0;
			}

			if (DrawLevelOvr1P_ConsumeFullDynamicVisibilityBit())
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
		return DrawLevelOvr1P_Ground4x1RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	case DRAW_LEVEL_OVR1P_BUCKET_4X2_RENDERED:
		return DrawLevelOvr1P_Ground4x2RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_RENDERED:
		return DrawLevelOvr1P_DynamicRenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);

	default:
		return DrawLevelOvr1P_Quad4x4RenderedSelectorNearGate(pb, primMem, projected, block, faceIndex);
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

static int DrawLevelOvr1P_EmitBspListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block, int role)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();
	enum DrawLevelOvr1PGridSlotMode slotMode = (role == DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST || role == DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST)
	                                               ? DRAW_LEVEL_OVR1P_GRID_SLOT_FACE
	                                               : DRAW_LEVEL_OVR1P_GRID_SLOT_WORD;

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_POS_FLAGS, slotMode))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	for (int faceIndex = 0; faceIndex < 4; faceIndex++)
	{
		int ok;

		switch (role)
		{
		case DRAW_LEVEL_OVR1P_BUCKET_4X1_LIST:
			ok = DrawLevelOvr1P_Emit4x1ListSelectedFace(pb, primMem, projected, block, faceIndex);
			break;
		case DRAW_LEVEL_OVR1P_BUCKET_4X2_LIST:
			ok = DrawLevelOvr1P_Ground4x2SelectorNearGate(pb, primMem, projected, block, faceIndex);
			break;
		case DRAW_LEVEL_OVR1P_BUCKET_DYNAMIC_LIST:
			ok = DrawLevelOvr1P_DynamicListSelectorNearGate(pb, primMem, projected, block, faceIndex);
			break;
		default:
			ok = DrawLevelOvr1P_WideDynamicSelectorNearGate(pb, primMem, projected, block, faceIndex);
			break;
		}
		if (!ok)
		{
			return 0;
		}
	}

	return 1;
}

int DrawLevelOvr1P_DrawBspListQuadBlocks(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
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
		DrawLevelOvr1P_SeedFullDynamicVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, reserve))
			{
				return 0;
			}

			if (DrawLevelOvr1P_ConsumeFullDynamicVisibilityBit())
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
