static void RenderBucket_StoreWriterInputs(struct RenderBucketDrawContext *ctx, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();

	// NOTE(aalhendi): These are the live caller-owned scratch/register inputs
	// at the writer boundary, not additional packet output or a second view.
	scratch->depthMac0 = (u32)depthMac0;
	scratch->activeOTPtr32 = (u32)activeRange;
	scratch->primaryOTPtr32 = (u32)ctx->idpp->otRangeNormal;
	scratch->secondaryOTPtr32 = (u32)ctx->idpp->otRangeSecondary;
	scratch->texturePtr32 = (u32)tex;
	scratch->primitiveState.split.alphaScale = ctx->idpp->alphaScale;
}

static int RenderBucket_TriangleInScreenWindow(struct RenderBucketDrawContext *ctx)
{
	u32 screen = RenderBucket_PackXY(ctx->pb->rect.w, ctx->pb->rect.h);
	u32 sxy0 = MFC2(12);
	u32 sxy1 = MFC2(13);
	u32 sxy2 = MFC2(14);
	u32 allNegative = sxy0 & sxy1 & sxy2;
	u32 allPastScreen = ~(((sxy0 - screen) | (sxy1 - screen) | (sxy2 - screen)));
	u32 reject = allNegative | allPastScreen;

	if ((s32)reject < 0)
	{
		return 0;
	}

	if ((s32)(reject << 16) < 0)
	{
		return 0;
	}

	return 1;
}

static void RenderBucket_LoadPrimRTPT(struct RenderBucketDrawContext *ctx)
{
	// NOTE(aalhendi): Retail UncompressAnimationFrame returns packed GTE-ready
	// coordinates after adding the frame origin and shifting left by 2.
	MTC2(ctx->tempPacked[1].xy, 0);
	MTC2(ctx->tempPacked[1].z, 1);
	MTC2(ctx->tempPacked[2].xy, 2);
	MTC2(ctx->tempPacked[2].z, 3);
	MTC2(ctx->tempPacked[3].xy, 4);
	MTC2(ctx->tempPacked[3].z, 5);

	gte_rtpt();
}

static void RenderBucket_LoadPrimRTPS(struct RenderBucketDrawContext *ctx, int reuseFirstVertex)
{
	if (reuseFirstVertex != 0)
	{
		u32 sxy0 = MFC2(12);
		u32 sz1 = MFC2(17);

		// NOTE(aalhendi): Source-backs DrawFunc_Normal's bit30 continuation
		// sequence at 0x8006a680-0x8006a690: copy SXY0/SZ1 into the RTPS FIFO
		// before projecting the new vertex.
		MTC2(sxy0, 13);
		MTC2(sz1, 18);
	}

	MTC2(ctx->tempPacked[3].xy, 0);
	MTC2(ctx->tempPacked[3].z, 1);

	gte_rtps();
}

static void RenderBucket_StoreProjectedRegs(struct RenderBucketProjectedRegs *regs)
{
	regs->sxy0 = MFC2(12);
	regs->sz1 = MFC2(17);
	regs->sxy1 = MFC2(13);
	regs->sz2 = MFC2(18);
	regs->sxy2 = MFC2(14);
	regs->sz3 = MFC2(19);
}

static void RenderBucket_LoadProjectedRegs(const struct RenderBucketProjectedRegs *regs)
{
	MTC2(regs->sxy0, 12);
	MTC2(regs->sz1, 17);
	MTC2(regs->sxy1, 13);
	MTC2(regs->sz2, 18);
	MTC2(regs->sxy2, 14);
	MTC2(regs->sz3, 19);
}

static int RenderBucket_RestoreProjectedRegsAndReturn(const struct RenderBucketProjectedRegs *regs, int ret)
{
	RenderBucket_LoadProjectedRegs(regs);
	return ret;
}

