static u32 RenderBucket_PackModelVertexXY(struct RenderBucketDrawContext *ctx, const RenderBucketVertex *vertex)
{
	u32 frameOriginXY = (u16)(ctx->mf->pos.x & 0x7fff) | ((u32)(u16)ctx->mf->pos.y << 16);
	u32 vertexXZ = ((u32)vertex->x) | ((u32)vertex->z << 16);

	// NOTE(aalhendi): Retail does a single packed 32-bit add:
	// `((vertex & 0x00ff00ff) + frameOriginXY) << 2`, so preserve possible
	// carry from the low X half into the packed Z half. Execute masks frame X
	// with 0x7fff before writing the non-interpolated origin scratch word.
	return ((vertexXZ + frameOriginXY) << 2) & 0xfff8ffff;
}

static u32 RenderBucket_PackInterpolatedModelVertexXY(struct RenderBucketDrawContext *ctx, const RenderBucketVertex *curr, const RenderBucketVertex *next)
{
	struct ModelFrame *nextFrame = ctx->idpp->ptrNextFrame;
	u32 frameOriginXY = (u16)(ctx->mf->pos.x + nextFrame->pos.x);
	u32 currXZ = ((u32)curr->x) | ((u32)curr->z << 16);
	u32 nextXZ = ((u32)next->x) | ((u32)next->z << 16);

	frameOriginXY |= (u32)(u16)(ctx->mf->pos.y + nextFrame->pos.y) << 16;

	// NOTE(aalhendi): Source-backs retail next-frame decoder 0x8006b464-
	// 0x8006b480: current and next vertex X/Z bytes are added with the summed
	// frame origin, then shifted by one instead of the non-interpolated << 2.
	return ((currXZ + nextXZ + frameOriginXY) << 1) & 0xfff8ffff;
}

static u32 RenderBucket_ModelVertexZ(struct RenderBucketDrawContext *ctx, const RenderBucketVertex *vertex)
{
	return ((u32)(ctx->mf->pos.z + vertex->y)) << 2;
}

static u32 RenderBucket_InterpolatedModelVertexZ(struct RenderBucketDrawContext *ctx, const RenderBucketVertex *curr, const RenderBucketVertex *next)
{
	struct ModelFrame *nextFrame = ctx->idpp->ptrNextFrame;
	int z = (int)curr->y + (int)next->y + (int)ctx->mf->pos.z + (int)nextFrame->pos.z;

	// NOTE(aalhendi): Source-backs retail 0x8006b480-0x8006b49c. The vertical
	// byte pair and summed frame Z are doubled, producing the halfway frame.
	return (u32)RenderBucket_MipsSll(z, 1);
}

static struct RenderBucketPackedVertex RenderBucket_CachePackedVertex(struct RenderBucketDrawContext *ctx, u16 stackIndex)
{
	struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);
	struct RenderBucketPackedVertex packed;

	packed.xy = RenderBucket_PackModelVertexXY(ctx, &ctx->stack[stackIndex]);
	packed.z = RenderBucket_ModelVertexZ(ctx, &ctx->stack[stackIndex]);
	ctx->packedStack[stackIndex] = packed;
	*scratchVertex = packed;
	return packed;
}

static struct RenderBucketPackedVertex RenderBucket_CacheInterpolatedPackedVertex(struct RenderBucketDrawContext *ctx, u16 stackIndex,
                                                                                  const RenderBucketVertex *curr, const RenderBucketVertex *next)
{
	struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);
	struct RenderBucketPackedVertex packed;

	packed.xy = RenderBucket_PackInterpolatedModelVertexXY(ctx, curr, next);
	packed.z = RenderBucket_InterpolatedModelVertexZ(ctx, curr, next);
	ctx->packedStack[stackIndex] = packed;
	*scratchVertex = packed;
	return packed;
}

static void RenderBucket_CopyScratchColorCache(struct RenderBucketDrawContext *ctx)
{
	u32 *scratchColor = RenderBucket_ColorCacheScratch();
	u32 *commandList = (u32 *)ctx->idpp->ptrCommandList;
	u32 *colorLayout = (u32 *)ctx->idpp->ptrColorLayout;
	u32 count = commandList[0];

	// NOTE(aalhendi): Retail Execute copies ptrColorLayout to scratchpad 0x140
	// before DrawFunc_Normal so UncompressAnimationFrame can service command
	// bit 0x08000000 from the same cache.
	{
		u32 i = 0;
		for (; i < count; i++)
		{
			scratchColor[i] = colorLayout[i];
		}
	}
}

