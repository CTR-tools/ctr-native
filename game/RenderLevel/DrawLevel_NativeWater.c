static void DrawLevelOvr1P_ClearRenderedListForRole(struct DrawLevelOvr1PRenderList *renderList, int role)
{
	struct QuadBlock **renderedList = DrawLevelOvr1P_GetRenderedListForRole(renderList, role);

	if (renderedList != NULL)
	{
		*renderedList = NULL;
	}
}

static u32 Ovr226_800a262c_SelectWaterDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask)
{
	u32 directMask = 0;

	// NOTE(aalhendi): Retail 0x800a261c..0x800a2658 tests full color words at
	// scratch vertex +0x8, then masks the two water GT3 direct bits through t2.
	if ((DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[0]]) | DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[1]]) |
	     DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[2]])) != 0)
	{
		directMask |= DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY;
	}

	if ((DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[1]]) | DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[2]]) |
	     DrawLevelOvr1P_GetProjectedColorWord(&projected[indices[3]])) != 0)
	{
		directMask |= DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY;
	}

	return directMask & allowedMask;
}

static u32 Ovr226_800a262c_SelectAndStoreWaterDirectMask(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 allowedMask)
{
	u32 directMask = Ovr226_800a262c_SelectWaterDirectMask(projected, indices, allowedMask);

	DrawLevelOvr1P_Scratch()->directMask = directMask;
	return directMask;
}

static void DrawLevelOvr1P_BuildGridSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                     const int *indices, int writeClipBytes)
{
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]], writeClipBytes);
}

static void Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                            const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	for (s32 axisIndex = 0; axisIndex < 3; axisIndex++)
	{
		dstA->pos[axisIndex] = srcA->pos[axisIndex];
		dstMid->pos[axisIndex] = (s16)(((s32)srcA->pos[axisIndex] + (s32)srcB->pos[axisIndex]) >> 1);
	}

	CTR_GteLoadS16TripletV0(&dstMid->pos[0]);
	gte_rtps();

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	CTR_GteStoreSXY(&dstMid->posScreen[0]);
	gte_stsz(&depth);
	DrawLevelOvr1P_StoreProjectedDepthWord(dstMid, depth);
}

static void Ovr226_800a24e8_BuildWaterListSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                           const int *indices)
{
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a24e8_BuildWaterListSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(struct DrawLevelOvr1PScratchVertex *dstA, struct DrawLevelOvr1PScratchVertex *dstMid,
                                                                const struct DrawLevelOvr1PScratchVertex *srcA, const struct DrawLevelOvr1PScratchVertex *srcB)
{
	const u8 *srcAUv = (const u8 *)&srcA->flags;
	const u8 *srcBUv = (const u8 *)&srcB->flags;
	u8 *dstAUv = (u8 *)&dstA->flags;
	u8 *dstMidUv = (u8 *)&dstMid->flags;
	u32 depth;

	for (s32 axisIndex = 0; axisIndex < 3; axisIndex++)
	{
		dstA->pos[axisIndex] = srcA->pos[axisIndex];
		dstMid->pos[axisIndex] = (s16)(((s32)srcA->pos[axisIndex] + (s32)srcB->pos[axisIndex]) >> 1);
	}

	CTR_GteLoadS16TripletV0(&dstMid->pos[0]);
	gte_rtps();

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dstA->color_hi[colorChannel] = srcA->color_hi[colorChannel];
		dstMid->color_hi[colorChannel] = (u8)(((u32)srcA->color_hi[colorChannel] + (u32)srcB->color_hi[colorChannel]) >> 1);
	}

	for (s32 uvByte = 0; uvByte < 2; uvByte++)
	{
		dstAUv[uvByte] = srcAUv[uvByte];
		dstMidUv[uvByte] = (u8)(((u32)srcAUv[uvByte] + (u32)srcBUv[uvByte]) >> 1);
	}

	DrawLevelOvr1P_CopyProjectedScreenDepth(dstA, srcA);
	CTR_GteStoreSXY(&dstMid->posScreen[0]);
	gte_stsz(&depth);
	DrawLevelOvr1P_SetProjectedDepth(dstMid, depth, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
}

static void Ovr226_800a2fe4_BuildWaterRenderedSubdivisionFrame(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                               const int *indices)
{
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]]);
	Ovr226_800a2fe4_BuildWaterRenderedSubdivideMidpoint(&sub[1], &sub[6], &projected[indices[1]], &projected[indices[2]]);
}