static int RenderBucket_CheckProjectedPrim(struct RenderBucketDrawContext *ctx, u32 command, u32 gteFlag, u16 cullXorMask, int *depthMac0Out)
{
	int depthMac0;

	// NOTE(aalhendi): Source-backs the shared retail projection gate:
	// flag reject, optional NCLIP, AVSZ3, screen-window reject, then MAC0.
	if ((s32)(gteFlag << 13) < 0)
	{
		return 0;
	}

	if ((s32)(command << 3) < 0)
	{
		int opZ;
		int cullXor;
		s16 cullFlags = (s16)((u16)ctx->idpp->instFlags ^ cullXorMask);

		gte_nclip();
		gte_stopz(&opZ);
		if (opZ == 0)
		{
			return 0;
		}

		cullXor = (s32)cullFlags ^ (s32)(command << 2);
		if ((s32)((u32)opZ ^ (u32)cullXor) <= 0)
		{
			return 0;
		}
	}

	gte_avsz3();

	if (RenderBucket_TriangleInScreenWindow(ctx) == 0)
	{
		return 0;
	}

	gte_stopz(&depthMac0);
	*depthMac0Out = depthMac0;
	return 1;
}

static void RenderBucket_InitSplitVertex(struct RenderBucketDrawContext *ctx, int slot, u32 packedXY, u32 packedZ, int color)
{
	struct RenderBucketSplitVertex *split = &ctx->tempSplit[slot];
	int splitDist = (s16)ctx->splitPlane - (s32)packedZ;

	split->xy = packedXY;
	split->z = packedZ;
	split->color = (u32)color;
	split->uv = 0;
	split->splitDist = (s16)splitDist;
	split->sxy = 0;
	split->sz = 0;
}

static void RenderBucket_InitWaterSplitVertex(struct RenderBucketDrawContext *ctx, int slot, u32 packedXY, u32 packedZ, int color)
{
	struct RenderBucketSplitVertex *split = &ctx->tempSplit[slot];
	int splitDist = (s16)ctx->idpp->splitLine - (s16)(packedXY >> 16);

	split->xy = packedXY;
	split->z = packedZ;
	split->color = (u32)color;
	split->uv = 0;
	split->splitDist = (s16)splitDist;
	split->sxy = 0;
	split->sz = 0;
}

static void RenderBucket_StoreSplitProjectedRegs(struct RenderBucketDrawContext *ctx)
{
	ctx->tempSplit[1].sxy = MFC2(12);
	ctx->tempSplit[1].sz = MFC2(17);
	ctx->tempSplit[2].sxy = MFC2(13);
	ctx->tempSplit[2].sz = MFC2(18);
	ctx->tempSplit[3].sxy = MFC2(14);
	ctx->tempSplit[3].sz = MFC2(19);
}

static struct TextureLayout *RenderBucket_GetCommandTexture(struct RenderBucketDrawContext *ctx, u32 command, int *isValid)
{
	u16 texIndex = command & 0x1ff;

	*isValid = 1;

	if (texIndex == 0)
	{
		return 0;
	}

	if (ctx->idpp->ptrTexLayout == 0)
	{
		*isValid = 0;
		return 0;
	}

	// NOTE(aalhendi): Retail only uses texture index zero as the explicit G3
	// path, but a null texture-table entry also reaches DrawInstPrim_Normal as
	// `a2 == 0` and emits G3. Do not reject that case here.
	return ctx->idpp->ptrTexLayout[texIndex - 1];
}

static int RenderBucket_OTEntryPassesDpctGate(const u32 *otEntry)
{
	u32 addr = RenderBucket_OTAddress((void *)otEntry);

	// NOTE(aalhendi): Retail tests the post-depth-bin OT entry register with
	// `sll t0,t3,7` before DPCT. Native models that with the 24-bit OT address
	// domain used by primitive tags, not host pointer high bits.
	return (s32)(addr << 7) >= 0;
}

static u8 RenderBucket_SaturateU8(int value)
{
	if (value > 0xff)
	{
		return 0xff;
	}

	if (value < 0)
	{
		return 0;
	}

	return (u8)value;
}

#include "RenderBucket_DrawInstPrim_Normal.c"
#include "RenderBucket_DrawInstPrim_DepthFade.c"

