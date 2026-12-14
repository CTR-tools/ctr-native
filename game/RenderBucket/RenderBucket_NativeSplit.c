static int RenderBucket_SelectPrimitiveActiveRange(struct RenderBucketDrawContext *ctx, u32 command)
{
	if ((u32)(u32)ctx->inst->funcPtr[1] == RB_RETAIL_INST_PRIM_SELECT_RANGE)
	{
		return ((s32)(command << 6) > 0) ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}

	return ctx->idpp->otRangeNormal;
}

static void RenderBucket_AssignSplitUvs(struct RenderBucketDrawContext *ctx, const struct TextureLayout *tex)
{
	if (tex == 0)
	{
		return;
	}

	ctx->tempSplit[1].uv = (u16)tex->u0 | ((u16)tex->v0 << 8);
	ctx->tempSplit[2].uv = (u16)tex->u1 | ((u16)tex->v1 << 8);
	ctx->tempSplit[3].uv = (u16)tex->u2 | ((u16)tex->v2 << 8);
}

static void RenderBucket_LoadSplitPrimColors(struct RenderBucketDrawContext *ctx, const u32 *otEntry, u32 color0, u32 color1, u32 color2)
{
	s16 alpha = ctx->idpp->alphaScale;

	MTC2(color0, 20);
	MTC2(color1, 21);
	MTC2(color2, 22);
	MTC2(alpha, 8);

	if ((alpha != 0) && (RenderBucket_OTEntryPassesDpctGate(otEntry) != 0))
	{
		gte_dpct();
	}
}

static int RenderBucket_SplitPrimitiveWriterSupported(struct RenderBucketDrawContext *ctx)
{
	u32 prim = (u32)(u32)ctx->inst->funcPtr[1];

	return (prim == RB_RETAIL_INST_PRIM_NORMAL) || (prim == RB_RETAIL_INST_PRIM_SELECT_RANGE) || (prim == RB_RETAIL_INST_PRIM_DEPTH_FADE) ||
	       (prim == RB_RETAIL_INST_PRIM_KEY_TOKEN) || (prim == RB_RETAIL_INST_PRIM_CLAMP_DEPTH) || (prim == RB_RETAIL_INST_PRIM_LIT_TEXTURE) ||
	       (prim == RB_RETAIL_INST_PRIM_GHOST);
}

static u32 RenderBucket_TextureWordWithSplitUv(u32 texWord, u16 uv)
{
	return (texWord & 0xffff0000U) | uv;
}

static int RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, u32 *otEntry,
                                                          const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                          const struct RenderBucketSplitVertex *v2)
{
	(void)command;
	if ((char *)ctx->primMem->cursor + sizeof(POLY_GT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (otEntry == 0)
	{
		return 0;
	}

	RenderBucket_LoadSplitPrimColors(ctx, otEntry, v0->color, v1->color, v2->color);

	if (tex == 0)
	{
		POLY_G3 *p = ctx->primMem->cursor;

		CtrGpu_WriteColorCode(&p->r0, 0x30000000 | (u32)MFC2(20));
		CtrGpu_WriteColorCode(&p->r1, (u32)MFC2(21));
		CtrGpu_WriteColorCode(&p->r2, (u32)MFC2(22));
		p->x0 = (s16)v0->sxy;
		p->y0 = (s16)(v0->sxy >> 16);
		p->x1 = (s16)v1->sxy;
		p->y1 = (s16)(v1->sxy >> 16);
		p->x2 = (s16)v2->sxy;
		p->y2 = (s16)(v2->sxy >> 16);
		RenderBucket_LinkPrimRaw(otEntry, p, 0x06000000);
		ctx->primMem->cursor = (char *)p + 0x1c;
	}
	else
	{
		POLY_GT3 *p = ctx->primMem->cursor;
		u32 texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
		u32 codeWord = ((texWord1 & 0x00600000) == 0x00600000) ? 0x34000000 : 0x36000000;

		CtrGpu_WriteColorCode(&p->r0, codeWord | (u32)MFC2(20));
		CtrGpu_WriteColorCode(&p->r1, (u32)MFC2(21));
		CtrGpu_WriteColorCode(&p->r2, (u32)MFC2(22));
		p->x0 = (s16)v0->sxy;
		p->y0 = (s16)(v0->sxy >> 16);
		p->u0 = (u8)v0->uv;
		p->v0 = (u8)(v0->uv >> 8);
		p->clut = tex->clut;
		p->x1 = (s16)v1->sxy;
		p->y1 = (s16)(v1->sxy >> 16);
		p->u1 = (u8)v1->uv;
		p->v1 = (u8)(v1->uv >> 8);
		p->tpage = tex->tpage;
		p->x2 = (s16)v2->sxy;
		p->y2 = (s16)(v2->sxy >> 16);
		// NOTE(aalhendi): Generated retail textures retain both high lanes of
		// the third word; u3/v3 are real texture bytes, not disposable padding.
		CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv));
		RenderBucket_LinkPrimRaw(otEntry, p, 0x09000000);
		ctx->primMem->cursor = (char *)p + 0x28;
	}

	return 0;
}

