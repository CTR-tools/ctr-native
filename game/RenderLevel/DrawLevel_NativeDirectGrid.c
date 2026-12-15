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

struct DrawLevelGridWrapperStep
{
	const int *indices;
	int fullDynamicFaceIndex;
	u32 allowedMask;
};

struct DrawLevelGridWrapperSeq
{
	int count;
	struct DrawLevelGridWrapperStep steps[4];
};

static const struct DrawLevelGridWrapperSeq *DrawLevelOvr1P_GetGridWrapperSeq(int slot)
{
	static const struct DrawLevelGridWrapperSeq sSeqs[8] = {
	    // slot 0
	    {3,
		 {{sDrawLevelOvr1PGridMixedFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridMixedFaceIndices[1], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 1
	    {3,
		 {{sDrawLevelOvr1PGridFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridExtraFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridExtraFaceIndices[3], 3, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 2
	    {4,
		 {{sDrawLevelOvr1PGridExtraFaceIndices[3], 3, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY},
		  {sDrawLevelOvr1PGridFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 3
	    {3,
		 {{sDrawLevelOvr1PGridExtraFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridExtraFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 4
	    {4,
		 {{sDrawLevelOvr1PGridExtraFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY},
		  {sDrawLevelOvr1PGridFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 7
	    {3,
		 {{sDrawLevelOvr1PGridMixedFaceIndices[2], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridMixedFaceIndices[3], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[3], 3, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 9
	    {4,
		 {{sDrawLevelOvr1PGridExtraFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY},
		  {sDrawLevelOvr1PGridFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[3], 3, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	    // slot 11
	    {4,
		 {{sDrawLevelOvr1PGridExtraFaceIndices[0], 0, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[1], 1, DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY},
		  {sDrawLevelOvr1PGridFaceIndices[2], 2, DRAW_LEVEL_OVR1P_DIRECT_QUAD},
		  {sDrawLevelOvr1PGridFaceIndices[3], 3, DRAW_LEVEL_OVR1P_DIRECT_QUAD}}},
	};

	switch (slot)
	{
	case 0:
		return &sSeqs[0];
	case 1:
		return &sSeqs[1];
	case 2:
		return &sSeqs[2];
	case 3:
		return &sSeqs[3];
	case 4:
		return &sSeqs[4];
	case 7:
		return &sSeqs[5];
	case 9:
		return &sSeqs[6];
	case 11:
		return &sSeqs[7];
	default:
		return NULL;
	}
}
