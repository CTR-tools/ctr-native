static u32 DrawLevelOvr1P_GetPreparedProjectedMaxDepthCount(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	u32 maxDepth = projected[indices[0]].depth;

	for (s32 vertexIndex = 1; vertexIndex < count; vertexIndex++)
	{
		if (maxDepth < projected[indices[vertexIndex]].depth)
		{
			maxDepth = projected[indices[vertexIndex]].depth;
		}
	}

	return maxDepth;
}

static int DrawLevelOvr1P_SourceInsideClipRecordWindow(const struct DrawLevelOvr1PScratchVertex *src)
{
	const s16 *center = CTR_VECTOR_DATA(&(DrawLevelOvr1P_Scratch()->projectedCenter));
	s32 x = (s32)src->pos[0] - center[0];
	s32 y = (s32)src->pos[1] - center[1];
	s32 z = (s32)src->pos[2] - center[2];

	if (x < 0)
	{
		x = -x;
	}

	if (y < 0)
	{
		y = -y;
	}

	if (z < 0)
	{
		z = -z;
	}

	// NOTE(aalhendi): Retail 0x800a4f38/0x800a3640 use the sign bit of these
	// extent checks ANDed together; negative means the source point is inside.
	u32 insideBits = (u32)(x - 0x100) & (u32)(y - 0x180) & (u32)(z - 0x100);
	return (s32)insideBits < 0;
}

static int DrawLevelOvr1P_ShouldWriteRenderedClippedRecord(const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count)
{
	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		if (DrawLevelOvr1P_SourceInsideClipRecordWindow(&projected[indices[vertexIndex]]))
		{
			return 1;
		}
	}

	return 0;
}

static void DrawLevelOvr1P_CopyClipRecordVertex(struct DrawLevelOvr1PClipRecordVertex *dst, const struct DrawLevelOvr1PScratchVertex *src)
{
	CTR_COPY_VEC3(dst->pos, src->pos);
	dst->flags = src->flags;
	DrawLevelOvr1P_CopyColorWord(dst->color_hi, src->color_hi);

	// NOTE(aalhendi): Retail 0x800a4f78/0x800a3680 OR scratch byte 0x13 into
	// the record color/code word; the 0x800aa790 consumer uses it for near masks.
	dst->color_hi[3] |= src->clipHalfNear;
}

static void DrawLevelOvr1P_StoreRenderedClipRecordHeader(u32 tableWord)
{
	// NOTE(aalhendi): Retail rendered helpers 0x800a84dc/0x800aa0fc store
	// clipped-record polarity at scratch 0x80 before helper-local dispatch.
	DrawLevelOvr1P_Scratch()->clipRecordHeader = (DrawLevelOvr1P_GetActiveDrawOrderLow() & 0x80000000u) | ((tableWord & 0x80000000u) >> 1);
}

static u32 DrawLevelOvr1P_GetRenderedClipRecordHeader(const struct QuadBlock *block, int count)
{
	u32 header = DrawLevelOvr1P_Scratch()->clipRecordHeader;

	(void)block;

	// NOTE(aalhendi): Retail 0x800a4dcc/0x800a4e70 ORs the GT4 count bit into
	// the stored scratch 0x80 polarity word when writing clipped records.
	if (count == 4)
	{
		header |= 1;
	}

	return header;
}

static int DrawLevelOvr1P_WriteRenderedClippedRecordAtOt(struct PushBuffer *pb, const struct QuadBlock *block,
                                                         const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, int faceIndex,
                                                         const struct TextureLayout *texture, int otIndexOverride)
{
	struct DrawLevelOvr1PClipRecord *record;
	u8 *cursor = DrawLevelOvr1P_GetClipRecordCursor();
	u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);
	u32 maxDepth;
	int otIndex;

	(void)texture;

	if (!DrawLevelOvr1P_ShouldWriteRenderedClippedRecord(projected, indices, count))
	{
		return 1;
	}

	if (!DrawLevelOvr1P_HasClipRecordSpace(recordSize))
	{
		return 1;
	}

	maxDepth = DrawLevelOvr1P_GetPreparedProjectedMaxDepthCount(projected, indices, count);
	otIndex = DrawLevelOvr1P_ResolveProjectedOtIndex(block, projected, maxDepth, faceIndex, otIndexOverride);

	record = (struct DrawLevelOvr1PClipRecord *)cursor;
	record->header = DrawLevelOvr1P_GetRenderedClipRecordHeader(block, count);
	record->otEntry = (u32)(u32)&pb->ptrOT[otIndex];
	// NOTE(aalhendi): Retail terminal near writers 0x800a89dc/0x800aa5fc
	// store the freshly selected scratch UV metadata, not the caller texture.
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
}