static void RenderBucket_LoadSplitProjectedRegs(const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2)
{
	MTC2(v0->sxy, 12);
	MTC2(v0->sz, 17);
	MTC2(v1->sxy, 13);
	MTC2(v1->sz, 18);
	MTC2(v2->sxy, 14);
	MTC2(v2->sz, 19);
}

static u32 RenderBucket_LightFlatTextureColor(u32 sourceColor, int signedTest)
{
	u32 litColor;
	int add;
	int brightness;
	int distance;
	u32 r;
	u32 g;
	u32 b;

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
	return (b << 16) | (g << 8) | r;
}

static void RenderBucket_WriteSplitFT3(POLY_FT3 *p, const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                       const struct RenderBucketSplitVertex *v2, u32 texWord0, u32 texWord1, u32 texWord2)
{
	p->x0 = (s16)v0->sxy;
	p->y0 = (s16)(v0->sxy >> 16);
	CtrGpu_WritePackedUVWord(&p->u0, texWord0);
	p->x1 = (s16)v1->sxy;
	p->y1 = (s16)(v1->sxy >> 16);
	CtrGpu_WritePackedUVWord(&p->u1, texWord1);
	p->x2 = (s16)v2->sxy;
	p->y2 = (s16)(v2->sxy >> 16);
	CtrGpu_WritePackedUVWord(&p->u2, texWord2);
}

static int RenderBucket_DrawSplitPrimitiveDepthFadeAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                           int depthMac0, const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                           const struct RenderBucketSplitVertex *v2)
{
	u32 *otEntry;
	u32 color0;
	u32 color1;
	u32 color2;
	POLY_GT3 *p;
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	(void)command;
	RenderBucket_StoreWriterInputs(ctx, tex, activeRange, depthMac0);

	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	RenderBucket_DepthFadeColors(v0->color, v1->color, v2->color, (int)v0->sz, (int)v1->sz, (int)v2->sz);
	color0 = scratch->primitiveState.split.depthFadeColors[0];
	color1 = scratch->primitiveState.split.depthFadeColors[1];
	color2 = scratch->primitiveState.split.depthFadeColors[2];
	if ((color0 | color1 | color2) == 0)
	{
		return 0;
	}

	if ((char *)ctx->primMem->cursor + sizeof(POLY_GT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	// NOTE(aalhendi): Source-backs generated-split use of retail 0x8006b968:
	// depth-fade still writes GT3, but generated vertices supply SXY/SZ and UV.
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, 0x36000000 | (color0 & 0x00ffffff));
	CtrGpu_WriteColorCode(&p->r1, color1);
	CtrGpu_WriteColorCode(&p->r2, color2);
	p->x0 = (s16)v0->sxy;
	p->y0 = (s16)(v0->sxy >> 16);
	p->u0 = (u8)v0->uv;
	p->v0 = (u8)(v0->uv >> 8);
	p->clut = tex->clut;
	p->x1 = (s16)v1->sxy;
	p->y1 = (s16)(v1->sxy >> 16);
	p->u1 = (u8)v1->uv;
	p->v1 = (u8)(v1->uv >> 8);
	p->tpage = tex->tpage;
	p->x2 = (s16)v2->sxy;
	p->y2 = (s16)(v2->sxy >> 16);
	CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv));
	RenderBucket_LinkPrimRaw(otEntry, p, 0x09000000);
	ctx->primMem->cursor = (char *)p + 0x28;
	return 0;
}

static int RenderBucket_DrawSplitPrimitiveGhostAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                       int depthMac0, const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                       const struct RenderBucketSplitVertex *v2)
{
	u32 *otEntry;
	int alpha = ctx->idpp->alphaScale;
	struct RenderBucketGhostMaskPacket *mask;

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	MTC2(v0->color, 20);
	MTC2(v1->color, 21);
	MTC2(v2->color, 22);
	MTC2(alpha, 8);

	if (alpha == 0)
	{
		return RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(ctx, command, tex, otEntry, v0, v1, v2);
	}

	if ((char *)ctx->primMem->cursor + 0x40 >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	gte_dpct();

	// NOTE(aalhendi): Source-backs generated-split use of retail 0x8006d670:
	// same ghost primitive packet, but generated vertices supply SXY and UV.
	mask = (struct RenderBucketGhostMaskPacket *)ctx->primMem->cursor;
	mask->drawMode = 0xe1000a40;
	mask->pad = 0;
	mask->colorAndCode = RenderBucket_Scratch()->primitiveState.split.fadeColor.word;
	mask->xy0 = v0->sxy;
	mask->xy1 = v1->sxy;
	mask->xy2 = v2->sxy;

	if (tex == 0)
	{
		struct RenderBucketGhostFlatPacket *packet = (struct RenderBucketGhostFlatPacket *)mask;

		packet->drawMode = 0xe1000a20;
		packet->pad = 0;
		packet->body.color0AndCode = 0x32000000 | (u32)MFC2(20);
		packet->body.xy0 = v0->sxy;
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = v1->sxy;
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = v2->sxy;

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0e000000);
		ctx->primMem->cursor = packet + 1;
	}
	else
	{
		struct RenderBucketGhostTexturedPacket *packet = (struct RenderBucketGhostTexturedPacket *)mask;
		u32 texWord0 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET), v0->uv);
		u32 texWord1 =
		    RenderBucket_TextureWordWithSplitUv((RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET) & ~0x00600000U) | 0x00200000U, v1->uv);
		u32 texWord2 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv);

		packet->body.color0AndCode = 0x36000000 | (u32)MFC2(20);
		packet->body.xy0 = v0->sxy;
		packet->body.uv0 = texWord0;
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = v1->sxy;
		packet->body.uv1 = texWord1;
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = v2->sxy;
		packet->body.uv2 = texWord2;

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0f000000);
		ctx->primMem->cursor = packet + 1;
	}

	return 0;
}