static void DrawLevelOvr1P_BuildGridSubdivisionFrame4x4(struct DrawLevelOvr1PScratchVertex *sub, const struct DrawLevelOvr1PScratchVertex *projected,
                                                        const int *indices, int writeClipBytes)
{
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[0], &sub[4], &projected[indices[0]], &projected[indices[1]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[1], &sub[7], &projected[indices[1]], &projected[indices[3]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[2], &sub[5], &projected[indices[2]], &projected[indices[0]], writeClipBytes);
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[3], &sub[8], &projected[indices[3]], &projected[indices[2]], writeClipBytes);
	// NOTE(aalhendi): Retail 4x4 helpers build the center from edge midpoints.
	DrawLevelOvr1P_BuildMidpointFromFirstEndpoint(&sub[4], &sub[6], &sub[4], &sub[8], writeClipBytes);
}

static int Ovr226_800a25d0_WaterListFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth, u32 allowedMask,
                                             u32 *inheritedOtEntry);

static const int *Ovr226_800a22a4_GetWaterListLeafWrapperIndices(DrawLevelOvrRetailLabel handlerLabel)
{
	// NOTE(aalhendi): Retail water-list leaf wrappers 0x800a22a4..0x800a2330
	// are contiguous 0x14-byte labels selecting Face[0..3], then Extra[0..3].
	if ((handlerLabel < DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_FACE0) || (handlerLabel > DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_EXTRA3))
	{
		return NULL;
	}

	u32 offset = handlerLabel - DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_LEAF_FACE0;
	if ((offset % DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_STRIDE) != 0)
	{
		return NULL;
	}

	u32 index = offset / DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_STRIDE;
	if (index < 4)
	{
		return sDrawLevelOvr1PGridFaceIndices[index];
	}

	return sDrawLevelOvr1PGridExtraFaceIndices[index - 4];
}

static int Ovr226_800a22a4_DispatchWaterListHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                           DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	int slot = handlerSlot;
	const int *leafIndices = Ovr226_800a22a4_GetWaterListLeafWrapperIndices(handlerLabel);

	if (leafIndices != NULL)
	{
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, leafIndices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT0_ALIAS_B:
		slot = 0;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT1_ALIAS_B:
		slot = 1;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT2_ALIAS_B:
		slot = 2;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT3_ALIAS_B:
		slot = 3;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT4_ALIAS_B:
		slot = 4;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT7_ALIAS_B:
		slot = 7;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT9_ALIAS_B:
		slot = 9;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT11_ALIAS_B:
		slot = 11;
		break;
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5_ALIAS_B:
		slot = 5;
		break;
	default:
		break;
	}

	// NOTE(aalhendi): Retail 0x800a22a4..0x800a24a4 wrappers are selected by
	// copied setup0 scratch addresses and pass their own t2 direct-mask
	// constants into shared face helper 0x800a25d0.
	switch (slot)
	{
	case 0:
		// 0x800a2344
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 1:
		// 0x800a2384
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 2:
		// 0x800a2404
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[3], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 3:
		// 0x800a23a4
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 4:
		// 0x800a242c
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 7:
		// 0x800a23c4
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 9:
		// 0x800a2454
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	case 11:
		// 0x800a247c
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridExtraFaceIndices[0], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], faceIndex, depth,
		                                       DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], faceIndex, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                       inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], faceIndex, depth,
		                                         DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	default:
		break;
	}

	// 0x800a24a4
	DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[0], 0, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 1);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[1], 1, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 2);
	if (!Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[2], 2, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                       inheritedOtEntry))
	{
		return 0;
	}
	DrawLevelOvr1P_SetGridFaceSlot(projected, 3);
	return Ovr226_800a25d0_WaterListFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridFaceIndices[3], 3, depth, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                         inheritedOtEntry);
}

