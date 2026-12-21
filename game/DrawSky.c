#include <common.h>
#include "RenderLevel/ProjectedEffects.h"

struct DrawSkyContext
{
	const struct PushBuffer *pb;
	const struct ShortVertex *verts;
	u32 *ot;
	u32 screenBounds;
	const u8 *primGuardEnd;
};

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

struct SkyPoint
{
	double x, y, z;
	u32 color;
};

static struct SkyPoint DrawSky_Intersect(struct SkyPoint a, struct SkyPoint b)
{
	const double t = (1 - a.z) / (b.z - a.z);
	struct SkyPoint p = {a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), 1, 0};
	for (int shift = 0; shift < 24; shift += 8)
	{
		const int start = (u8)(a.color >> shift);
		const int end = (u8)(b.color >> shift);
		p.color |= (u32)(start + t * (end - start) + 0.5) << shift;
	}
	return p;
}

// Sky vertices are directions. Clip only at positive depth, before dividing.
// The GPU clips the projected polygon to the viewport.
static int DrawSky_Clip(const struct SkyPoint input[3], struct SkyPoint output[4])
{
	int count = 0;
	struct SkyPoint a = input[2];
	for (int i = 0; i < 3; i++)
	{
		const struct SkyPoint b = input[i];
		if ((a.z < 1 && b.z > 1) || (a.z > 1 && b.z < 1))
		{
			output[count++] = DrawSky_Intersect(a, b);
		}
		if (b.z >= 1)
		{
			output[count++] = b;
		}
		a = b;
	}
	return count;
}

static u32 *DrawSky_NativeFace(const struct DrawSkyContext *ctx, const struct SkyboxFace *face, u32 *prim, u32 *ot)
{
	const struct PushBuffer *pb = ctx->pb;
	const int offsets[] = {face->A, face->B, face->C};
	struct SkyPoint input[3], clipped[4];
	for (int i = 0; i < 3; i++)
	{
		const struct ShortVertex *v = (const void *)((const char *)ctx->verts + offsets[i]);
		double pos[3];
		for (int j = 0; j < 3; j++)
		{
			const s16 *r = pb->matrix_ViewProj.m[j];
			pos[j] = ((double)r[0] * v->Position.vx + (double)r[1] * v->Position.vy + (double)r[2] * v->Position.vz) / FP_ONE;
		}
		input[i] = (struct SkyPoint){pos[0], pos[1], pos[2], DrawSky_ReadWord(&v->Color, 0)};
	}
	const int count = DrawSky_Clip(input, clipped);
	if (count < 3)
	{
		return prim;
	}
	struct NativeEffectPoint points[4];
	u32 colors[4];
	unsigned outside = 0xf;
	for (int i = 0; i < count; i++)
	{
		const double scale = (u16)pb->distanceToScreen_PREV / clipped[i].z;
		const float x = pb->rect.w * 0.5 + scale * clipped[i].x;
		const float y = pb->rect.h * 0.5 + scale * clipped[i].y;
		outside &= (x < 0) | ((x > pb->rect.w) << 1) | ((y < 0) << 2) | ((y > pb->rect.h) << 3);
		// Native quads expect strip order, clipping returns perimeter order.
		const int slot = count == 4 && i >= 2 ? 5 - i : i;
		points[slot] = (struct NativeEffectPoint){x, y};
		colors[slot] = clipped[i].color;
	}
	if (outside)
	{
		return prim;
	}
	const unsigned flags = NATIVE_SKY_GRADIENT | ((input[0].color >> 24) & NATIVE_SKY_BLEND) |
	                       (count == 4 ? NATIVE_SKY_QUAD : 0);
	return ProjectedEffects_Sky(prim, ctx->primGuardEnd, ot, NULL, colors, flags, points);
}

static u32 *DrawSky_Piece(struct Skybox *skybox, struct DrawSkyContext *ctx, int index, u32 *prim)
{
	const u32 numFaces = (u16)skybox->numFaces[index];
	const struct SkyboxFace *face = skybox->ptrFaces[index];
	const bool native = g_config.renderer == RENDERER_NATIVE;
	const size_t bytes = native ? (NATIVE_SKY_TRI_WORDS + 1) * sizeof(u32) : sizeof(POLY_G3);
	for (u32 i = 0; i < numFaces; i++, face++)
	{
		if (!ProjectedEffects_HasRoom(prim, ctx->primGuardEnd, bytes))
		{
			break;
		}
		u32 *ot = (u32 *)(void *)((char *)ctx->ot + (s16)face->D);
		if (native)
		{
			prim = DrawSky_NativeFace(ctx, face, prim, ot);
			continue;
		}
		u32 sxy0, sxy1, sxy2, gteFlag;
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

	if (!sky)
	{
		return;
	}
	struct DrawSkyContext ctx = {
	    .pb = pb,
	    .verts = sky->ptrVertex,
	    .ot = &pb->ptrOT[0x3ff],
	    .screenBounds = DrawSky_ReadWord(pb, 0x20),
	    .primGuardEnd = primMem->guardEnd,
	};
	if (g_config.renderer == RENDERER_NATIVE)
	{
		// Custom faces can span multiple sectors. Keep their order stable across yaw changes.
		for (int i = 0; i < NUM_SKYBOX_SEGMENTS; i++)
		{
			prim = DrawSky_Piece(sky, &ctx, i, prim);
		}
	}
	else
	{
		CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x00), 0);
		CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x04), 1);
		CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x08), 2);
		CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x0c), 3);
		CTC2(DrawSky_ReadWord(&pb->matrix_ViewProj, 0x10), 4);
		CTC2(0, 5);
		CTC2(0, 6);
		CTC2(0, 7);

		const int base = ((DrawSky_ReadWord(pb, 0x08) + 0x500) >> 9) & 7;
		const int offsets[] = {0, 1, -1, -2};
		for (size_t i = 0; i < len(offsets); i++)
		{
			prim = DrawSky_Piece(sky, &ctx, (base + offsets[i]) & 7, prim);
		}
	}
	primMem->cursor = prim;
}