static int RenderBucket_DrawSplitPrimitiveKeyRelicTokenAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                               int depthMac0, const struct RenderBucketSplitVertex *v0,
                                                               const struct RenderBucketSplitVertex *v1, const struct RenderBucketSplitVertex *v2)
{
	u32 *otEntry;
	int signedTest;
	u32 texWord0;
	u32 texWord1;
	u32 texWord2;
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

	RenderBucket_LoadSplitProjectedRegs(v0, v1, v2);
	gte_nclip();
	signedTest = MFC2_S(24) ^ ((s16)ctx->idpp->instFlags ^ (int)(command << 2));
	if (signedTest < 0)
	{
		otEntry++;
	}

	texWord0 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET), v0->uv);
	texWord1 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET), v1->uv);
	texWord2 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv);

	codeWord = 0x24000000;
	tpageMask = 0x00600000;
	if (((texWord1 & 0x00600000U) == 0) && (signedTest >= 0))
	{
		codeWord = 0x26000000;
		tpageMask = 0x00200000;
	}

	// NOTE(aalhendi): Source-backs generated-split use of retail 0x8006ae90:
	// same flat textured writer, with generated SXY/UV and generated color.
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | RenderBucket_LightFlatTextureColor(v0->color, signedTest));
	RenderBucket_WriteSplitFT3(p, v0, v1, v2, texWord0, texWord1 | tpageMask, texWord2);

	RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
	ctx->primMem->cursor = (char *)p + 0x20;
	return 0;
}

static int RenderBucket_DrawSplitPrimitiveLitTextureAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                            int depthMac0, const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                            const struct RenderBucketSplitVertex *v2)
{
	u32 *otEntry;
	int signedTest;
	u32 texWord0;
	u32 texWord1;
	u32 texWord2;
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

	RenderBucket_LoadSplitProjectedRegs(v0, v1, v2);
	gte_nclip();
	signedTest = MFC2_S(24) ^ ((s16)ctx->idpp->instFlags ^ (int)(command << 2));
	if (signedTest < 0)
	{
		otEntry++;
	}

	texWord0 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET), v0->uv);
	texWord1 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET), v1->uv);
	texWord2 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv);

	if ((texWord1 & 0x00600000U) != 0)
	{
		u32 otSide = RenderBucket_OTAddress(otEntry) << 3;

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

	// NOTE(aalhendi): Source-backs generated-split use of retail 0x8006c778:
	// same side-dependent flat textured writer with generated SXY/UV/color.
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | RenderBucket_LightFlatTextureColor(v0->color, signedTest));
	RenderBucket_WriteSplitFT3(p, v0, v1, v2, texWord0, texWord1 | tpageMask, texWord2);

	RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
	ctx->primMem->cursor = (char *)p + 0x20;
	return 0;
}

static int RenderBucket_DrawSplitPrimitiveAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0,
                                                  const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                  const struct RenderBucketSplitVertex *v2)
{
	u32 prim = (u32)(u32)ctx->inst->funcPtr[1];

	if (prim == RB_RETAIL_INST_PRIM_NORMAL || prim == RB_RETAIL_INST_PRIM_SELECT_RANGE || prim == RB_RETAIL_INST_PRIM_DEPTH_FADE ||
	    prim == RB_RETAIL_INST_PRIM_CLAMP_DEPTH)
	{
		RenderBucket_StoreWriterInputs(ctx, tex, activeRange, depthMac0);
	}

	// NOTE(aalhendi): Retail tail-calls Instance+0x60 from the generated split
	// helpers. Native only claims the labels whose generated-UV ABI is modeled.
	if (RenderBucket_SplitPrimitiveWriterSupported(ctx) == 0)
	{
		return 0;
	}

	if (prim == RB_RETAIL_INST_PRIM_DEPTH_FADE)
	{
		return RenderBucket_DrawSplitPrimitiveDepthFadeAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
	}

	if (prim == RB_RETAIL_INST_PRIM_KEY_TOKEN)
	{
		return RenderBucket_DrawSplitPrimitiveKeyRelicTokenAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
	}

	if (prim == RB_RETAIL_INST_PRIM_CLAMP_DEPTH)
	{
		return RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(ctx, command, tex, RenderBucket_GetClampedOTEntry(ctx, activeRange, depthMac0), v0, v1, v2);
	}

	if (prim == RB_RETAIL_INST_PRIM_LIT_TEXTURE)
	{
		return RenderBucket_DrawSplitPrimitiveLitTextureAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
	}

	if (prim == RB_RETAIL_INST_PRIM_GHOST)
	{
		return RenderBucket_DrawSplitPrimitiveGhostAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
	}

	return RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(ctx, command, tex, RenderBucket_GetNormalOTEntry(activeRange, depthMac0), v0, v1, v2);
}

