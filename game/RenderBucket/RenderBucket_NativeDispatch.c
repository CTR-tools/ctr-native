static u32 RenderBucket_MirrorSpecialPackedXY(struct RenderBucketDrawContext *ctx, u32 packedXY)
{
	u32 mirrorBase = (u32)(s32)(s16)ctx->idpp->splitLine;

	mirrorBase <<= 17;
	return (mirrorBase - (packedXY & 0xffff0000)) | (packedXY & 0xffff);
}

static void RenderBucket_LoadSpecialMirroredRTPT(struct RenderBucketDrawContext *ctx)
{
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[1].xy), 0);
	MTC2(ctx->tempPacked[1].z, 1);
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[2].xy), 2);
	MTC2(ctx->tempPacked[2].z, 3);
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[3].xy), 4);
	MTC2(ctx->tempPacked[3].z, 5);
	gte_rtpt();
}

static void RenderBucket_LoadSpecialMirroredRTPS(struct RenderBucketDrawContext *ctx, int reuseFirstVertex)
{
	if (reuseFirstVertex != 0)
	{
		// NOTE(aalhendi): Source-backs 0x8006bea8-0x8006beb4: when retail
		// reuses the first original FIFO vertex, it also copies the previous
		// mirrored SXY0/SZ1 scratch pair into the mirrored SXY1/SZ2 slot.
		// Reflection repeats this at 0x8006ccf4-0x8006cd00.
		ctx->specialMirrorRegs.sxy1 = ctx->specialMirrorRegs.sxy0;
		ctx->specialMirrorRegs.sz2 = ctx->specialMirrorRegs.sz1;
	}

	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[3].xy), 0);
	MTC2(ctx->tempPacked[3].z, 1);
	MTC2(ctx->specialMirrorRegs.sxy1, 13);
	MTC2(ctx->specialMirrorRegs.sz2, 18);
	MTC2(ctx->specialMirrorRegs.sxy2, 14);
	MTC2(ctx->specialMirrorRegs.sz3, 19);
	gte_rtps();
}

static int RenderBucket_DrawSpecialMirroredPass(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	int savedColor1 = ctx->tempColor[1];
	int savedColor2 = ctx->tempColor[2];
	int savedColor3 = ctx->tempColor[3];
	u32 mask = ctx->inst->reflectionRGBA;
	int shift = ctx->inst->specLightX & 31;
	int ret;

	// NOTE(aalhendi): Source-backs the 0x8006bbc0 mirrored-side color path:
	// retail shifts each rolling RGB word by Instance+0x53 and masks by
	// Instance+0x58 before calling the primitive writer on the secondary range.
	ctx->tempColor[1] = (int)(((u32)savedColor1 >> shift) & mask);
	ctx->tempColor[2] = (int)(((u32)savedColor2 >> shift) & mask);
	ctx->tempColor[3] = (int)(((u32)savedColor3 >> shift) & mask);
	ret = RenderBucket_DispatchDrawInstPrimAtRange(ctx, command, tex, ctx->idpp->otRangeSecondary, depthMac0);
	ctx->tempColor[1] = savedColor1;
	ctx->tempColor[2] = savedColor2;
	ctx->tempColor[3] = savedColor3;
	return ret;
}

static void RenderBucket_SwapActiveRanges(struct RenderBucketDrawContext *ctx)
{
	int range = ctx->idpp->otRangeNormal;

	ctx->idpp->otRangeNormal = ctx->idpp->otRangeSecondary;
	ctx->idpp->otRangeSecondary = range;
}

static int RenderBucket_DrawReflectionPrimitive(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, struct TextureLayout *tex)
{
	struct RenderBucketProjectedRegs originalRegs;
	u32 mirrorFlag;
	u32 originalFlag;
	int depthMac0;
	int savedWaterSplitSide = ctx->waterSplitSide;

	if (useRtps != 0)
	{
		RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadPrimRTPT(ctx);
	}

	RenderBucket_StoreProjectedRegs(&originalRegs);
	if (useRtps != 0)
	{
		RenderBucket_LoadSpecialMirroredRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadSpecialMirroredRTPT(ctx);
	}

	mirrorFlag = CFC2(31);
	RenderBucket_StoreProjectedRegs(&ctx->specialMirrorRegs);
	RenderBucket_StoreSplitProjectedRegs(ctx);
	RenderBucket_SwapActiveRanges(ctx);
	ctx->waterSplitSide = 0;
	if (RenderBucket_CheckProjectedPrim(ctx, command, mirrorFlag, 0x8000, &depthMac0) != 0)
	{
		if (RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0) < 0)
		{
			RenderBucket_SwapActiveRanges(ctx);
			ctx->waterSplitSide = savedWaterSplitSide;
			return -1;
		}
	}
	RenderBucket_SwapActiveRanges(ctx);

	RenderBucket_LoadProjectedRegs(&originalRegs);
	RenderBucket_StoreSplitProjectedRegs(ctx);
	ctx->waterSplitSide = -1;
	originalFlag = CFC2(31);
	if (RenderBucket_CheckProjectedPrim(ctx, command, originalFlag, 0, &depthMac0) != 0)
	{
		if (RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0) < 0)
		{
			ctx->waterSplitSide = savedWaterSplitSide;
			return -1;
		}
	}

	ctx->waterSplitSide = savedWaterSplitSide;
	return 0;
}

