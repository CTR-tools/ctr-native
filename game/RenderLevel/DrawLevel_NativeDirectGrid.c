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