static void RenderBucket_BuildDepthSplitIntersection(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                                     const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to, int hasTexture)
{
	dst->z = (u32)ctx->splitPlane;
	RenderBucket_SplitInterpolateVertex(dst, from, to, hasTexture);
	// NOTE(aalhendi): Depth intersections use the shared depth-only RTPT tail.
}

static int RenderBucket_SelectDepthSplitHelperRange(struct RenderBucketDrawContext *ctx, u32 command, int helperRange)
{
	if ((u32)(u32)ctx->inst->funcPtr[1] == RB_RETAIL_INST_PRIM_SELECT_RANGE)
	{
		return RenderBucket_SelectPrimitiveActiveRange(ctx, command);
	}

	return helperRange;
}

// NOTE(aalhendi): Depth and water records overlap Execute scratch. Preserve
// byte/halfword stores and unrelated high bytes, not complete structs.
static void RenderBucket_ScratchStoreHalf(int offset, u16 value)
{
	memcpy((u8 *)RenderBucket_Scratch() + offset, &value, sizeof(value));
}

static void RenderBucket_ScratchStoreWord(int offset, u32 value)
{
	RenderBucket_WritePackedWord((u8 *)RenderBucket_Scratch() + offset, value);
}

static void RenderBucket_DepthStoreIntersection(int offset, const struct RenderBucketSplitVertex *v, int hasTexture)
{
	u8 *raw = (u8 *)RenderBucket_Scratch() + offset;
	RenderBucket_WritePackedWord(raw, v->xy);
	raw[8] = (u8)v->color;
	raw[9] = (u8)(v->color >> 8);
	raw[10] = (u8)(v->color >> 16);
	if (hasTexture != 0)
	{
		RenderBucket_ScratchStoreHalf(offset + 12, v->uv);
	}
}

static void RenderBucket_DepthProjectIntersections(struct RenderBucketSplitVertex *first, struct RenderBucketSplitVertex *second)
{
	// Retail retains V0 from the original RTPT and loads F0 into V1, D8
	// into V2. Separate RTPS calls leave a different V/IR/MAC state.
	MTC2(second->xy, 2);
	MTC2(second->z, 3);
	MTC2(first->xy, 4);
	MTC2(first->z, 5);
	gte_rtpt();
	second->sxy = MFC2(13);
	second->sz = MFC2(18);
	first->sxy = MFC2(14);
	first->sz = MFC2(19);
	RenderBucket_ScratchStoreWord(0x100, second->sxy);
	RenderBucket_ScratchStoreWord(0x104, second->sz);
	RenderBucket_ScratchStoreWord(0xe8, first->sxy);
	RenderBucket_ScratchStoreWord(0xec, first->sz);
}

static int RenderBucket_DrawDepthSplitCandidate(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0,
                                                const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2, int guardDist)
{
	// Both reuse tails update only the first two FIFO/UV slots. The third
	// slot is the first intersection projected by the preceding RTPT.
	RenderBucket_ScratchStoreWord(0x38, (u32)activeRange);
	MTC2(v0->sxy, 12);
	MTC2(v0->sz, 17);
	MTC2(v1->sxy, 13);
	MTC2(v1->sz, 18);
	if (tex != 0 && (u32)tex == (u32)((u8 *)RenderBucket_Scratch() + 0x60))
	{
		RenderBucket_ScratchStoreHalf(0x60, v0->uv);
		RenderBucket_ScratchStoreHalf(0x64, v1->uv);
	}
	if (guardDist >= 0)
	{
		return 0;
	}

	activeRange = RenderBucket_SelectDepthSplitHelperRange(ctx, command, activeRange);
	return RenderBucket_DrawSplitPrimitiveAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
}