#include "RenderBucket_Writers.c"

static int RenderBucket_DrawInstPrim_NormalAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	RenderBucket_StoreWriterInputs(ctx, tex, activeRange, depthMac0);
	(void)command;
	return RenderBucket_DrawInstPrim_NormalAtOTEntry(ctx, tex, RenderBucket_GetNormalOTEntry(activeRange, depthMac0));
}

static int RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                          int depthMac0)
{
	u32 *otEntry;
	int signedTest;
	u32 litColor;
	int add;
	u32 r;
	u32 g;
	u32 b;
	u32 texWord1;
	u32 codeWord;
	u32 tpageMask;

	if ((char *)ctx->primMem->cursor + sizeof(POLY_FT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	// NOTE(aalhendi): Retail only routes textured key/relic/token models here.
	// Native keeps the dispatch host-safe if malformed instance data reaches it.
	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	// Retail inputs live in scratch/GTE registers; native passes the same state
	// through RenderBucketDrawContext and the current projected GTE FIFO.
	gte_nclip();
	signedTest = MFC2_S(24) ^ ((s16)ctx->idpp->instFlags ^ (int)(command << 2));
	if (signedTest < 0)
	{
		otEntry++;
	}

	{
		POLY_FT3 *p = ctx->primMem->cursor;
		CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);

		{
			u32 sourceColor = (u32)ctx->tempColor[1];
			MTC2((s32)(sourceColor << 24) >> 19, 9);
			MTC2((s32)((sourceColor >> 8) << 24) >> 19, 10);
			MTC2((s32)((sourceColor >> 16) << 24) >> 19, 11);
			gte_lcir();

			{
				int brightness = MFC2_S(9) + 0x1000;
				int distance = MFC2_S(11) >> 3;
				brightness = (((brightness * 7) + 0x2000) >> 4);
				if (signedTest < 0)
				{
					brightness >>= 1;
				}

				MTC2(brightness, 8);
				gte_dpcs();

				if (distance < 0)
				{
					distance = -distance;
				}

				add = 0;
				distance -= 0x180;
				if (distance >= 0)
				{
					if (distance >= 0x80)
					{
						distance = 0x7f;
					}

					add = sRenderBucketKeyRelicBrightness8008a2c4[distance];
				}

				litColor = (u32)MFC2(22);
				if (signedTest < 0)
				{
					add >>= 3;
				}

				r = RenderBucket_SaturateU8((litColor & 0xff) + add);
				g = RenderBucket_SaturateU8(((litColor >> 8) & 0xff) + add);
				b = RenderBucket_SaturateU8(((litColor >> 16) & 0xff) + add);

				texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
				codeWord = 0x24000000;
				tpageMask = 0x00600000;
				if (((texWord1 & 0x00600000) == 0) && (signedTest >= 0))
				{
					codeWord = 0x26000000;
					tpageMask = 0x00200000;
				}

				CtrGpu_WriteColorCode(&p->r0, codeWord | (b << 16) | (g << 8) | r);
				CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
				CtrGpu_WritePackedUVWord(&p->u1, texWord1 | tpageMask);
				CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));

				RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
				ctx->primMem->cursor = (char *)p + 0x20;
				return 0;
			}
		}
	}
}

static int RenderBucket_DrawInstPrim_KeyRelicToken(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

int RenderBucket_DrawInstPrim_Normal(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_SelectRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	int activeRange = ((s32)(command << 6) > 0) ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;

	return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);
}

static int RenderBucket_DrawInstPrim_DepthFadeAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                      int depthMac0)
{
	u32 *otEntry;

	RenderBucket_StoreWriterInputs(ctx, tex, activeRange, depthMac0);
	(void)command;
	// NOTE(aalhendi): Keep native host-safe for missing texture/OT resources,
	// after publishing the same scratch inputs as retail.
	if (tex == 0)
		return 0;
	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
		return 0;
	return RenderBucket_DrawInstPrim_DepthFadeAtOTEntry(ctx, tex, otEntry);
}