#include "RenderBucket_Special.c"

#include "RenderBucket_Reflection.c"

#include "RenderBucket_Split.c"

static void RenderBucket_SetFarColorFromInstance(struct Instance *inst)
{
	u32 color = inst->colorRGBA;

	MTC2(0, 6);
	CTC2((color >> 16) & 0xff0, 21);
	CTC2((color >> 8) & 0xff0, 22);
	CTC2(color & 0xff0, 23);
}

static int RenderBucket_RunInstanceSetupCallback(struct RenderBucketDrawContext *ctx)
{
	switch ((u32)(u32)ctx->inst->funcPtr[0])
	{
	case RB_RETAIL_INST_SETUP_LIGHT_COLOR:
		CTC2(ctx->inst->specLightX, 16);
		CTC2((u16)ctx->inst->reflectionRGBA, 17);
		CTC2(RenderBucket_ReadPackedWord(&ctx->idpp->halfVector.x), 19);
		CTC2((u16)ctx->idpp->halfVector.z, 20);
		RenderBucket_SetFarColorFromInstance(ctx->inst);
		return 1;

	case RB_RETAIL_INST_SETUP_COLOR:
		RenderBucket_SetFarColorFromInstance(ctx->inst);
		return 1;

	case RB_RETAIL_INST_SETUP_ZERO_COLOR:
		CTC2(0, 21);
		CTC2(0, 22);
		CTC2(0, 23);
		return 1;

	case RB_RETAIL_INST_SETUP_FADE_COLOR:
		// NOTE(aalhendi): Zero-color instances use alphaScale for fading;
		// at 0x1000, skip primitive dispatch.
		if (ctx->inst->colorRGBA != 0)
		{
			RenderBucket_SetFarColorFromInstance(ctx->inst);
			return 1;
		}

		{
			union RenderBucketScratchColor *scratchFade = &RenderBucket_Scratch()->primitiveState.split.fadeColor;
			int fade = (int)((u32)(0x1000 - (s32)ctx->inst->alphaScale) >> 5);

			scratchFade->colorCode.r = (u8)fade;
			scratchFade->colorCode.g = (u8)fade;
			scratchFade->colorCode.b = (u8)fade;
			scratchFade->colorCode.code = 0x22;
			if (ctx->inst->alphaScale == 0x1000)
			{
				return 0;
			}
		}

		RenderBucket_SetFarColorFromInstance(ctx->inst);
		return 1;

	default:
		// TODO(aalhendi): Port the remaining Instance+0x5c setup callbacks when
		// their selector rows become live. Do not substitute the common-color path;
		// that hides missing retail setup callbacks.
		return 0;
	}
}

static void RenderBucket_DispatchDrawFunc(struct RenderBucketDrawContext *ctx)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();

	// NOTE(aalhendi): Retail RenderBucket_Execute copies the per-model color
	// cache to scratchpad 0x140 before Instance+0x5c setup callback dispatch.
	RenderBucket_CopyScratchColorCache(ctx);

	if (RenderBucket_RunInstanceSetupCallback(ctx) == 0)
	{
		return;
	}

	// NOTE(aalhendi): Execute's SLL/SH stores retain only low16 bits. Unsigned
	// multiplication preserves that contract without shifting a negative C value.
	scratch->minDepthByteOffset = (s16)(u16)((u32)(s32)ctx->idpp->depthOffset[0] * 4U);
	scratch->maxDepthByteOffset = (s16)(u16)((u32)(s32)ctx->idpp->depthOffset[1] * 4U);
	scratch->activeOTPtr32 = (u32)ctx->idpp->otRangeNormal;
	scratch->primaryOTPtr32 = (u32)ctx->idpp->otRangeNormal;
	scratch->secondaryOTPtr32 = (u32)ctx->idpp->otRangeSecondary;

	switch ((u32)ctx->idpp->unkEC)
	{
	case RB_RETAIL_DRAWFUNC_NORMAL:
		RenderBucket_DrawFunc_Normal(ctx);
		return;

	case RB_RETAIL_DRAWFUNC_NORMAL_ALT:
		RenderBucket_DrawFunc_NormalAlt(ctx);
		return;

	case RB_RETAIL_DRAWFUNC_SPLIT:
		RenderBucket_DrawFunc_Split(ctx);
		return;

	case RB_RETAIL_DRAWFUNC_SPECIAL:
		RenderBucket_DrawFunc_Special(ctx);
		return;

	case RB_RETAIL_DRAWFUNC_REFLECTION:
		RenderBucket_DrawFunc_Reflection(ctx);
		return;

	default:
		// TODO(aalhendi): Port any newly observed draw handlers.
		// Do not fall through to normal draw; that masks live retail handler rows.
		return;
	}
}