static int DrawLevelOvr1P_WriteWaterRenderedClippedRecordAtOt(struct PushBuffer *pb, const struct QuadBlock *block,
                                                              const struct DrawLevelOvr1PScratchVertex *projected, const int *indices, int count, int faceIndex,
                                                              int otIndexOverride)
{
	struct DrawLevelOvr1PClipRecord *record;
	u8 *cursor = DrawLevelOvr1P_GetClipRecordCursor();
	u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);
	u32 maxDepth;
	int otIndex;

	if (!DrawLevelOvr1P_ShouldWriteRenderedClippedRecord(projected, indices, count))
	{
		return 1;
	}

	if (!DrawLevelOvr1P_HasClipRecordSpace(recordSize))
	{
		return 1;
	}

	maxDepth = DrawLevelOvr1P_GetPreparedProjectedMaxDepthCount(projected, indices, count);
	otIndex = DrawLevelOvr1P_ResolveProjectedOtIndex(block, projected, maxDepth, faceIndex, otIndexOverride);

	record = (struct DrawLevelOvr1PClipRecord *)cursor;
	// NOTE(aalhendi): Retail water direct helpers 0x800a34d4/0x800a3578 set
	// bit 31 on clipped-record headers so the consumer keeps the NCLIP result.
	record->header = count == 4 ? 0x80000001u : 0x80000000u;
	record->otEntry = (u32)(u32)&pb->ptrOT[otIndex];
	record->tpage = DrawLevelOvr1P_Scratch()->uv.uv1.halves.high;
	record->clut = DrawLevelOvr1P_Scratch()->uv.uv0.halves.high;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		DrawLevelOvr1P_CopyClipRecordVertex(&record->vertex[vertexIndex], &projected[indices[vertexIndex]]);
	}

	DrawLevelOvr1P_SetClipRecordCursor(cursor + recordSize);
	return 1;
}

static int Ovr226_800a34d4_WriteWaterRenderedClippedRecordAtOtEntry(struct PushBuffer *pb, const struct DrawLevelOvr1PScratchVertex *projected,
                                                                    const int *indices, int count, u32 *otEntry)
{
	struct DrawLevelOvr1PClipRecord *record;
	u8 *cursor = DrawLevelOvr1P_GetClipRecordCursor();
	u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);

	(void)pb;

	if (!DrawLevelOvr1P_ShouldWriteRenderedClippedRecord(projected, indices, count))
	{
		return 1;
	}

	record = (struct DrawLevelOvr1PClipRecord *)cursor;
	// NOTE(aalhendi): Retail water-rendered clipped-record writers
	// 0x800a34d4/0x800a3578 store the inherited GP/OT pointer directly.
	record->header = count == 4 ? 0x80000001u : 0x80000000u;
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

static int DrawLevelOvr1P_ShouldEmitClipRecordNclip(s32 nclip, const struct DrawLevelOvr1PClipRecord *record)
{
	s32 header = (s32)record->header;

	if (nclip == 0)
	{
		return 0;
	}

	if (header < 0)
	{
		return 1;
	}

	return (s32)((u32)nclip ^ ((u32)header << 1)) > 0;
}

static u32 DrawLevelOvr1P_GetClipRecordColorCode(const struct DrawLevelOvr1PScratchVertex *projected, u32 code)
{
	return (DrawLevelOvr1P_ReadPackedWord(projected->color_hi) & 0x00ffffff) | (code << 24);
}

static u32 DrawLevelOvr1P_GetClipRecordSignedUvWord(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return (u32)(s32)(s16)projected->flags;
}

static void DrawLevelOvr1P_SetClipRecordPageScratch(const struct DrawLevelOvr1PClipRecord *record)
{
	DrawLevelOvr1P_Scratch()->uv.uv1.halves.high = record->tpage;
	DrawLevelOvr1P_Scratch()->uv.uv0.halves.high = record->clut;
}

static struct DrawLevelOvr1PScratchVertex *DrawLevelOvr1P_GetClipRecordWorkspace(void)
{
	return CTR_SCRATCHPAD_PTR(struct DrawLevelOvr1PScratchVertex, DRAW_LEVEL_OVR1P_PROJECTED_FRAME0_OFFSET);
}