static int RenderBucket_DrawSplitClipped(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	const struct RenderBucketSplitVertex *a;
	const struct RenderBucketSplitVertex *b;
	const struct RenderBucketSplitVertex *c;
	const struct RenderBucketSplitVertex *fromFirst;
	const struct RenderBucketSplitVertex *toFirst;
	const struct RenderBucketSplitVertex *fromSecond;
	const struct RenderBucketSplitVertex *toSecond;
	const struct RenderBucketSplitVertex *v0[3];
	const struct RenderBucketSplitVertex *v1[3];
	int guards[3];
	struct RenderBucketProjectedRegs savedRegs;
	struct RenderBucketSplitVertex originals[3];
	struct RenderBucketSplitVertex first;
	struct RenderBucketSplitVertex second;
	struct TextureLayout *generatedTex = 0;
	int primaryRange;
	int secondaryRange;
	int signMask = 0;
	int result = 0;
	int i;

	RenderBucket_AssignSplitUvs(ctx, tex);
	RenderBucket_StoreProjectedRegs(&savedRegs);
	// NormalAlt's fixed continuation is the native saved-return ABI input.
	RenderBucket_ScratchStoreWord(0x84, 0x8006a7f4U);
	// Color-only commands change live rolling colors without rewriting the
	// packed split vertices. The clipping family consumes t6/t7/s0.
	originals[0] = ctx->tempSplit[1];
	originals[1] = ctx->tempSplit[2];
	originals[2] = ctx->tempSplit[3];
	originals[0].color = (u32)ctx->tempColor[1];
	originals[1].color = (u32)ctx->tempColor[2];
	originals[2].color = (u32)ctx->tempColor[3];
	a = &originals[0];
	b = &originals[1];
	c = &originals[2];
	if (a->splitDist < 0)
		signMask |= 1;
	if (b->splitDist < 0)
		signMask |= 2;
	if (c->splitDist < 0)
		signMask |= 4;
	if (signMask == 0)
	{
		return 0;
	}
	RenderBucket_ScratchStoreWord(0x98, a->color);
	RenderBucket_ScratchStoreWord(0xb0, b->color);
	RenderBucket_ScratchStoreWord(0xc8, c->color);
	if (signMask == 7)
	{
		RenderBucket_ScratchStoreWord(0x38, (u32)ctx->idpp->otRangeNormal);
		return RenderBucket_DrawSplitPrimitiveAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0, a, b, c);
	}

	RenderBucket_ScratchStoreWord(0xa0, a->sxy);
	RenderBucket_ScratchStoreWord(0xa4, a->sz);
	RenderBucket_ScratchStoreWord(0xb8, b->sxy);
	RenderBucket_ScratchStoreWord(0xbc, b->sz);
	RenderBucket_ScratchStoreWord(0xd0, c->sxy);
	RenderBucket_ScratchStoreWord(0xd4, c->sz);
	RenderBucket_ScratchStoreWord(0x54, (u32)tex);
	if (tex != 0)
	{
		RenderBucket_ScratchStoreWord(0x60, RenderBucket_ReadTextureWord(tex, 0));
		RenderBucket_ScratchStoreWord(0x64, RenderBucket_ReadTextureWord(tex, 4));
		RenderBucket_ScratchStoreWord(0x68, RenderBucket_ReadTextureWord(tex, 8));
		RenderBucket_ScratchStoreHalf(0x9c, a->uv);
		RenderBucket_ScratchStoreHalf(0xb4, b->uv);
		RenderBucket_ScratchStoreHalf(0xcc, c->uv);
		generatedTex = (struct TextureLayout *)((u8 *)RenderBucket_Scratch() + 0x60);
	}
	RenderBucket_ScratchStoreWord(0x50, (u32)generatedTex);
	memcpy(&first, (u8 *)RenderBucket_Scratch() + 0xd8, sizeof(first));
	memcpy(&second, (u8 *)RenderBucket_Scratch() + 0xf0, sizeof(second));
	if (signMask == 1 || signMask == 6)
	{
		fromFirst = a;
		toFirst = b;
		fromSecond = a;
		toSecond = c;
		v0[0] = c;
		v1[0] = &second;
		guards[0] = c->splitDist;
		v0[1] = b;
		v1[1] = c;
		guards[1] = b->splitDist;
		v0[2] = &second;
		v1[2] = a;
		guards[2] = a->splitDist;
		primaryRange = signMask == 6 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	else if (signMask == 2 || signMask == 5)
	{
		fromFirst = a;
		toFirst = b;
		fromSecond = c;
		toSecond = b;
		v0[0] = c;
		v1[0] = a;
		guards[0] = a->splitDist;
		v0[1] = &second;
		v1[1] = c;
		guards[1] = c->splitDist;
		v0[2] = b;
		v1[2] = &second;
		guards[2] = b->splitDist;
		primaryRange = signMask == 5 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	else
	{
		fromFirst = a;
		toFirst = c;
		fromSecond = b;
		toSecond = c;
		v0[0] = b;
		v1[0] = &second;
		guards[0] = b->splitDist;
		v0[1] = a;
		v1[1] = b;
		guards[1] = a->splitDist;
		v0[2] = &second;
		v1[2] = c;
		guards[2] = c->splitDist;
		primaryRange = signMask == 3 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	secondaryRange = primaryRange == ctx->idpp->otRangeNormal ? ctx->idpp->otRangeSecondary : ctx->idpp->otRangeNormal;
	RenderBucket_BuildDepthSplitIntersection(ctx, &first, fromFirst, toFirst, tex != 0);
	RenderBucket_BuildDepthSplitIntersection(ctx, &second, fromSecond, toSecond, tex != 0);
	RenderBucket_DepthStoreIntersection(0xd8, &first, tex != 0);
	RenderBucket_DepthStoreIntersection(0xf0, &second, tex != 0);
	RenderBucket_DepthProjectIntersections(&first, &second);
	if (generatedTex != 0)
	{
		RenderBucket_ScratchStoreHalf(0x68, first.uv);
	}
	for (i = 0; i < 3; i++)
	{
		result = RenderBucket_DrawDepthSplitCandidate(ctx, command, generatedTex, i == 2 ? secondaryRange : primaryRange, depthMac0, v0[i], v1[i], &first,
		                                              guards[i]);
		if (result < 0)
			break;
	}
	RenderBucket_ScratchStoreWord(0x50, (u32)tex);
	return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, result);
}

static void RenderBucket_BuildWaterSplitIntersection(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                                     const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to, int hasTexture)
{
	// NOTE(aalhendi): Water projects both generated records in one RTPT tail.
	RenderBucket_WaterSplitInterpolateVertex(ctx, dst, from, to, hasTexture, ctx->idpp->splitLine);
}

static int RenderBucket_SelectWaterSplitHelperRange(struct RenderBucketDrawContext *ctx, u32 command, int helperRange)
{
	if ((u32)(u32)ctx->inst->funcPtr[1] == RB_RETAIL_INST_PRIM_SELECT_RANGE)
	{
		return RenderBucket_SelectPrimitiveActiveRange(ctx, command);
	}

	return helperRange;
}

static u32 RenderBucket_WaterSplitShiftMaskColor(struct RenderBucketDrawContext *ctx, u32 color)
{
	return (color >> (ctx->inst->specLightX & 31)) & ctx->inst->reflectionRGBA;
}

static u32 RenderBucket_WaterSplitDimColor(u32 color)
{
	u32 half = (color >> 1) & 0x007f7f7f;
	u32 quarter = (half >> 1) & 0x007f7f7f;

	return half + quarter;
}

static u32 RenderBucket_WaterSplitOffsetSxyX(u32 sxy)
{
	return (sxy & 0xffff0000) | ((u16)((sxy & 0xffff) + 3));
}

static int RenderBucket_ApplyWaterSplitSideSelector(struct RenderBucketDrawContext *ctx, int guardDist, struct RenderBucketSplitVertex *v0,
                                                    struct RenderBucketSplitVertex *v1, struct RenderBucketSplitVertex *v2)
{
	int selector;

	// NOTE(aalhendi): Maps retail side-selector labels 0x8006d55c-0x8006d5b8.
	switch ((u32)(u32)ctx->inst->funcPtr[2])
	{
	case RB_RETAIL_INST_FUNC2_SPLIT_BOTH_MASK:
		if (guardDist >= 0)
		{
			v0->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v0->color);
			v1->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v1->color);
			v2->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v2->color);
		}
		return 1;

	case RB_RETAIL_INST_FUNC2_SPLIT_NEGATIVE:
		if (guardDist >= 0)
		{
			return 0;
		}

		// NOTE(aalhendi): Retail 0x8006d588 also checks scratch[0x108],
		// which reflection toggles per pass.
		if (ctx->waterSplitSide >= 0)
		{
			v0->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v0->color);
			v1->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v1->color);
			v2->color = RenderBucket_WaterSplitShiftMaskColor(ctx, v2->color);
		}
		return 1;

	case RB_RETAIL_INST_FUNC2_SPLIT_XOR:
		return (guardDist ^ ctx->inst->specLightX) >= 0;

	case RB_RETAIL_INST_FUNC2_SPLIT_DIM_XOR:
		selector = guardDist ^ ctx->inst->specLightX;
		if (selector >= 0)
		{
			v0->color = RenderBucket_WaterSplitDimColor(v0->color);
			v1->color = RenderBucket_WaterSplitDimColor(v1->color);
			v2->color = RenderBucket_WaterSplitDimColor(v2->color);
			v0->sxy = RenderBucket_WaterSplitOffsetSxyX(v0->sxy);
			v1->sxy = RenderBucket_WaterSplitOffsetSxyX(v1->sxy);
			v2->sxy = RenderBucket_WaterSplitOffsetSxyX(v2->sxy);
		}
		return 1;
	}

	return guardDist < 0;
}

