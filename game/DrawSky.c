#include <common.h>
#include "RenderLevel/ProjectedEffects.h"

struct DrawSkyContext
{
	struct EffectView view;
	const struct ShortVertex *verts;
	u32 *ot;
	u32 screenBounds;
	const u8 *primGuardEnd;
};

struct DrawSkyScratch
{
	u32 baseFaceOffset;
	u32 baseCountOffset;
};

CTR_STATIC_ASSERT(sizeof(struct DrawSkyScratch) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct DrawSkyScratch, baseFaceOffset) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct DrawSkyScratch, baseCountOffset) == 0x4);

static u32 DrawSky_ReadWord(const void *base, int offset)
{
	return *(const u32 *)(const void *)((const char *)base + offset);
}

static int DrawSky_IsVisible(u32 gteFlag, u32 sxy0, u32 sxy1, u32 sxy2, u32 screenBounds)
{
	u32 overlap;
	u32 bounds;

	if (((gteFlag << 13) >> 29) != 0)
	{
		return 0;
	}

	overlap = sxy0 & sxy1 & sxy2;
	bounds = ~((sxy0 - screenBounds) | (sxy1 - screenBounds) | (sxy2 - screenBounds)) | overlap;
	if ((s32)bounds < 0)
	{
		return 0;
	}

	return (s32)(bounds << 16) >= 0;
}

static void DrawSky_LoadFaceVertices(struct DrawSkyContext *ctx, const struct SkyboxFace *face)
{
	const char *verts = (const char *)ctx->verts;
	const struct ShortVertex *a = (const struct ShortVertex *)(const void *)(verts + face->A);
	const struct ShortVertex *b = (const struct ShortVertex *)(const void *)(verts + face->B);
	const struct ShortVertex *c = (const struct ShortVertex *)(const void *)(verts + face->C);

	MTC2(DrawSky_ReadWord(&a->Position, 0x0), 0);
	MTC2(DrawSky_ReadWord(&a->Position, 0x4), 1);
	MTC2(DrawSky_ReadWord(&a->Color, 0x0), 20);

	MTC2(DrawSky_ReadWord(&b->Position, 0x0), 2);
	MTC2(DrawSky_ReadWord(&b->Position, 0x4), 3);
	MTC2(DrawSky_ReadWord(&b->Color, 0x0), 21);

	MTC2(DrawSky_ReadWord(&c->Position, 0x0), 4);
	MTC2(DrawSky_ReadWord(&c->Position, 0x4), 5);
	MTC2(DrawSky_ReadWord(&c->Color, 0x0), 22);
}

static void DrawSky_EmitPrimitive(u32 **primCursor, u32 *ot)
{
	POLY_G3 *poly = (POLY_G3 *)*primCursor;

	CtrGpu_WriteColorCode(&poly->r0, MFC2(20));
	CtrGpu_WritePackedXY(&poly->x0, MFC2(12));
	CtrGpu_WriteColorCode(&poly->r1, MFC2(21));
	CtrGpu_WritePackedXY(&poly->x1, MFC2(13));
	CtrGpu_WriteColorCode(&poly->r2, MFC2(22));
	CtrGpu_WritePackedXY(&poly->x2, MFC2(14));
	CtrGpu_SubmitPacket(ot, poly, 0x06000000);

	*primCursor = (u32 *)(poly + 1);
}