static int RenderBucket_GetCommandColor(struct RenderBucketDrawContext *ctx, u32 command)
{
	u32 *colorLayout = (u32 *)ctx->idpp->ptrColorLayout;
	u32 colorOffset = (command >> 7) & 0x1fc;

	if ((s32)(command << 4) < 0)
	{
		return RenderBucket_ColorCacheScratch()[colorOffset / sizeof(u32)];
	}

	return RenderBucket_ReadPackedWord((const u8 *)colorLayout + colorOffset);
}

static int RenderBucket_GetIndexedColor(struct RenderBucketDrawContext *ctx, u32 colorOffset, int useScratch)
{
	if (useScratch != 0)
	{
		return RenderBucket_ColorCacheScratch()[colorOffset / sizeof(u32)];
	}

	return RenderBucket_ReadPackedWord((const u8 *)ctx->idpp->ptrColorLayout + colorOffset);
}

static void RenderBucket_ApplyColorOnlyCommand(struct RenderBucketDrawContext *ctx, u32 command)
{
	int colorA = RenderBucket_GetIndexedColor(ctx, (command >> 7) & 0x1fc, command & 1);
	int colorB = RenderBucket_GetIndexedColor(ctx, command & 0x1fc, command & 2);

	// NOTE(aalhendi): Source-backs DrawFunc_Normal's high-16-zero color-only
	// command path at 0x8006a620-0x8006a674.
	ctx->tempColor[1] = colorA;
	ctx->tempColor[2] = colorA;
	ctx->tempColor[3] = colorB;
}

static int RenderBucket_ReadDeltaComponentFromStream(const u8 *vertData, int *bitIndex, u8 bits, int temporalBase, int *accum)
{
	int value = RenderBucket_GetSignedBits(vertData, bitIndex, bits + 1);

	if (bits == 7)
	{
		*accum = RenderBucket_SignedByte(value);
	}
	else
	{
		*accum = RenderBucket_SignedByte(*accum + value + temporalBase);
	}

	return *accum;
}

static int RenderBucket_ReadDeltaComponent(struct RenderBucketDrawContext *ctx, u8 bits, int temporalBase, int *accum)
{
	return RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->vertData, &ctx->bitIndex, bits, temporalBase, accum);
}

static void RenderBucket_ReadNextFrameDeltaComponent(struct RenderBucketDrawContext *ctx, u8 bits, int temporalBase, int *currAccum, int *nextAccum)
{
	RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->vertData, &ctx->bitIndex, bits, temporalBase, currAccum);
	RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->nextVertData, &ctx->nextBitIndex, bits, temporalBase, nextAccum);
}

struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	struct RenderBucketUncompressResult result;
	u32 *deltaArray = (u32 *)ctx->idpp->ptrDeltaArray;
	u8 flags = (command >> 24) & 0xff;

	if ((flags & 4) != 0)
	{
		struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);

		// Command bit 0x04000000 returns the cached packed vertex.
		result.packed = *scratchVertex;
		result.color = RenderBucket_GetCommandColor(ctx, command);
		ctx->packedStack[stackIndex] = result.packed;
		return result;
	}

	if (deltaArray != 0)
	{
		u32 temporal = deltaArray[ctx->vertexIndex];
		u8 xBits = (temporal >> 6) & 7;
		u8 zBits = (temporal >> 3) & 7;
		u8 yBits = temporal & 7;
		int bx = RenderBucket_SignExtendBits(temporal >> 25, 7) * 2;
		int bz = RenderBucket_SignExtendBits(temporal >> 17, 8);
		int by = RenderBucket_SignExtendBits(temporal >> 9, 8);

		// NOTE(aalhendi): Retail publishes X/Z/Y byte accumulators in scratch.
		// An 8-bit field resets its accumulator without adding the temporal base.
		RenderBucket_ReadDeltaComponent(ctx, xBits, bx, &ctx->x_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x58) = (u8)ctx->x_alu;
		RenderBucket_ReadDeltaComponent(ctx, zBits, bz, &ctx->y_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x5a) = (u8)ctx->y_alu;
		RenderBucket_ReadDeltaComponent(ctx, yBits, by, &ctx->z_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x59) = (u8)ctx->z_alu;

		ctx->stack[stackIndex].x = ctx->x_alu;
		ctx->stack[stackIndex].y = ctx->z_alu;
		ctx->stack[stackIndex].z = ctx->y_alu;
	}
	else
	{
		RenderBucketCompVertex *ptrVerts = (RenderBucketCompVertex *)ctx->vertData;

		ctx->stack[stackIndex].x = ptrVerts[ctx->vertexIndex].x;
		ctx->stack[stackIndex].y = ptrVerts[ctx->vertexIndex].y;
		ctx->stack[stackIndex].z = ptrVerts[ctx->vertexIndex].z;
	}

	result.packed = RenderBucket_CachePackedVertex(ctx, stackIndex);
	result.color = RenderBucket_GetCommandColor(ctx, command);
	return result;
}