static u32 DrawLevelOvr1P_StoreClipRecordUvScratch(const struct DrawLevelOvr1PScratchVertex *projected, enum DrawLevelOvr1PUvScratchSlot slot)
{
	struct DrawLevelOvr1PUvScratch *scratch = &DrawLevelOvr1P_Scratch()->uv;

	switch (slot)
	{
	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0:
		scratch->uv0.halves.low = (s16)projected->flags;
		return scratch->uv0.packed;

	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1:
		scratch->uv1.halves.low = (s16)projected->flags;
		return scratch->uv1.packed;

	case DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2:
	default:
		scratch->uv2.halves.low = (s16)projected->flags;
		return scratch->uv2.packed;
	}
}

static void DrawLevelOvr1P_WriteClipRecordGT3(POLY_GT3 *poly, const struct DrawLevelOvr1PScratchVertex *emit, u32 code, u32 uv0, u32 uv1, u32 uv2)
{
	CtrGpu_WriteColorCode(&poly->r0, DrawLevelOvr1P_GetClipRecordColorCode(&emit[0], code));
	CtrGpu_WritePackedXY(&poly->x0, DrawLevelOvr1P_PackProjectedSxy(&emit[0]));
	CtrGpu_WritePackedUVWord(&poly->u0, uv0);
	CtrGpu_WriteColorCode(&poly->r1, DrawLevelOvr1P_GetClipRecordColorCode(&emit[1], 0));
	CtrGpu_WritePackedXY(&poly->x1, DrawLevelOvr1P_PackProjectedSxy(&emit[1]));
	CtrGpu_WritePackedUVWord(&poly->u1, uv1);
	CtrGpu_WriteColorCode(&poly->r2, DrawLevelOvr1P_GetClipRecordColorCode(&emit[2], 0));
	CtrGpu_WritePackedXY(&poly->x2, DrawLevelOvr1P_PackProjectedSxy(&emit[2]));
	CtrGpu_WritePackedUVWord(&poly->u2, uv2);
}

static void DrawLevelOvr1P_WriteClipRecordGT4(POLY_GT4 *poly, const struct DrawLevelOvr1PScratchVertex *emit, u32 code, u32 uv0, u32 uv1, u32 uv2)
{
	DrawLevelOvr1P_WriteClipRecordGT3((POLY_GT3 *)poly, emit, code, uv0, uv1, uv2);
	CtrGpu_WriteColorCode(&poly->r3, DrawLevelOvr1P_GetClipRecordColorCode(&emit[3], 0));
	CtrGpu_WritePackedXY(&poly->x3, DrawLevelOvr1P_PackProjectedSxy(&emit[3]));
	CtrGpu_WritePackedUVWord(&poly->u3, DrawLevelOvr1P_GetClipRecordSignedUvWord(&emit[3]));
}

static void DrawLevelOvr1P_SetClipRecordSourceDelta(struct DrawLevelOvr1PScratchVertex *projected, s16 delta)
{
	DrawLevelOvr1P_WritePackedHalf(&projected->clipNear, (u16)delta);
}

static s16 DrawLevelOvr1P_GetClipRecordSourceDelta(const struct DrawLevelOvr1PScratchVertex *projected)
{
	return (s16)DrawLevelOvr1P_ReadPackedHalf(&projected->clipNear);
}

static void DrawLevelOvr1P_GetClipRecordSourceVector(const struct DrawLevelOvr1PScratchVertex *projected, SVECTOR *source)
{
	if (DrawLevelOvr1P_GetClipRecordSourceDelta(projected) < 0)
	{
		source->vx = projected->posScreen[0];
		source->vy = projected->posScreen[1];
		source->vz = (s16)projected->depth;
	}
	else
	{
		source->vx = projected->pos[0];
		source->vy = projected->pos[1];
		source->vz = projected->pos[2];
	}

	source->pad = 0;
}