static int Ovr226_800a27dc_EmitWaterListGT3Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int secondary,
                                               u32 *inheritedOtEntry)
{
	int triIndices[3];

	(void)pb;
	(void)block;
	(void)faceIndex;

	if (secondary)
	{
		// NOTE(aalhendi): Retail label 0x800a27d4 does `s3=s4; s4=s6`
		// before falling through to the fixed-code GT3 writer at 0x800a27dc.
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

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	POLY_GT3 *prim = primMem->cursor;
	POLY_GT3 *nextPrim = prim + 1;
	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, triIndices, 3);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	DrawLevelOvr1P_WriteProjectedGT3(prim, projected, triIndices, 0x36, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 9, inheritedOtEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int Ovr226_800a2850_EmitWaterListGT4Raw(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                               const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, u32 *inheritedOtEntry)
{
	(void)pb;
	(void)block;
	(void)faceIndex;

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	POLY_GT4 *prim = primMem->cursor;
	POLY_GT4 *nextPrim = prim + 1;
	DrawLevelOvr1P_StoreProjectedDirectUvScratch(projected, indices, 4);
	u32 uv0 = DrawLevelOvr1P_Scratch()->uv.uv0.packed;
	u32 uv1 = DrawLevelOvr1P_Scratch()->uv.uv1.packed;
	u32 uv2 = DrawLevelOvr1P_Scratch()->uv.uv2.packed;

	DrawLevelOvr1P_WriteProjectedGT4(prim, projected, indices, 0x3e, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 12, inheritedOtEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int Ovr226_800a27b8_EmitWaterListDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                   const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                   u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	// NOTE(aalhendi): 227/228/229 water-list direct tables use shifted retail
	// labels with the same packet ABI; alias them to the owned native writers.
	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_PRIMARY_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_229:
		return Ovr226_800a27dc_EmitWaterListGT3Raw(pb, primMem, block, projected, indices, faceIndex, 0, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT3_SECOND_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_229:
		return Ovr226_800a27dc_EmitWaterListGT3Raw(pb, primMem, block, projected, indices, faceIndex, 1, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_227:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_DIRECT_GT4_229:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_229:
		return Ovr226_800a2850_EmitWaterListGT4Raw(pb, primMem, block, projected, indices, faceIndex, inheritedOtEntry);
	default:
		return 1;
	}
}

static int Ovr226_800a2660_WaterListNearDispatch(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		// NOTE(aalhendi): Retail 0x800a265c preserves the current t2 mask,
		// and 0x800a2668 jumps directly to the direct table at 0x800a27b8
		// when the recursion frame reaches scratch 0x324.
		DrawLevelOvr1P_Scratch()->directMask = allowedMask;
		return Ovr226_800a27b8_EmitWaterListDirectTail(pb, primMem, block, projected, indices, faceIndex, inheritedOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	// NOTE(aalhendi): Retail 0x800a272c..0x800a27a4 advances by 0xb8,
	// builds five 0x800a24e8 midpoint pairs, then jumps through scratch 0x148.
	Ovr226_800a24e8_BuildWaterListSubdivisionFrame(sub, projected, indices);

	return Ovr226_800a22a4_DispatchWaterListHelperWrappers(pb, primMem, block, sub, faceIndex, depth + 1, handlerLabel, handlerSlot, allowedMask,
	                                                       inheritedOtEntry);
}

static int Ovr226_800a25d0_WaterListFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                             const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth, u32 allowedMask,
                                             u32 *inheritedOtEntry)
{
	// NOTE(aalhendi): Retail 0x800a25d0..0x800a27b8 owns the shared water-list
	// face gate: packed rectangle reject, color-derived direct mask, top-frame
	// OT inheritance, near-mask selection, and recursive child dispatch.
	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, projected, indices))
	{
		return 1;
	}

	u32 directMask = Ovr226_800a262c_SelectAndStoreWaterDirectMask(projected, indices, allowedMask);
	if (directMask == 0)
	{
		return 1;
	}

	u32 *faceOtEntry = Ovr226_800a2690_ResolveWaterListInheritedOtEntry(pb, block, projected, indices, faceIndex, inheritedOtEntry);
	u32 nearMask = DrawLevelOvr1P_GetProjectedWaterNearMask(projected, indices);
	if (nearMask != 0)
	{
		DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_LIST);
		int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);

		return Ovr226_800a2660_WaterListNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, handlerLabel, handlerSlot, directMask,
		                                             faceOtEntry);
	}

	return Ovr226_800a27b8_EmitWaterListDirectTail(pb, primMem, block, projected, indices, faceIndex, faceOtEntry);
}