#include "RenderBucket_UncompressAnimationFrame_NextFrame.c"

static struct RenderBucketUncompressResult RenderBucket_TransformSplitDecodedVertex(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex,
                                                                                    struct RenderBucketUncompressResult result)
{
	u8 flags = (command >> 24) & 0xff;
	struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);

	if ((flags & 4) != 0)
	{
		return result;
	}

	// The split transform tail at 0x8006bf30-0x8006c124 and
	// 0x8006cdec-0x8006d094 sends packed VXY/VZ through MVMVA.
	MTC2(result.packed.xy, 0);
	MTC2(result.packed.z, 1);
	doCOP2(0x04a6012);
	result.packed.xy = ((u32)MFC2(10) << 16) | ((u32)MFC2(9) & 0xffff);
	result.packed.z = MFC2(11);
	ctx->packedStack[stackIndex] = result.packed;
	*scratchVertex = result.packed;
	// NOTE(aalhendi): Scratch colors can alias packed coordinates. Retail
	// selects color after storing the transformed vertex.
	result.color = RenderBucket_GetCommandColor(ctx, command);
	return result;
}

static struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame_Split(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	return RenderBucket_TransformSplitDecodedVertex(ctx, command, stackIndex, RenderBucket_UncompressAnimationFrame(ctx, command, stackIndex));
}

static struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame_ReflectNextFrame(struct RenderBucketDrawContext *ctx, u32 command,
                                                                                                  u16 stackIndex)
{
	// Decode through 0x8006b24c semantics, then apply the split transform.
	return RenderBucket_TransformSplitDecodedVertex(ctx, command, stackIndex, RenderBucket_UncompressAnimationFrame_NextFrame(ctx, command, stackIndex));
}

static struct RenderBucketUncompressResult RenderBucket_DispatchUncompressAnimationFrame(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	switch (ctx->idpp->unkF0)
	{
	case RB_RETAIL_UNCOMPRESS_NEXTFRAME:
		return RenderBucket_UncompressAnimationFrame_NextFrame(ctx, command, stackIndex);

	case RB_RETAIL_UNCOMPRESS_SPLIT:
		return RenderBucket_UncompressAnimationFrame_Split(ctx, command, stackIndex);

	case RB_RETAIL_UNCOMPRESS_REFLECT:
		return RenderBucket_UncompressAnimationFrame_ReflectNextFrame(ctx, command, stackIndex);

	default:
		return RenderBucket_UncompressAnimationFrame(ctx, command, stackIndex);
	}
}

static u32 *RenderBucket_GetNormalOTEntry(int activeRange, int depthMac0)
{
	int depthBin = (int)((u32)depthMac0 >> 17);

	if (activeRange == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Source-backs DrawInstPrim_Normal's active-range +
	// (MAC0 >> 17) OT lookup at 0x8006ad88-0x8006ad98. Retail trusts QueueDraw's
	// range producer here; native intentionally does not clamp to depthOffset
	// because that would mask producer/consumer depth mismatches.
	return (u32 *)activeRange + depthBin;
}

static u32 *RenderBucket_GetClampedOTEntry(struct RenderBucketDrawContext *ctx, int activeRange, int depthMac0)
{
	struct RenderBucketExecuteScratch *normalScratch = RenderBucket_Scratch();
	u32 normalOtAddress;
	u32 word;
	u32 normalWork0;
	u32 otBase;
	s32 work2;
	(void)ctx;

	if (activeRange == 0)
	{
		return 0;
	}

	normalOtAddress = (u32)depthMac0;
	word = (u32)(s32)normalScratch->minDepthByteOffset;
	normalWork0 = (u32)(s32)normalScratch->maxDepthByteOffset;
	otBase = (u32)activeRange;
#include "RenderBucket_ClampOT.inc"

	// NOTE(aalhendi): Execute supplies signed low16 byte offsets at 0x134/136;
	// the retail writer clamps after scaling, not against the unscaled IDPP.
	return (u32 *)normalOtAddress;
}