static void RenderBucket_WaterStoreIntersection(int offset, struct RenderBucketSplitVertex *v, int hasTexture)
{
	u8 *raw = (u8 *)RenderBucket_Scratch() + offset;
	RenderBucket_ScratchStoreHalf(offset, (u16)v->xy);
	RenderBucket_ScratchStoreWord(offset + 4, v->z);
	raw[8] = (u8)v->color;
	raw[9] = (u8)(v->color >> 8);
	raw[10] = (u8)(v->color >> 16);
	if (hasTexture != 0)
		RenderBucket_ScratchStoreHalf(offset + 12, v->uv);
	v->xy = RenderBucket_ReadPackedWord(raw);
	v->color = RenderBucket_ReadPackedWord(raw + 8);
}

static void RenderBucket_WaterProjectIntersections(struct RenderBucketSplitVertex *first, struct RenderBucketSplitVertex *second)
{
	// NOTE(aalhendi): Retail retains original V0, loads F0 into V1 and
	// D8 into V2, then executes RTPT. Separate RTPS changes V/IR/MAC/SZ0.
	MTC2(second->xy, 2);
	MTC2(second->z, 3);
	MTC2(first->xy, 4);
	MTC2(first->z, 5);
	gte_rtpt();
	second->sxy = MFC2(13);
	second->sz = MFC2(18);
	first->sxy = MFC2(14);
	first->sz = MFC2(19);
	RenderBucket_ScratchStoreWord(0xe8, first->sxy);
	RenderBucket_ScratchStoreWord(0xec, first->sz);
	RenderBucket_ScratchStoreWord(0x100, second->sxy);
	RenderBucket_ScratchStoreWord(0x104, second->sz);
}

