#include "CameraView.h"
#include "RenderLevel/ProjectedQuad.h"
#include "RenderLevel/ProjectedEffects.h"
#include <common.h>

static inline u32 FLARE_PackXY(s16 x, s16 y)
{
	return (u16)x | ((u32)(u16)y << 16);
}

static inline void FLARE_LoadGridRow(s16 y)
{
	MTC2(FLARE_PackXY(-409, y), 0);
	MTC2(0, 1);
	MTC2(FLARE_PackXY(0, y), 2);
	MTC2(0, 3);
	MTC2(FLARE_PackXY(409, y), 4);
	MTC2(0, 5);
}

static inline void FLARE_WriteTexture(POLY_GT4 *poly, struct Icon *icon, u32 texWord1)
{
	CtrGpu_WritePackedUVWord(&poly->u0, CTR_ReadU32LE(&icon->texLayout.u0));
	CtrGpu_WritePackedUVWord(&poly->u1, texWord1);
	CtrGpu_WritePackedUV(&poly->u2, CTR_ReadU16LE(&icon->texLayout.u2));
	CtrGpu_WritePackedUV(&poly->u3, CTR_ReadU16LE(&icon->texLayout.u3));
}

static inline void FLARE_WriteColors(POLY_GT4 *poly)
{
	CtrGpu_WriteColorCode(&poly->r0, 0x3e000000);
	CtrGpu_WriteColorCode(&poly->r1, 0);
	CtrGpu_WriteColorCode(&poly->r2, 0);
	CtrGpu_WriteColorCode(&poly->r3, 0x007f7f7f);
}

static u32 *FLARE_DepthSlot(struct PushBuffer *pb, s32 depth)
{
	depth = (depth >> 8) - 2;
	if (depth < 0)
	{
		depth = 0;
	}
	if (depth > 0x3ff)
	{
		depth = 0x3ff;
	}
	return pb->ptrOT + depth;
}

static void FLARE_DrawNative(struct PrimMem *memory, struct PushBuffer *pb, const struct Icon *icon, u32 texWord1, const int origin[3], const s16 rotation[3][3])
{
	// Mirror each quadrant around the bright centre. The native quad order
	// follows the perimeter rather than the two rows of the source grid.
	static const u8 corners[4][4] = {{0, 1, 4, 3}, {2, 1, 4, 5}, {6, 7, 4, 3}, {8, 7, 4, 5}};
	struct NativeQuadPoint points[9];
	s32 depth = 0;
	for (int row = 0; row < 3; row++)
	{
		for (int i = 0; i < 3; i++)
		{
			const u32 xy = FLARE_PackXY((i - 1) * 409, (row - 1) * 409);
			const struct LevelPoint v = ViewProjection_Local(pb, rotation, origin, xy, 0);
			points[row * 3 + i] = (struct NativeQuadPoint){v.screen.x, v.screen.y, v.screen.w};
			if (row == 1 && i == 1)
			{
				depth = v.depth;
			}
		}
	}
	u32 *ot = FLARE_DepthSlot(pb, depth);
	struct NativeClippedFace *faces = memory->cursor;
	for (int i = 3; i >= 0; i--)
	{
		struct NativeClippedFace *face = faces + i;
		*face = (struct NativeClippedFace){
		    .geometry = {.code = NATIVE_CLIPPED_FACE | NATIVE_QUAD_BLEND,
		                 .page = texWord1 >> 16, .clut = CTR_ReadU32LE(&icon->texLayout.u0) >> 16,
		                 .uv = {{icon->texLayout.u0, icon->texLayout.v0}, {icon->texLayout.u1, icon->texLayout.v1},
		                        {icon->texLayout.u3, icon->texLayout.v3}, {icon->texLayout.u2, icon->texLayout.v2}}},
		    .colors = {[1] = {127, 127, 127}},
		};
		for (int j = 0; j < 4; j++)
		{
			face->geometry.points[j] = points[corners[i][j]];
		}
		CtrGpu_SubmitPacket(ot, face, NativeCommand_Header(NATIVE_CLIPPED_WORDS));
	}
	memory->cursor = faces + 4;
}