static int RenderBucket_PrepareDrawContext(struct RenderBucketDrawContext *ctx, struct Instance *inst, struct Instance *instPlayerBase, struct PrimMem *primMem)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	struct InstDrawPerPlayer *idpp;
	struct PushBuffer *pb;
	struct ModelHeader *mh;
	struct ModelFrame *mf;
	struct ModelFrame *nextFrame;
	struct ModelAnim *anim;

	if (inst == 0)
	{
		return 0;
	}

	if (inst->model == 0)
	{
		return 0;
	}

	idpp = RenderBucket_InstancePlayerIdpp(instPlayerBase);
	pb = idpp->pushBuffer;
	if (pb == 0)
	{
		return 0;
	}

	scratch->instPtr32 = (u32)(u32)inst;
	if (scratch->pushBufferPtr32 != (u32)(u32)pb)
	{
		scratch->pushBufferPtr32 = (u32)(u32)pb;
		scratch->geomW = pb->rect.w;
		scratch->geomH = pb->rect.h;
		gte_SetGeomOffset(pb->rect.w >> 1, pb->rect.h >> 1);
		gte_SetGeomScreen(pb->distanceToScreen_PREV);
	}

	if ((idpp->instFlags & 0x40) == 0)
	{
		return 0;
	}

	if ((idpp->instFlags & 0x80) != 0)
	{
		return 0;
	}

	mh = idpp->mh;
	if (mh == 0)
	{
		return 0;
	}

	if ((mh->ptrCommandList == 0) || (mh->ptrColors == 0))
	{
		return 0;
	}

	mf = idpp->ptrCurrFrame;
	if (mf == 0)
	{
		return 0;
	}
	nextFrame = idpp->ptrNextFrame;

	anim = RenderBucket_GetAnim(inst, mh);

	if (nextFrame != 0)
	{
		scratch->frameOrigin.xy.x = mf->pos.x + nextFrame->pos.x;
		scratch->frameOrigin.xy.y = mf->pos.y + nextFrame->pos.y;
		scratch->frameOrigin.z = RenderBucket_MipsSll(mf->pos.z + nextFrame->pos.z, 1);
	}
	else
	{
		scratch->frameOrigin.xy.x = mf->pos.x & 0x7fff;
		scratch->frameOrigin.xy.y = mf->pos.y;
		scratch->frameOrigin.z = mf->pos.z;
	}

	gte_SetRotMatrix(&idpp->mvp);
	gte_SetTransMatrix(&idpp->mvp);
	scratch->instFlags = idpp->instFlags;
	RenderBucket_WritePackedWord((u8 *)scratch + offsetof(struct RenderBucketExecuteScratch, primitiveState.split.alphaScale), (u32)(s32)idpp->alphaScale);
	if ((idpp->instFlags & SPLIT_STATE_MASK) != 0)
	{
		RenderBucket_GteLoadLightMatrixWords(&idpp->m3x3);
		// NOTE(aalhendi): Retail Execute owns these split scratch words before
		// callback dispatch.
		scratch->splitLinePrimary = idpp->splitLine;
		scratch->primitiveState.split.splitLineSecondary = idpp->splitLine;
		scratch->primitiveState.split.splitLineTertiary = idpp->splitLine;
		scratch->splitInstanceSpecLightX = (u8)inst->specLightX;
		scratch->splitReflectionRGBA = inst->reflectionRGBA;
		scratch->primitiveState.split.splitFixedLine = ((u32)(s32)idpp->splitLine) << 17;
		scratch->primitiveState.split.splitCounterPrimary = 0;
		scratch->primitiveState.split.splitCounterSecondary = 0;
		ctx->splitPlane = ((s32)CFC2(26) << 1) - (s32)CFC2(7);
	}

	// NOTE(aalhendi): Retail 0x8006ac94 clears scratch 0x58 before setup/draw.
	scratch->setupDrawClear = 0;

	ctx->inst = inst;
	ctx->idpp = idpp;
	ctx->pb = pb;
	ctx->primMem = primMem;
	ctx->mh = mh;
	ctx->mf = mf;
	ctx->anim = anim;
	ctx->vertData = MODELFRAME_GETVERT(mf);
	ctx->waterSplitSide = -1;
	if (nextFrame != 0)
	{
		ctx->nextVertData = (char *)nextFrame + mf->vertexOffset;
	}
	return 1;
}