static int RenderBucket_DrawWaterSplitCandidate(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0,
                                                const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2, int guardDist)
{
	// NOTE(aalhendi): Candidate tails reload only the first two FIFO slots.
	// A DIM selector can shift SXY2; the next candidate inherits that live lane.
	MTC2(v0->sxy, 12);
	MTC2(v0->sz, 17);
	MTC2(v1->sxy, 13);
	MTC2(v1->sz, 18);
	RenderBucket_ScratchStoreWord(0x38, (u32)activeRange);
	if (tex != 0 && (u32)tex == (u32)((u8 *)RenderBucket_Scratch() + 0x60))
	{
		RenderBucket_ScratchStoreHalf(0x60, v0->uv);
		RenderBucket_ScratchStoreHalf(0x64, v1->uv);
	}
	struct RenderBucketSplitVertex out0 = *v0;
	struct RenderBucketSplitVertex out1 = *v1;
	struct RenderBucketSplitVertex out2 = *v2;
	out2.sxy = MFC2(14);
	out2.sz = MFC2(19);

	if (RenderBucket_ApplyWaterSplitSideSelector(ctx, guardDist, &out0, &out1, &out2) == 0)
	{
		return 0;
	}

	if ((u32)ctx->inst->funcPtr[2] == RB_RETAIL_INST_FUNC2_SPLIT_DIM_XOR && (guardDist ^ ctx->inst->specLightX) >= 0)
	{
		MTC2(out0.sxy, 12);
		MTC2(out1.sxy, 13);
		MTC2(out2.sxy, 14);
	}

	activeRange = RenderBucket_SelectWaterSplitHelperRange(ctx, command, activeRange);
	return RenderBucket_DrawSplitPrimitiveAtRange(ctx, command, tex, activeRange, depthMac0, &out0, &out1, &out2);
}