static void Ovr226_800a1e30_SeedWaterListState(void)
{
	const struct TextureLayout *waterEnvMap = (const struct TextureLayout *)(u32)DrawLevelOvr1P_Scratch()->waterEnvMapPtr32;

	// NOTE(aalhendi): Retail 0x800a1e30 uses the global 1P retry list, not the
	// current render-list field, before walking the water BSP list.
	if (sDrawLevelOvr1P_ListHandlersSeedRenderedCursor)
	{
		DrawLevelOvr1P_SetRenderedListCursor(DrawLevelOvr1P_GetRenderedOverflowBase());
	}
	CTC2(0, 21);
	CTC2(0, 22);
	CTC2(0, 23);
	DrawLevelOvr1P_Scratch()->uv.uv0.packed = DrawLevelOvr1P_ReadPackedWord((const u8 *)waterEnvMap + 0);
	DrawLevelOvr1P_Scratch()->uv.uv1.packed = DrawLevelOvr1P_ReadPackedWord((const u8 *)waterEnvMap + 4);
}

static void Ovr226_800a1e74_SeedWaterVisibilityScratch(const int *visFaceList, const struct QuadBlock *block)
{
	Ovr226_800a0f0c_SeedFullDynamicVisibilityScratch(visFaceList, block);
}

static int Ovr226_800a1eb0_ConsumeWaterVisibilityBit(void)
{
	return Ovr226_800a0f34_ConsumeFullDynamicVisibilityBit();
}

static int Ovr226_800a1ee0_EmitWaterListQuadBlock(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh, struct QuadBlock *block)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	if (DrawLevelOvr1P_ProjectListGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_FACE))
	{
		DrawLevelOvr1P_AppendRenderedQuadBlock(block);
		return 1;
	}

	Ovr226_800a211c_ApplyWaterListColorFades(projected);

	return Ovr226_800a22a4_DispatchWaterListHelperWrappers(pb, primMem, block, projected, 0, 0, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_LIST_WRAPPER_SLOT5, 5,
	                                                       DRAW_LEVEL_OVR1P_DIRECT_QUAD, NULL);
}

static int Ovr226_800a1e30_DrawWaterBspList(struct VisMemBspListNode *slot, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem,
                                            const int *visFaceList)
{
	Ovr226_800a1e30_SeedWaterListState();

	while (slot != NULL)
	{
		struct BSP *bsp = slot->bsp;
		struct QuadBlock *block = bsp->data.leaf.ptrQuadBlockArray;
		s32 quadCount = bsp->data.leaf.numQuads;

		DrawLevelOvr1P_Scratch()->quadCount = quadCount;
		Ovr226_800a1e74_SeedWaterVisibilityScratch(visFaceList, block);

		while (quadCount > 0)
		{
			if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
			{
				return 0;
			}

			if (Ovr226_800a1eb0_ConsumeWaterVisibilityBit())
			{
				if (!Ovr226_800a1ee0_EmitWaterListQuadBlock(pb, primMem, mesh, block))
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

static int Ovr226_800a30f0_WaterRenderedFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 u32 allowedMask, u32 *inheritedOtEntry);

static const int *Ovr226_800a2da0_GetWaterRenderedLeafWrapperIndices(DrawLevelOvrRetailLabel handlerLabel)
{
	DrawLevelOvrRetailLabel baseLabel;

	if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0) && (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0;
	}
	else if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_A) &&
	         (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3_ALIAS_A))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_A;
	}
	else if ((handlerLabel >= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_B) &&
	         (handlerLabel <= DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3_ALIAS_B))
	{
		baseLabel = DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0_ALIAS_B;
	}
	else
	{
		return NULL;
	}

	u32 offset = handlerLabel - baseLabel;
	if ((offset % DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_STRIDE) != 0)
	{
		return NULL;
	}

	u32 index = offset / DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_STRIDE;
	if (index < 4)
	{
		return sDrawLevelOvr1PGridFaceIndices[index];
	}

	return sDrawLevelOvr1PGridExtraFaceIndices[index - 4];
}