static s32 DrawLevelOvr1P_ProjectClipRecordEmitVertices(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *projected,
                                                        const int *indices, int count)
{
	SVECTOR source[4];
	s32 nclip;

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		dst[vertexIndex] = projected[indices[vertexIndex]];
		DrawLevelOvr1P_GetClipRecordSourceVector(&projected[indices[vertexIndex]], &source[vertexIndex]);
	}

	CTR_GteLoadSV3(&source[0], &source[1], &source[2]);
	gte_rtpt();
	CTR_GteStoreSXY3(&dst[0].posScreen[0], &dst[1].posScreen[0], &dst[2].posScreen[0]);
	gte_nclip();
	gte_stopz(&nclip);

	if (count == 4)
	{
		CTR_GteLoadSV0(&source[3]);
		gte_rtps();
		CTR_GteStoreSXY(&dst[3].posScreen[0]);
	}

	return nclip;
}

static void DrawLevelOvr1P_ProjectClipRecordEmitVertex(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *projected)
{
	SVECTOR source;

	*dst = *projected;
	DrawLevelOvr1P_GetClipRecordSourceVector(projected, &source);

	CTR_GteLoadSV0(&source);
	gte_rtps();
	CTR_GteStoreSXY(&dst->posScreen[0]);
}

static int Ovr226_800aac00_EmitClipRecordGT3(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record);

static int Ovr226_800aad44_EmitClipRecordGT4(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex emit[4];
	int emitIndices[4] = {0, 1, 2, 3};
	int fallbackIndices[3] = {indices[1], indices[3], indices[2]};

	// NOTE(aalhendi): Retail 0x800aad44 projects the fourth vertex only after
	// the first triangle survives the NCLIP/header fold.
	s32 nclip = DrawLevelOvr1P_ProjectClipRecordEmitVertices(emit, projected, indices, 3);

	// NOTE(aalhendi): Retail GT4 helper 0x800aad44 falls back to the GT3 helper
	// with vertices 1/3/2 when the first triangle fails its NCLIP fold.
	if (!DrawLevelOvr1P_ShouldEmitClipRecordNclip(nclip, record))
	{
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, projected, fallbackIndices, record);
	}

	DrawLevelOvr1P_ProjectClipRecordEmitVertex(&emit[3], &projected[indices[3]]);

	if (DrawLevelOvr1P_IsProjectedFaceOffscreen(pb, emit, emitIndices))
	{
		return 1;
	}

	// NOTE(aalhendi): Retail relies on the 0x800aa848 per-record 0xd68 prim reserve.
	POLY_GT4 *prim = primMem->cursor;
	POLY_GT4 *nextPrim = prim + 1;
	u32 uv0 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[0], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0);
	u32 uv1 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[1], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1);
	u32 uv2 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[2], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2);
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x3e, 0x3c);

	DrawLevelOvr1P_WriteClipRecordGT4(prim, emit, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 12, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static int Ovr226_800aac00_EmitClipRecordGT3(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *projected,
                                             const int *indices, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex emit[3];
	int emitIndices[3] = {0, 1, 2};

	s32 nclip = DrawLevelOvr1P_ProjectClipRecordEmitVertices(emit, projected, indices, 3);

	if (!DrawLevelOvr1P_ShouldEmitClipRecordNclip(nclip, record))
	{
		return 1;
	}

	if (DrawLevelOvr1P_IsProjectedTriOffscreen(pb, emit, emitIndices))
	{
		return 1;
	}

	// NOTE(aalhendi): Retail relies on the 0x800aa848 per-record 0xd68 prim reserve.
	POLY_GT3 *prim = primMem->cursor;
	POLY_GT3 *nextPrim = prim + 1;
	u32 uv0 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[0], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_0);
	u32 uv1 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[1], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_1);
	u32 uv2 = DrawLevelOvr1P_StoreClipRecordUvScratch(&emit[2], DRAW_LEVEL_OVR1P_UV_SCRATCH_SLOT_2);
	u32 code = DrawLevelOvr1P_SelectRawPrimitiveCode(uv1, 0x36, 0x34);

	DrawLevelOvr1P_WriteClipRecordGT3(prim, emit, code, uv0, uv1, uv2);
	DrawLevelOvr1P_AddRawPrimToOt(primMem, prim, 9, otEntry);
	primMem->cursor = nextPrim;
	return 1;
}

static void DrawLevelOvr1P_StoreCurrentIrVector(s16 *out)
{
	// NOTE(aalhendi): Native reads PsyCross-backed GTE IR registers directly.
	out[0] = (s16)MFC2_S(9);
	out[1] = (s16)MFC2_S(10);
	out[2] = (s16)MFC2_S(11);
}