static int RenderBucket_DrawWaterSplitClipped(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	const struct RenderBucketSplitVertex *a;
	const struct RenderBucketSplitVertex *b;
	const struct RenderBucketSplitVertex *c;
	const struct RenderBucketSplitVertex *fromFirst;
	const struct RenderBucketSplitVertex *toFirst;
	const struct RenderBucketSplitVertex *fromSecond;
	const struct RenderBucketSplitVertex *toSecond;
	const struct RenderBucketSplitVertex *v0[3];
	const struct RenderBucketSplitVertex *v1[3];
	int guards[3];
	struct RenderBucketProjectedRegs savedRegs;
	struct RenderBucketSplitVertex originals[3];
	struct RenderBucketSplitVertex first;
	struct RenderBucketSplitVertex second;
	struct TextureLayout *generatedTex = 0;
	int primaryRange;
	int secondaryRange;
	int signMask = 0;
	int result = 0;
	int i;

	RenderBucket_AssignSplitUvs(ctx, tex);
	RenderBucket_StoreProjectedRegs(&savedRegs);
	// NOTE(aalhendi): Split's application return is the native saved-return ABI input.
	RenderBucket_ScratchStoreWord(0x84, 0x8006b15cU);
	// Color-only commands change live rolling colors without rewriting the
	// packed split vertices. The clipping family consumes t6/t7/s0.
	originals[0] = ctx->tempSplit[1];
	originals[1] = ctx->tempSplit[2];
	originals[2] = ctx->tempSplit[3];
	originals[0].color = (u32)ctx->tempColor[1];
	originals[1].color = (u32)ctx->tempColor[2];
	originals[2].color = (u32)ctx->tempColor[3];
	a = &originals[0];
	b = &originals[1];
	c = &originals[2];
	if (a->splitDist < 0)
		signMask |= 1;
	if (b->splitDist < 0)
		signMask |= 2;
	if (c->splitDist < 0)
		signMask |= 4;

	RenderBucket_ScratchStoreWord(0x98, a->color);
	RenderBucket_ScratchStoreWord(0xb0, b->color);
	RenderBucket_ScratchStoreWord(0xc8, c->color);
	if (signMask == 0 || signMask == 7)
	{
		return RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, signMask == 7 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary, depthMac0, a, b,
		                                            c, a->splitDist);
	}

	RenderBucket_ScratchStoreWord(0xa0, a->sxy);
	RenderBucket_ScratchStoreWord(0xa4, a->sz);
	RenderBucket_ScratchStoreWord(0xb8, b->sxy);
	RenderBucket_ScratchStoreWord(0xbc, b->sz);
	RenderBucket_ScratchStoreWord(0xd0, c->sxy);
	RenderBucket_ScratchStoreWord(0xd4, c->sz);
	RenderBucket_ScratchStoreWord(0x54, (u32)tex);
	if (tex != 0)
	{
		RenderBucket_ScratchStoreWord(0x60, RenderBucket_ReadTextureWord(tex, 0));
		RenderBucket_ScratchStoreWord(0x64, RenderBucket_ReadTextureWord(tex, 4));
		RenderBucket_ScratchStoreWord(0x68, RenderBucket_ReadTextureWord(tex, 8));
		RenderBucket_ScratchStoreHalf(0x9c, a->uv);
		RenderBucket_ScratchStoreHalf(0xb4, b->uv);
		RenderBucket_ScratchStoreHalf(0xcc, c->uv);
		generatedTex = (struct TextureLayout *)((u8 *)RenderBucket_Scratch() + 0x60);
	}
	RenderBucket_ScratchStoreWord(0x50, (u32)generatedTex);
	memcpy(&first, (u8 *)RenderBucket_Scratch() + 0xd8, sizeof(first));
	memcpy(&second, (u8 *)RenderBucket_Scratch() + 0xf0, sizeof(second));
	if (signMask == 1 || signMask == 6)
	{
		fromFirst = a;
		toFirst = b;
		fromSecond = a;
		toSecond = c;
		v0[0] = c;
		v1[0] = &second;
		guards[0] = c->splitDist;
		v0[1] = b;
		v1[1] = c;
		guards[1] = b->splitDist;
		v0[2] = &second;
		v1[2] = a;
		guards[2] = a->splitDist;
		primaryRange = signMask == 6 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	else if (signMask == 2 || signMask == 5)
	{
		fromFirst = a;
		toFirst = b;
		fromSecond = c;
		toSecond = b;
		v0[0] = c;
		v1[0] = a;
		guards[0] = a->splitDist;
		v0[1] = &second;
		v1[1] = c;
		guards[1] = c->splitDist;
		v0[2] = b;
		v1[2] = &second;
		guards[2] = b->splitDist;
		primaryRange = signMask == 5 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	else
	{
		fromFirst = a;
		toFirst = c;
		fromSecond = b;
		toSecond = c;
		v0[0] = b;
		v1[0] = &second;
		guards[0] = b->splitDist;
		v0[1] = a;
		v1[1] = b;
		guards[1] = a->splitDist;
		v0[2] = &second;
		v1[2] = c;
		guards[2] = c->splitDist;
		primaryRange = signMask == 3 ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;
	}
	secondaryRange = primaryRange == ctx->idpp->otRangeNormal ? ctx->idpp->otRangeSecondary : ctx->idpp->otRangeNormal;
	RenderBucket_BuildWaterSplitIntersection(ctx, &first, fromFirst, toFirst, tex != 0);
	RenderBucket_BuildWaterSplitIntersection(ctx, &second, fromSecond, toSecond, tex != 0);
	RenderBucket_WaterStoreIntersection(0xd8, &first, tex != 0);
	RenderBucket_WaterStoreIntersection(0xf0, &second, tex != 0);
	RenderBucket_ScratchStoreWord(0x88, signMask == 1 || signMask == 6 ? 0x8006d12cU : signMask == 2 || signMask == 5 ? 0x8006d17cU : 0x8006d1ccU);
	RenderBucket_WaterProjectIntersections(&first, &second);
	if (generatedTex != 0)
	{
		RenderBucket_ScratchStoreHalf(0x68, first.uv);
	}
	for (i = 0; i < 3; i++)
	{
		result = RenderBucket_DrawWaterSplitCandidate(ctx, command, generatedTex, i == 2 ? secondaryRange : primaryRange, depthMac0, v0[i], v1[i], &first,
		                                              guards[i]);
		if (result < 0)
			break;
	}
	RenderBucket_ScratchStoreWord(0x50, (u32)tex);
	return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, result);
}