static int Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                               const struct DrawLevelOvr1PScratchVertex *projected, int faceIndex, int depth,
                                                               DrawLevelOvrRetailLabel handlerLabel, int handlerSlot, u32 allowedMask, u32 *inheritedOtEntry)
{
	const int *leafIndices = Ovr226_800a2da0_GetWaterRenderedLeafWrapperIndices(handlerLabel);

	(void)handlerSlot;

	// NOTE(aalhendi): Retail 0x800a2da0..0x800a2fe4 wrapper labels either
	// select four projected scratch records and tail-call 0x800a30f0, or call
	// those leaf labels in a fixed sequence before branching to the final leaf.
	// Native uses the C call stack for the retail t9/ra scratch return stack, but
	// preserves the label order, frame+0xb4 writes, and t2 direct-mask constants.
	// 228/229 water-rendered RDATA uses shifted copies of this wrapper table;
	// those labels alias to the same owned helper sequences after target checks.
	if (leafIndices != NULL)
	{
		return Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, leafIndices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT0_ALIAS_B:
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[0], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[1], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT1_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT3_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT7_ALIAS_B:
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[2], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a30f0_WaterRenderedFaceGate(pb, primMem, block, projected, sDrawLevelOvr1PGridMixedFaceIndices[3], faceIndex, depth,
		                                           DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT2_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT4_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_TRI_PRIMARY,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT9_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1,
		                                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT11_ALIAS_B:
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_EXTRA0, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1, -1,
		                                                         DRAW_LEVEL_OVR1P_DIRECT_TRI_SECONDARY, inheritedOtEntry))
		{
			return 0;
		}
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                         DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                         inheritedOtEntry))
		{
			return 0;
		}
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, faceIndex, depth,
		                                                           DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
		                                                           inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5_ALIAS_A:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5_ALIAS_B:
		DrawLevelOvr1P_SetGridFaceSlot(projected, 0);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 0, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE0,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 1);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 1, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE1,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 2);
		if (!Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 2, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE2,
		                                                         -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry))
		{
			return 0;
		}
		DrawLevelOvr1P_SetGridFaceSlot(projected, 3);
		return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(
		    pb, primMem, block, projected, 3, depth, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_LEAF_FACE3, -1, DRAW_LEVEL_OVR1P_DIRECT_QUAD, inheritedOtEntry);
	default:
		return 1;
	}
}

static u32 *Ovr226_800a31f0_ResolveWaterRenderedInheritedOtEntry(struct PushBuffer *pb, const struct QuadBlock *block,
                                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex,
                                                                 u32 *inheritedOtEntry)
{
	if (inheritedOtEntry != NULL)
	{
		return inheritedOtEntry;
	}

	// NOTE(aalhendi): Retail 0x800a31f0..0x800a3238 computes GP only on the
	// top water-rendered scratch frame. Recursive children inherit the pointer.
	if (projected != DrawLevelOvr1P_GetScratchVertices())
	{
		return NULL;
	}

	u32 selectedDepth = DrawLevelOvr1P_GetWaterTopFrameOtDepth(projected, indices);
	u32 slotWord = DrawLevelOvr1P_GetProjectedOtSlotWord(projected, faceIndex);
	s8 drawOrder = DrawLevelOvr1P_ReadRetailQuadBlockByte(block, 0x18 + (slotWord >> 2));
	s32 otIndex = (s32)(selectedDepth >> 6) + drawOrder;

	return &pb->ptrOT[otIndex];
}