static int RenderBucket_DrawInstPrim_ClampDepthAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                       int depthMac0)
{
	RenderBucket_StoreWriterInputs(ctx, tex, activeRange, depthMac0);
	(void)command;
	return RenderBucket_DrawInstPrim_NormalAtOTEntry(ctx, tex, RenderBucket_GetClampedOTEntry(ctx, activeRange, depthMac0));
}

static int RenderBucket_DrawInstPrim_ClampDepth(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_ClampDepthAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_LitTextureAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                       int depthMac0)
{
	u32 *otEntry;
	int signedTest;
	u32 sourceColor;
	u32 litColor;
	int add;
	int brightness;
	int distance;
	u32 r;
	u32 g;
	u32 b;
	u32 texWord1;
	u32 codeWord;
	u32 tpageMask;
	POLY_FT3 *p;

	if ((char *)ctx->primMem->cursor + sizeof(POLY_FT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Source-backs retail primitive writer 0x8006c778-0x8006c920.
	// It derives side from NCLIP, lights the first rolling RGB word, then emits
	// a textured FT3 with side-dependent code/tpage bits.
	gte_nclip();
	signedTest = MFC2_S(24) ^ ((s16)ctx->idpp->instFlags ^ (int)(command << 2));
	if (signedTest < 0)
	{
		otEntry++;
	}

	sourceColor = (u32)ctx->tempColor[1];
	MTC2((s32)(sourceColor << 24) >> 19, 9);
	MTC2((s32)((sourceColor >> 8) << 24) >> 19, 10);
	MTC2((s32)((sourceColor >> 16) << 24) >> 19, 11);
	gte_lcir();

	brightness = MFC2_S(9) + 0x1000;
	distance = MFC2_S(11) >> 3;
	brightness = (((brightness * 7) + 0x2000) >> 4);
	if (signedTest < 0)
	{
		brightness >>= 1;
	}

	MTC2(brightness, 8);
	gte_dpcs();

	if (distance < 0)
	{
		distance = -distance;
	}

	add = 0;
	distance -= 0x180;
	if (distance >= 0)
	{
		if (distance >= 0x80)
		{
			distance = 0x7f;
		}

		add = sRenderBucketKeyRelicBrightness8008a2c4[distance];
	}

	litColor = (u32)MFC2(22);
	if (signedTest < 0)
	{
		add >>= 3;
	}

	r = RenderBucket_SaturateU8((litColor & 0xff) + add);
	g = RenderBucket_SaturateU8(((litColor >> 8) & 0xff) + add);
	b = RenderBucket_SaturateU8(((litColor >> 16) & 0xff) + add);

	texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
	if ((texWord1 & 0x00600000U) != 0)
	{
		u32 otSide = RenderBucket_OTAddress(otEntry) << 3;

		// NOTE(aalhendi): Retail tests raw OT pointer bits here. Native uses the
		// 24-bit OT/tag address domain so host pointer high bits cannot affect
		// primitive visibility.
		if ((s32)(otSide & (u32)signedTest) < 0)
		{
			return 0;
		}

		codeWord = 0x24000000;
		tpageMask = 0x00600000;
	}
	else if (signedTest < 0)
	{
		codeWord = 0x26000000;
		tpageMask = 0x00400000;
	}
	else
	{
		codeWord = 0x26000000;
		tpageMask = 0x00200000;
	}

	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | (b << 16) | (g << 8) | r);
	CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
	CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
	CtrGpu_WritePackedUVWord(&p->u1, texWord1 | tpageMask);
	CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));

	RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
	ctx->primMem->cursor = (char *)p + 0x20;
	return 0;
}