static void Ovr226_800aaad0_PrepareClipRecordDepthScratch(struct DrawLevelOvr1PScratchVertex *projected, s32 threshold)
{
	// NOTE(aalhendi): Retail 0x800aaad0..0x800aab00 doubles the transformed
	// IR vector with MIPS `sll 1` wrap semantics and stores sourceZ-threshold.
	projected->posScreen[0] = DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[0]);
	projected->posScreen[1] = DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[1]);
	projected->depth = (u16)DrawLevelOvr1P_ShiftLeft1S16Wrap(projected->pos[2]);
	DrawLevelOvr1P_SetClipRecordSourceDelta(projected, (s16)((s32)projected->pos[2] - threshold));
}

static void Ovr226_800aa858_ProjectClipRecordRawVertex(struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecordVertex *src)
{
	s16 ir[3];

	CTR_COPY_VEC3(projected->pos, src->pos);
	projected->flags = src->flags;
	DrawLevelOvr1P_CopyColorWord(projected->color_hi, src->color_hi);

	CTR_GteLoadS16TripletV0(&projected->pos[0]);
	// NOTE(aalhendi): Retail 0x800aa86c/0x800aa8b0/0x800aa8e8/0x800aaee4
	// uses LLV0BK for this source-vector transform.
	gte_llv0bk_b();
	DrawLevelOvr1P_StoreCurrentIrVector(ir);

	projected->pos[0] = ir[0];
	projected->pos[1] = ir[1];
	projected->pos[2] = ir[2];
}

static void DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	s32 threshold = DrawLevelOvr1P_GetDepthClipThreshold();

	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		Ovr226_800aaad0_PrepareClipRecordDepthScratch(&projected[vertexIndex], threshold);
	}
}

static u32 DrawLevelOvr1P_GetClipRecordProjectedNearMask(const struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	static const u32 bits[4] = {0x4, 0x8, 0x10, 0x20};
	u32 mask = 0;

	for (s32 bitIndex = 0; bitIndex < count; bitIndex++)
	{
		if (DrawLevelOvr1P_IsClipByteSet(projected[bitIndex].color_hi[3]))
		{
			mask |= bits[bitIndex];
		}
	}

	return mask;
}

static void DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(struct DrawLevelOvr1PScratchVertex *projected, int count)
{
	for (s32 vertexIndex = 0; vertexIndex < count; vertexIndex++)
	{
		projected[vertexIndex].color_hi[3] = 0;
	}
}

static void Ovr226_800aab00_InterpolateClipRecordVertex(struct DrawLevelOvr1PScratchVertex *dst, const struct DrawLevelOvr1PScratchVertex *inside,
                                                        const struct DrawLevelOvr1PScratchVertex *outside)
{
	const u8 *insideUv = (const u8 *)&inside->flags;
	const u8 *outsideUv = (const u8 *)&outside->flags;
	u8 *dstUv = (u8 *)&dst->flags;
	s32 threshold = DrawLevelOvr1P_GetDepthClipThreshold();
	s32 denom = (s16)outside->depth - (s16)inside->depth;
	s32 factor = DrawLevelOvr1P_ShiftLeft16Wrap(threshold - (s32)(s16)inside->depth) / denom;

	// NOTE(aalhendi): Retail 0x800aab00..0x800aac00 writes only offsets
	// 0x00, 0x02, and bytes 0x06..0x0a. Offset 0x04 and source delta 0x12
	// are preseeded by 0x800aa7f8.
	dst->pos[0] = DrawLevelOvr1P_LerpS16_16(inside->posScreen[0], outside->posScreen[0], factor);
	dst->pos[1] = DrawLevelOvr1P_LerpS16_16(inside->posScreen[1], outside->posScreen[1], factor);
	dstUv[0] = DrawLevelOvr1P_LerpU8_16(insideUv[0], outsideUv[0], factor);
	dstUv[1] = DrawLevelOvr1P_LerpU8_16(insideUv[1], outsideUv[1], factor);

	for (s32 colorChannel = 0; colorChannel < 3; colorChannel++)
	{
		dst->color_hi[colorChannel] = DrawLevelOvr1P_LerpU8_16(inside->color_hi[colorChannel], outside->color_hi[colorChannel], factor);
	}
}