static int Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int secondary,
                                                         u32 *inheritedOtEntry)
{
	int triIndices[3];

	(void)block;

	if (secondary)
	{
		// NOTE(aalhendi): Retail label 0x800a3334 does `s3=s4; s4=s6`
		// before falling through to the water-rendered GT3 terminal at 0x800a333c.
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

	if (inheritedOtEntry == NULL)
	{
		return 1;
	}

	if (DrawLevelOvr1P_AreProjectedVerticesHalfNearSigned(projected, triIndices, 3))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNearSigned(projected, triIndices, 3))
	{
		return Ovr226_800a34d4_WriteWaterRenderedClippedRecordAtOtEntry(pb, projected, triIndices, 3, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedTriRawCodeAtOtEntry(pb, primMem, block, projected, triIndices, NULL, inheritedOtEntry, 0x36);
}

static int Ovr226_800a33e0_EmitWaterRenderedGT4RawOrClip(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 *inheritedOtEntry)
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
		return Ovr226_800a34d4_WriteWaterRenderedClippedRecordAtOtEntry(pb, projected, indices, 4, inheritedOtEntry);
	}

	return DrawLevelOvr1P_EmitPreparedProjectedQuadRawCodeAtOtEntry(pb, primMem, block, projected, indices, NULL, inheritedOtEntry, 0x3e);
}

static int Ovr226_800a3318_DispatchWaterRenderedDirectTail(struct PushBuffer *pb, struct PrimMem *primMem, const struct QuadBlock *block,
                                                           const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, u32 *inheritedOtEntry)
{
	u32 directMask = DrawLevelOvr1P_Scratch()->directMask;
	DrawLevelOvrRetailLabel handlerLabel = DrawLevelOvr1P_GetDirectHandlerAddress(directMask);

	// NOTE(aalhendi): 228/229 water-rendered direct tables use shifted retail
	// labels with the same raw/clip packet ABI; alias them to the owned writers.
	switch (handlerLabel)
	{
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_PRIMARY_229:
		return Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(pb, primMem, block, projected, indices, 0, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT3_SECOND_229:
		return Ovr226_800a333c_EmitWaterRenderedGT3RawOrClip(pb, primMem, block, projected, indices, 1, inheritedOtEntry);
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_226:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_228:
	case DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_DIRECT_GT4_229:
		return Ovr226_800a33e0_EmitWaterRenderedGT4RawOrClip(pb, primMem, block, projected, indices, inheritedOtEntry);
	default:
		return 1;
	}
}

static int Ovr226_800a31bc_WaterRenderedNearDispatch(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                     const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                     u32 allowedMask, u32 *inheritedOtEntry)
{
	DrawLevelOvr1P_Scratch()->directMask = allowedMask;

	if (DrawLevelOvr1P_IsDeepestSubdivisionFrame(projected))
	{
		return Ovr226_800a3318_DispatchWaterRenderedDirectTail(pb, primMem, block, projected, indices, inheritedOtEntry);
	}

	u32 *faceOtEntry = Ovr226_800a31f0_ResolveWaterRenderedInheritedOtEntry(pb, block, projected, indices, faceIndex, inheritedOtEntry);
	u32 nearMask = DrawLevelOvr1P_GetProjectedWaterNearMask(projected, indices);
	if (nearMask == 0)
	{
		return Ovr226_800a3318_DispatchWaterRenderedDirectTail(pb, primMem, block, projected, indices, faceOtEntry);
	}

	struct DrawLevelOvr1PScratchVertex *sub = DrawLevelOvr1P_GetSubdivisionFrame(depth);
	// NOTE(aalhendi): Retail 0x800a31c0 builds the water 3x3 subdivision
	// frame before jumping through the copied recursive-handler table.
	Ovr226_800a2fe4_BuildWaterRenderedSubdivisionFrame(sub, projected, indices);

	DrawLevelOvrRetailLabel handlerAddress = DrawLevelOvr1P_GetNearSubdivisionHandlerAddress(nearMask, DRAW_LEVEL_OVR1P_CLIP_BYTES_RENDERED);
	int handlerSlot = DrawLevelOvr1P_GetNearSubdivisionTableSlot(nearMask);
	return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, sub, faceIndex, depth + 1, handlerAddress, handlerSlot, allowedMask,
	                                                           faceOtEntry);
}