void FLARE_ThTick(struct Thread *th)
{
	struct GameTracker *gGT = sdata->gGT;
	struct PushBuffer *pb = &gGT->pushBuffer[0];
	s32 *flare = th->object;
	s32 timer = flare[0];

	flare[0] = timer + 1;

	if (timer >= 20)
	{
		th->flags |= THREAD_FLAG_DEAD;
		return;
	}

	POLY_GT4 *prim = gGT->backBuffer->primMem.cursor;
	const bool native = g_config.renderer == RENDERER_NATIVE;
	size_t faceBytes = native ? sizeof(struct NativeClippedFace) : sizeof(*prim);
	if (!ProjectedEffects_HasRoom((u32 *)prim, gGT->backBuffer->primMem.guardEnd, 4 * faceBytes))
	{
		return;
	}

	s32 relX = ((s32) * (s16 *)&flare[1] - pb->matrix_Camera.t[0]) << 2;
	s32 relY = ((s32) * (s16 *)((u8 *)flare + 6) - pb->matrix_Camera.t[1]) << 2;
	s32 relZ = ((s32) * (s16 *)&flare[2] - pb->matrix_Camera.t[2]) << 2;

	s32 oldMin;
	s32 oldMax;
	s32 newMin;
	s32 newMax;
	if (timer < 2)
	{
		oldMin = 0;
		oldMax = 2;
		newMin = 0x400;
		newMax = 0x2000;
	}
	else if (timer < 4)
	{
		oldMin = 2;
		oldMax = 4;
		newMin = 0x2000;
		newMax = 0xc00;
	}
	else if (timer < 8)
	{
		oldMin = 4;
		oldMax = 8;
		newMin = 0xc00;
		newMax = 0x266;
	}
	else
	{
		oldMin = 8;
		oldMax = 20;
		newMin = 0x266;
		newMax = 0;
	}

	s32 scale = VehCalc_MapToRange(timer, oldMin, oldMax, newMin, newMax);
	u32 angle = ((u32)flare[0] << 12) / 20;
	s32 sin = (MATH_Sin(angle) * scale) >> 12;
	s32 cos = (MATH_Cos(angle) * scale) >> 12;
	s32 scaledCos = (cos << 9) / 0xf0;
	s32 scaledSin = (sin << 9) / 0xf0;

	struct Icon *icon = gGT->ptrIcons[0x87];
	if (icon == NULL)
	{
		return;
	}

	u32 texWord1 = (CTR_ReadU32LE(&icon->texLayout.u1) & 0xff9fffff) | 0x00200000;
	if (native)
	{
		int origin[3];
		ViewProjection_Rotate(pb->matrix_ViewProj.m, relX, relY, relZ, origin);
		const s16 rotation[3][3] = {{scaledCos, -scaledSin, 0}, {sin, cos, 0}, {0, 0, scale}};
		FLARE_DrawNative(&gGT->backBuffer->primMem, pb, icon, texWord1, origin, rotation);
		return;
	}
	PushBuffer_SetPsyqGeom(pb);
	gte_SetLightMatrix(&pb->matrix_ViewProj);
	MTC2(((u32)(u16)relX) | ((u32)relY << 16), 0);
	MTC2(relZ, 1);
	gte_llv0();

	CTC2(MFC2(25), 5);
	CTC2(MFC2(26), 6);
	CTC2(MFC2(27), 7);

	CTC2(((u16)scaledCos) | ((u32)(u16)-scaledSin << 16), 0);
	CTC2((u32)sin << 16, 1);
	CTC2((u16)cos, 2);
	CTC2(0, 3);
	CTC2(scale, 4);

	POLY_GT4 *p0 = prim;
	POLY_GT4 *p1 = prim + 1;
	POLY_GT4 *p2 = prim + 2;
	POLY_GT4 *p3 = prim + 3;

	FLARE_LoadGridRow(-409);
	gte_rtpt();
	FLARE_WriteTexture(p0, icon, texWord1);
	FLARE_WriteTexture(p1, icon, texWord1);
	CtrGpu_WritePackedXY(&p0->x0, MFC2(12));
	CtrGpu_WritePackedXY(&p0->x1, MFC2(13));
	CtrGpu_WritePackedXY(&p1->x1, MFC2(13));
	CtrGpu_WritePackedXY(&p1->x0, MFC2(14));

	FLARE_LoadGridRow(0);
	gte_rtpt();
	FLARE_WriteColors(p0);
	FLARE_WriteColors(p1);
	FLARE_WriteTexture(p2, icon, texWord1);
	CtrGpu_WritePackedXY(&p0->x2, MFC2(12));
	CtrGpu_WritePackedXY(&p0->x3, MFC2(13));
	CtrGpu_WritePackedXY(&p1->x3, MFC2(13));
	CtrGpu_WritePackedXY(&p1->x2, MFC2(14));
	CtrGpu_WritePackedXY(&p2->x2, MFC2(12));
	CtrGpu_WritePackedXY(&p2->x3, MFC2(13));
	CtrGpu_WritePackedXY(&p3->x3, MFC2(13));
	CtrGpu_WritePackedXY(&p3->x2, MFC2(14));
	s32 depth = MFC2(18);

	FLARE_LoadGridRow(409);
	gte_rtpt();
	FLARE_WriteColors(p2);
	FLARE_WriteColors(p3);
	FLARE_WriteTexture(p3, icon, texWord1);
	CtrGpu_WritePackedXY(&p2->x0, MFC2(12));
	CtrGpu_WritePackedXY(&p2->x1, MFC2(13));
	CtrGpu_WritePackedXY(&p3->x1, MFC2(13));
	CtrGpu_WritePackedXY(&p3->x0, MFC2(14));

	u32 *ot = FLARE_DepthSlot(pb, depth);
	CtrGpu_SubmitPacket(ot, p3, 0x0c000000);
	CtrGpu_SubmitPacket(ot, p2, 0x0c000000);
	CtrGpu_SubmitPacket(ot, p1, 0x0c000000);
	CtrGpu_SubmitPacket(ot, p0, 0x0c000000);

	gGT->backBuffer->primMem.cursor = prim + 4;
}


void FLARE_Init(s16 *pos)
{
	// 0xc = size
	// 0 = no relation to param4
	// 0x300 = SmallStackPool
	// 0xd = "other" thread bucket
	struct Thread *th = PROC_BirthWithObject(0xc030d, FLARE_ThTick, rdata.s_lensflare, NULL);
	if (th != NULL)
	{
		// Get the pointer to flare, attached to the thread
		int *flare = th->object;
		*flare = 0; // frameCount = 0
		memcpy(&flare[1], pos, 2 * sizeof(int));
	}
}