static int RenderBucket_DrawInstPrim_LitTexture(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_LitTextureAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_GhostAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	u32 *otEntry;
	int alpha = ctx->idpp->alphaScale;
	struct RenderBucketGhostMaskPacket *mask;

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	// Alpha-zero ghosts tail-call the normal primitive writer at retail
	// 0x8006adc8, which is represented by the shared native normal writer.
	MTC2(ctx->tempColor[1], 20);
	MTC2(ctx->tempColor[2], 21);
	MTC2(ctx->tempColor[3], 22);
	MTC2(alpha, 8);

	if (alpha == 0)
	{
		return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);
	}

	if ((char *)ctx->primMem->cursor + 0x40 >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	gte_dpct();

	mask = (struct RenderBucketGhostMaskPacket *)ctx->primMem->cursor;
	mask->drawMode = 0xe1000a40;
	mask->pad = 0;
	mask->colorAndCode = RenderBucket_Scratch()->primitiveState.split.fadeColor.word;
	mask->xy0 = (u32)MFC2(12);
	mask->xy1 = (u32)MFC2(13);
	mask->xy2 = (u32)MFC2(14);

	if (tex == 0)
	{
		struct RenderBucketGhostFlatPacket *packet = (struct RenderBucketGhostFlatPacket *)mask;

		packet->drawMode = 0xe1000a20;
		packet->pad = 0;
		packet->body.color0AndCode = 0x32000000 | (u32)MFC2(20);
		packet->body.xy0 = (u32)MFC2(12);
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = (u32)MFC2(13);
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = (u32)MFC2(14);

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0e000000);
		ctx->primMem->cursor = packet + 1;
	}
	else
	{
		struct RenderBucketGhostTexturedPacket *packet = (struct RenderBucketGhostTexturedPacket *)mask;
		u32 texWord1 = (RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET) & ~0x00600000U) | 0x00200000U;

		packet->body.color0AndCode = 0x36000000 | (u32)MFC2(20);
		packet->body.xy0 = (u32)MFC2(12);
		packet->body.uv0 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET);
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = (u32)MFC2(13);
		packet->body.uv1 = texWord1;
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = (u32)MFC2(14);
		packet->body.uv2 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET);

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0f000000);
		ctx->primMem->cursor = packet + 1;
	}

	return 0;
}

static int RenderBucket_DrawInstPrim_Ghost(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_GhostAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DispatchDrawInstPrimAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	switch ((u32)(u32)ctx->inst->funcPtr[1])
	{
	case RB_RETAIL_INST_PRIM_SELECT_RANGE:
		return RenderBucket_DrawInstPrim_SelectRange(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_NORMAL:
		return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_DEPTH_FADE:
		return RenderBucket_DrawInstPrim_DepthFadeAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_KEY_TOKEN:
		return RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_CLAMP_DEPTH:
		return RenderBucket_DrawInstPrim_ClampDepthAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_LIT_TEXTURE:
		return RenderBucket_DrawInstPrim_LitTextureAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_GHOST:
		return RenderBucket_DrawInstPrim_GhostAtRange(ctx, command, tex, activeRange, depthMac0);

	default:
		// TODO(aalhendi): Port any newly observed Instance+0x60 primitive writers.
		// Do not draw through the normal writer here; that masks live retail rows.
		return 0;
	}
}

static int RenderBucket_DispatchDrawInstPrim(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	switch ((u32)(u32)ctx->inst->funcPtr[1])
	{
	case RB_RETAIL_INST_PRIM_SELECT_RANGE:
		return RenderBucket_DrawInstPrim_SelectRange(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_NORMAL:
		return RenderBucket_DrawInstPrim_Normal(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_DEPTH_FADE:
		return RenderBucket_DrawInstPrim_DepthFadeAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);

	case RB_RETAIL_INST_PRIM_KEY_TOKEN:
		return RenderBucket_DrawInstPrim_KeyRelicToken(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_CLAMP_DEPTH:
		return RenderBucket_DrawInstPrim_ClampDepth(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_LIT_TEXTURE:
		return RenderBucket_DrawInstPrim_LitTexture(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_GHOST:
		return RenderBucket_DrawInstPrim_Ghost(ctx, command, tex, depthMac0);

	default:
		// TODO(aalhendi): Port any newly observed Instance+0x60 primitive writers.
		// Do not draw through the normal writer here; that masks live retail rows.
		return 0;
	}
}