static int Ovr226_800a30f0_WaterRenderedFaceGate(struct PushBuffer *pb, struct PrimMem *primMem, struct QuadBlock *block,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int faceIndex, int depth,
                                                 u32 allowedMask, u32 *inheritedOtEntry)
{
	if (DrawLevelOvr1P_AreProjectedVerticesHalfNear(projected, indices, 4))
	{
		return 1;
	}

	if (DrawLevelOvr1P_HasProjectedVertexNear(projected, indices, 4))
	{
		return Ovr226_800a31bc_WaterRenderedNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, allowedMask, inheritedOtEntry);
	}

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, projected, indices))
	{
		return 1;
	}

	u32 directMask = Ovr226_800a262c_SelectAndStoreWaterDirectMask(projected, indices, allowedMask);
	if (directMask == 0)
	{
		return 1;
	}

	return Ovr226_800a31bc_WaterRenderedNearDispatch(pb, primMem, block, projected, indices, faceIndex, depth, directMask, inheritedOtEntry);
}

static int DrawLevelOvr1P_DrawRenderedWaterQuadBlockWithDefaultHandler(struct PushBuffer *pb, struct PrimMem *primMem, struct mesh_info *mesh,
                                                                       struct QuadBlock *block, DrawLevelOvrRetailLabel defaultHandlerAddress)
{
	struct LevVertex *vertices = mesh->ptrVertexArray;
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetScratchVertices();

	DrawLevelOvr1P_ProjectRenderedGrid(vertices, block, projected, DRAW_LEVEL_OVR1P_PROJECTED_SOURCE_WATER_COLOR_LO_FLAGS, DRAW_LEVEL_OVR1P_GRID_SLOT_NONE);
	Ovr226_800a2c4c_ApplyWaterRenderedColorFades(projected);

	// NOTE(aalhendi): Retail water-rendered helper dispatch enters the current
	// overlay's default wrapper with no inherited GP/OT pointer.
	return Ovr226_800a2da0_DispatchWaterRenderedHelperWrappers(pb, primMem, block, projected, 0, 0, defaultHandlerAddress, 5, DRAW_LEVEL_OVR1P_DIRECT_QUAD,
	                                                           NULL);
}

static int Ovr226_800a2904_DrawWaterRenderedListWithDefaultHandler(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh,
                                                                   struct PrimMem *primMem, DrawLevelOvrRetailLabel defaultHandlerAddress)
{
	if (renderedList == NULL)
	{
		return 1;
	}

	while (1)
	{
		struct QuadBlock *block = *renderedList;

		if (!DrawLevelOvr1P_HasBucketPrimReserve(primMem, DRAW_LEVEL_OVR1P_BUCKET_RESERVE_DEFAULT))
		{
			return 0;
		}

		if (block == NULL)
		{
			*CTR_SCRATCHPAD_PTR(u32, DRAW_LEVEL_OVR1P_WATER_RENDERED_SENTINEL_OFFSET) = 0;
			return 1;
		}

		if (!DrawLevelOvr1P_DrawRenderedWaterQuadBlockWithDefaultHandler(pb, primMem, mesh, block, defaultHandlerAddress))
		{
			return 0;
		}

		renderedList++;
	}
}

static int Ovr226_800a2904_DrawWaterRenderedList(struct QuadBlock **renderedList, struct PushBuffer *pb, struct mesh_info *mesh, struct PrimMem *primMem)
{
	return Ovr226_800a2904_DrawWaterRenderedListWithDefaultHandler(renderedList, pb, mesh, primMem, DRAW_LEVEL_OVR_RETAIL_LABEL_WATER_RENDERED_WRAPPER_SLOT5);
}