static u32 DrawLevelOvr1P_GetClipRecordJumpAddress(int count, u32 nearMask)
{
	u32 tableOffset = count == 4 ? DRAW_LEVEL_OVR1P_GT4_CLIP_RECORD_JUMP_TABLE_OFFSET : DRAW_LEVEL_OVR1P_GT3_CLIP_RECORD_JUMP_TABLE_OFFSET;

	return *CTR_SCRATCHPAD_PTR(u32, tableOffset + (int)nearMask);
}

static int Ovr226_800aa96c_DispatchGT3ClipRecordLabel(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, struct DrawLevelOvr1PScratchVertex *work,
                                                      const struct DrawLevelOvr1PClipRecord *record, u32 handlerAddress)
{
	int indices[4];

	// NOTE(aalhendi): Retail 0x800aa96c..0x800aaad0 jump labels branch back to
	// 0x800aa848 after advancing the clipped-record cursor by 0x30.
	//  Work records live at retail scratch 0x1b4/0x1c8/0x1dc/0x204/0x218.
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_NONE:
	{
		int tri[3] = {0, 1, 2};
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, tri, record);
	}
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		indices[0] = 1;
		indices[1] = 2;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		indices[0] = 2;
		indices[1] = 0;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		indices[0] = 2;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		indices[0] = 0;
		indices[1] = 1;
		indices[2] = 4;
		indices[3] = 5;
		return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V0_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		indices[0] = 1;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		indices[0] = 0;
		indices[1] = 5;
		indices[2] = 4;
		return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
	case OVR226_RETAIL_LABEL_GT3_CLIP_NEAR_ALL:
		return 1;
	default:
		return 1;
	}
}

static int DrawLevelOvr1P_EmitClipRecordGT3Table(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *work = DrawLevelOvr1P_GetClipRecordWorkspace();

	if (work != projected)
	{
		work[0] = projected[0];
		work[1] = projected[1];
		work[2] = projected[2];
	}

	// NOTE(aalhendi): Retail 0x800aa934..0x800aa968 reads the projected
	// scratch near bytes to select the GT3 table, then clears those bytes.
	u32 nearMask = DrawLevelOvr1P_GetClipRecordProjectedNearMask(work, 3);
	DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(work, 3);
	u32 handlerAddress = DrawLevelOvr1P_GetClipRecordJumpAddress(3, nearMask);

	return Ovr226_800aa96c_DispatchGT3ClipRecordLabel(pb, primMem, otEntry, work, record, handlerAddress);
}

static int DrawLevelOvr1P_EmitClipRecordTableTri(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *work,
                                                 const struct DrawLevelOvr1PClipRecord *record, int a, int b, int c)
{
	int indices[3] = {a, b, c};

	return Ovr226_800aac00_EmitClipRecordGT3(pb, primMem, otEntry, work, indices, record);
}

static int DrawLevelOvr1P_EmitClipRecordTableQuad(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, const struct DrawLevelOvr1PScratchVertex *work,
                                                  const struct DrawLevelOvr1PClipRecord *record, int a, int b, int c, int d)
{
	int indices[4] = {a, b, c, d};

	return Ovr226_800aad44_EmitClipRecordGT4(pb, primMem, otEntry, work, indices, record);
}

static int Ovr226_800aaf70_DispatchGT4ClipRecordLabel(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry, struct DrawLevelOvr1PScratchVertex *work,
                                                      const struct DrawLevelOvr1PClipRecord *record, u32 handlerAddress)
{
	// NOTE(aalhendi): Retail 0x800aaf70..0x800ab3d4 jump labels branch back to
	// 0x800aa848 after advancing the clipped-record cursor by 0x3c.
	//  Work records live at retail scratch 0x1b4..0x22c.
	switch (handlerAddress)
	{
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_NONE:
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 2, 3);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 2, 1))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 3, 2, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 0, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 3, 2, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 2, 6, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[3], &work[2]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 3, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[3], &work[2]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 1, 5, 4))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 3, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 5, 4))
		{
			return 0;
		}
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[3], &work[1]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1_V2:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[3], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[3], &work[2]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 3, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[3]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 1, 2))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 1, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[0]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5))
		{
			return 0;
		}
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[3]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 1, 2, 4, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[0], &work[1]);
		if (!DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 2, 5, 4))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 2, 0, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V1_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[2], &work[3]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[2], &work[1]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[2], &work[0]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 4, 2, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[1], &work[3]);
		if (!DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 0, 1, 4, 5))
		{
			return 0;
		}
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 1, 6, 5);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V0_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[1], &work[0]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[1], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[6], &work[1], &work[3]);
		return DrawLevelOvr1P_EmitClipRecordTableQuad(pb, primMem, otEntry, work, record, 4, 1, 5, 6);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_V1_V2_V3:
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[4], &work[0], &work[2]);
		Ovr226_800aab00_InterpolateClipRecordVertex(&work[5], &work[0], &work[1]);
		return DrawLevelOvr1P_EmitClipRecordTableTri(pb, primMem, otEntry, work, record, 0, 5, 4);
	case OVR226_RETAIL_LABEL_GT4_CLIP_NEAR_ALL:
		return Ovr226_800ab3d4_EmptyGT4ClipRecordLabel();
	default:
		return 1;
	}
}