static u32 *DrawSky_Piece(struct Skybox *skybox, struct DrawSkyContext *ctx, int faceIndex, int countIndex, u32 *prim)
{
	u32 numFaces = (u16)skybox->numFaces[countIndex];
	const struct SkyboxFace *face = skybox->ptrFaces[faceIndex];

	if (numFaces == 0)
	{
		return prim;
	}

	for (u32 i = 0; i < numFaces; i++, face++)
	{
		// Custom skies can exceed retail's per-level primitive budget. Stop before
		// projecting more faces once no complete packet fits (CTR Archipelago).
		size_t bytes = g_config.renderer == RENDERER_NATIVE ? (NATIVE_SKY_TRI_WORDS + 1) * sizeof(u32) : sizeof(POLY_G3);
		if (!ProjectedEffects_HasRoom(prim, ctx->primGuardEnd, bytes))
		{
			break;
		}
		u32 *ot = (u32 *)(void *)((char *)ctx->ot + (s16)face->D);
		u32 sxy0;
		u32 sxy1;
		u32 sxy2;
		u32 gteFlag;

		if (g_config.renderer == RENDERER_NATIVE)
		{
			const int offsets[] = {face->A, face->B, face->C};
			struct NativeEffectPoint points[3];
			u32 xy[3], colors[3];
			gteFlag = 0;
			for (int k = 0; k < 3; k++)
			{
				const struct ShortVertex *vertex = (const void *)((const char *)ctx->verts + offsets[k]);
				const NativeProjectionVertex v = EffectView_Project(&ctx->view, DrawSky_ReadWord(&vertex->Position, 0),
				                                                    (s16)DrawSky_ReadWord(&vertex->Position, 4), &gteFlag);
				xy[k] = v.value;
				colors[k] = DrawSky_ReadWord(&vertex->Color, 0);
				points[k] = (struct NativeEffectPoint){v.x, v.y};
			}
			if (DrawSky_IsVisible(gteFlag, xy[0], xy[1], xy[2], ctx->screenBounds))
			{
				const unsigned flags = NATIVE_SKY_GRADIENT | ((colors[0] >> 24) & NATIVE_SKY_BLEND);
				prim = ProjectedEffects_Sky(prim, ctx->primGuardEnd, ot, xy, colors, flags, points);
			}
			continue;
		}
		DrawSky_LoadFaceVertices(ctx, face);
		gte_rtpt_b();

		sxy0 = MFC2(12);
		gteFlag = CFC2(31);
		sxy1 = MFC2(13);
		sxy2 = MFC2(14);

		if (DrawSky_IsVisible(gteFlag, sxy0, sxy1, sxy2, ctx->screenBounds))
		{
			DrawSky_EmitPrimitive(&prim, ot);
		}
	}

	return prim;
}

void DrawSky_Full(void *skybox, struct PushBuffer *pb, struct PrimMem *primMem)
{
	struct Skybox *sky = skybox;
	u32 *prim = (u32 *)primMem->cursor;

	// NOTE(aalhendi): PSX-backfeed blocker: retail saves/restores ra and s0-s2 in scratchpad 0x00-0x0c.
	// Native C relies on the host ABI because the only retail data temporaries live in 0x10 and 0x14 and are explicit below.
	if (sky != NULL)
	{
		struct DrawSkyScratch *scratch = CTR_SCRATCHPAD_PTR(struct DrawSkyScratch, 0x10);
		struct DrawSkyContext ctx;
		u32 baseFaceOffset;
		u32 baseCountOffset;
		int faceIndex;
		int countIndex;

		ctx.view = EffectView_Begin(pb);
		ctx.view.camera = NULL;
		if (g_config.renderer != RENDERER_NATIVE)
		{
			CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x00), 0);
			CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x04), 1);
			CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x08), 2);
			CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x0c), 3);
			CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x10), 4);
			CTC2(0, 5);
			CTC2(0, 6);
			CTC2(0, 7);
		}

		baseFaceOffset = ((DrawSky_ReadWord(pb, 0x08) + 0x500) >> 7) & 0x1c;
		baseCountOffset = (baseFaceOffset >> 1) & 0xe;

		scratch->baseFaceOffset = baseFaceOffset;
		scratch->baseCountOffset = baseCountOffset;

		ctx.verts = sky->ptrVertex;
		ctx.ot = &pb->ptrOT[0x3ff];
		ctx.screenBounds = DrawSky_ReadWord(pb, 0x20);
		ctx.primGuardEnd = primMem->guardEnd;

		faceIndex = (int)(baseFaceOffset >> 2);
		countIndex = (int)(baseCountOffset >> 1);
		prim = DrawSky_Piece(sky, &ctx, faceIndex, countIndex, prim);

		baseFaceOffset = (baseFaceOffset + 4) & 0x1c;
		baseCountOffset = (baseCountOffset + 2) & 0xe;
		faceIndex = (int)(baseFaceOffset >> 2);
		countIndex = (int)(baseCountOffset >> 1);
		prim = DrawSky_Piece(sky, &ctx, faceIndex, countIndex, prim);

		baseFaceOffset = (scratch->baseFaceOffset - 4) & 0x1c;
		baseCountOffset = (scratch->baseCountOffset - 2) & 0xe;
		faceIndex = (int)(baseFaceOffset >> 2);
		countIndex = (int)(baseCountOffset >> 1);
		prim = DrawSky_Piece(sky, &ctx, faceIndex, countIndex, prim);

		baseFaceOffset = (scratch->baseFaceOffset - 8) & 0x1c;
		baseCountOffset = (scratch->baseCountOffset - 4) & 0xe;
		faceIndex = (int)(baseFaceOffset >> 2);
		countIndex = (int)(baseCountOffset >> 1);
		prim = DrawSky_Piece(sky, &ctx, faceIndex, countIndex, prim);
	}

	primMem->cursor = prim;
}