static int DrawLevelOvr1P_EmitClipRecordGT4Table(struct PushBuffer *pb, struct PrimMem *primMem, u32 *otEntry,
                                                 const struct DrawLevelOvr1PScratchVertex *projected, const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *work = DrawLevelOvr1P_GetClipRecordWorkspace();

	if (work != projected)
	{
		work[0] = projected[0];
		work[1] = projected[1];
		work[2] = projected[2];
		work[3] = projected[3];
	}

	// NOTE(aalhendi): Retail 0x800aaf28..0x800aaf6c mirrors the GT3 path for
	// GT4 records, including the table-select clear of the source near bytes.
	u32 nearMask = DrawLevelOvr1P_GetClipRecordProjectedNearMask(work, 4);
	DrawLevelOvr1P_ClearClipRecordProjectedNearBytes(work, 4);
	u32 handlerAddress = DrawLevelOvr1P_GetClipRecordJumpAddress(4, nearMask);

	return Ovr226_800aaf70_DispatchGT4ClipRecordLabel(pb, primMem, otEntry, work, record, handlerAddress);
}

static int Ovr226_800aaed4_ProjectFourthClipRecordAndDispatchGT4(struct PushBuffer *pb, struct PrimMem *primMem, struct DrawLevelOvr1PScratchVertex *projected,
                                                                 const struct DrawLevelOvr1PClipRecord *record)
{
	u32 *otEntry = (u32 *)(u32)record->otEntry;

	Ovr226_800aa858_ProjectClipRecordRawVertex(&projected[3], &record->vertex[3]);
	DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(projected, 4);

	// NOTE(aalhendi): Retail 0x800aaf28..0x800aaf6c dispatches through scratch
	// 0x260; native keeps the handler bodies as C cases keyed by the copied
	// retail addresses.
	return DrawLevelOvr1P_EmitClipRecordGT4Table(pb, primMem, otEntry, projected, record);
}

static int DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(const struct PrimMem *primMem);

static int Ovr226_800aa848_ProjectFirstThreeClipRecordsAndDispatch(struct PushBuffer *pb, struct PrimMem *primMem,
                                                                   const struct DrawLevelOvr1PClipRecord *record)
{
	struct DrawLevelOvr1PScratchVertex *projected = DrawLevelOvr1P_GetClipRecordWorkspace();
	u32 header = record->header;

	// NOTE(aalhendi): Retail 0x800aa848 preflights primMem->end against
	// curr+0xd68 before each clipped record.
	if (!DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(primMem))
	{
		return 0;
	}

	DrawLevelOvr1P_SetClipRecordPageScratch(record);

	for (s32 vertexIndex = 0; vertexIndex < 3; vertexIndex++)
	{
		Ovr226_800aa858_ProjectClipRecordRawVertex(&projected[vertexIndex], &record->vertex[vertexIndex]);
	}

	// NOTE(aalhendi): Retail delay-slot stores the clipped-record header at
	// scratch 0x7c before selecting the GT3/GT4 consumer path.
	DrawLevelOvr1P_Scratch()->drawOrderOrHeader = header;

	if ((header & 1) != 0)
	{
		return Ovr226_800aaed4_ProjectFourthClipRecordAndDispatchGT4(pb, primMem, projected, record);
	}

	DrawLevelOvr1P_PrepareClipRecordDepthScratchRange(projected, 3);
	// NOTE(aalhendi): Retail 0x800aa934..0x800aa968 dispatches through scratch
	// 0x240; native keeps the handler bodies as C cases keyed by copied addresses.
	return DrawLevelOvr1P_EmitClipRecordGT3Table(pb, primMem, (u32 *)(u32)record->otEntry, projected, record);
}

static int Ovr226_800aa790_TerminalPreamble(struct PushBuffer *pb, const u8 *cursor, const u8 *end)
{
	s16 threshold = (s16)(((u32)pb->distanceToScreen_PREV >> 1) + 1);

	// NOTE(aalhendi): Retail saves the terminal call return address at scratch
	// 0x2a0 before the empty-queue branch. Native models the scratch side
	// effect with the retail return PC; the host ABI owns the real return.
	*DrawLevelOvr1P_TerminalReturnPcScratch() = DRAW_LEVEL_OVR_RETAIL_LABEL_TERMINAL_RETURN;

	if (cursor == end)
	{
		return 0;
	}

	for (s32 controlWordIndex = 0; controlWordIndex < 8; controlWordIndex++)
	{
		CTC2(DrawLevelOvr1P_ReadWord(&pb->matrix_ViewProj, controlWordIndex * 4), 8 + controlWordIndex);
	}

	CTC2((u32)(s32)pb->rect.w << 15, 24);
	CTC2((u32)(s32)pb->rect.h << 15, 25);
	CTC2((u32)pb->distanceToScreen_PREV, 26);

	// NOTE(aalhendi): Retail 0x800aa7f8 mirrors the clip threshold into the
	// temporary vertices used by the 0x800aab00 interpolation helper.
	for (s32 vertexIndex = 0; vertexIndex < 3; vertexIndex++)
	{
		struct DrawLevelOvr1PScratchVertex *vertex = DrawLevelOvr1P_TerminalClipVertex(vertexIndex);

		vertex->pos[2] = threshold;
		vertex->clipNear = 0;
	}
	DrawLevelOvr1P_Scratch()->clipWindowPacked = DrawLevelOvr1P_ReadWord(&pb->rect, 4);

	CTC2(0x1000, 0);
	CTC2(0, 1);
	CTC2(0x1000, 2);
	CTC2(0, 3);
	CTC2(0x1000, 4);
	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);

	return 1;
}

static int DrawLevelOvr1P_HasClipRecordConsumerPrimReserve(const struct PrimMem *primMem)
{
	return (u8 *)primMem->cursor + DRAW_LEVEL_OVR1P_CLIP_RECORD_PRIM_RESERVE + sDrawLevelOvr1P_PrimReserveBias <= (u8 *)primMem->end;
}

static int DrawLevelOvr1P_HasBucketPrimReserve(const struct PrimMem *primMem, u32 reserve)
{
	u8 *curr = primMem->cursor;
	u8 *end = primMem->end;

	return curr <= end && (u32)(reserve + sDrawLevelOvr1P_PrimReserveBias) <= (u32)(end - curr);
}

static void DrawLevelOvr1P_SetPrimReserveBias(u32 bias)
{
	sDrawLevelOvr1P_PrimReserveBias = bias;
}

static void DrawLevelOvr1P_SetListHandlersSeedRenderedCursor(int enabled)
{
	sDrawLevelOvr1P_ListHandlersSeedRenderedCursor = enabled;
}

static int DrawLevelOvr1P_ConsumeClipRecords(struct PushBuffer *pb, struct PrimMem *primMem)
{
	u8 *start = DrawLevelOvr1P_GetClipRecordStart();
	u8 *cursor = start;
	u8 *end = DrawLevelOvr1P_GetClipRecordCursor();
	u8 *bufferEnd = DrawLevelOvr1P_GetClipRecordEnd();

	if (start == NULL || end == NULL || bufferEnd == NULL)
	{
		return 1;
	}

	if (end < start || end > bufferEnd)
	{
		DrawLevelOvr1P_SetClipRecordCursor(start);
		return 1;
	}

	if (!Ovr226_800aa790_TerminalPreamble(pb, cursor, end))
	{
		return 1;
	}

	while (cursor < end)
	{
		struct DrawLevelOvr1PClipRecord *record = (struct DrawLevelOvr1PClipRecord *)cursor;
		int count = (record->header & 1) != 0 ? 4 : 3;
		u32 recordSize = DrawLevelOvr1P_GetClipRecordSize(count);

		if (recordSize > (u32)(end - cursor))
		{
			break;
		}

		if (!Ovr226_800aa848_ProjectFirstThreeClipRecordsAndDispatch(pb, primMem, record))
		{
			return 0;
		}

		cursor += recordSize;
	}

	DrawLevelOvr1P_SetClipRecordCursor(start);
	return 1;
}
