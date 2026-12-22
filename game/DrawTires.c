#include <common.h>
#include "RenderBucket/RenderFaceOrder.h"
#include "RenderBucket/RenderMatrix.h"
#include "RenderLevel/ProjectedQuad.h"
#include "RenderLevel/ViewProjection.h"

// Threads whose object is a Driver holding only tire appearance, for instances that
// show a kart without being a driver. Owners clear the list before the instances die.
static struct Thread *s_drawTiresStandIns;

void DrawTires_SetStandIns(struct Thread *threads)
{
	s_drawTiresStandIns = threads;
}

struct Thread *DrawTires_GetStandIns(void)
{
	return s_drawTiresStandIns;
}

static const u32 sDrawTiresSolidJumpTable[8] = {
    0x8006ed7c, 0x8006ed98, 0x8006edb4, 0x8006edcc, 0x8006ede4, 0x8006ee00, 0x8006ee1c, 0x8006ee3c,
};

static const u8 sDrawTiresSpriteIndexTable[0x81] = {
    0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x03,
    0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05,
    0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
    0x07, 0x07, 0x07, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a,
    0x0a, 0x0a, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0d, 0x0d, 0x0d, 0x0d, 0x0e, 0x0e, 0x0e, 0x0f, 0x0f, 0x10, 0x10,
};

struct DrawTiresProjectedWheel
{
	struct Icon *wheelSprite;
	int selectedOT;
	int selectedOTSlot;
	int jumpIndex;
	unsigned fineDepth;
};

static int DrawTiresSolid_ReadMatrixWord(const MATRIX *matrix, int offset)
{
	// MATRIX contains s16 elements; an int pointer violates strict aliasing.
	return (int)CTR_ReadU32LE((const char *)matrix + offset);
}

static struct TrigPair DrawTires_TrigAngleSinCos(int angle)
{
	struct TrigPair pair;

	TRIG_AngleSinCos_r9r8r10(angle, &pair.sin, &pair.cos);

	return pair;
}

static int DrawTiresSolid_GetLodThreshold(u8 numPlyr)
{
        if (sdata->highDetailSplitScreenLevel) {
          return 2;
        }
	return (int)numPlyr - 2 > 0 ? 0 : 2;
}

static struct InstDrawPerPlayer *DrawTiresSolid_GetIdpp(struct Instance *inst, int playerIndex)
{
	return (struct InstDrawPerPlayer *)((char *)INST_GETIDPP(inst) + (playerIndex * sizeof(struct InstDrawPerPlayer)));
}

static void DrawTiresSolid_InitScratch(struct DrawTiresScratch *scratch, u8 numPlyr)
{
	scratch->numPlyr = numPlyr;
	scratch->lodThreshold = DrawTiresSolid_GetLodThreshold(numPlyr);

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Solid copies the
	// eight jump addresses at 0x8008a344 to scratchpad 0x1f800130. Native keeps
	// the executable-backed values as data and dispatches them through the
	// equivalent corner-order switch.
	for (int i = 0; i < 8; i++)
	{
		scratch->jumpTable[i] = sDrawTiresSolidJumpTable[i];
	}
}

static void DrawTires_AddHazardOffset(struct DrawTiresPackedVec3 *rim, int angle, int shift)
{
	struct TrigPair spin = DrawTires_TrigAngleSinCos(angle);

	rim->y = (s16)(rim->y + (spin.cos >> shift));
	rim->z.halves.lo = (s16)(rim->z.halves.lo + (spin.sin >> shift));
}

s32 Unknown_8006ef98(s32 radicand)
{
	u32 root = 0;
	u32 remainder = 0;

	// The retail helper writes LZCS even on the zero path.
	MTC2((u32)radicand, 30);
	if (radicand == 0)
	{
		return 0;
	}

	int bitCount = MFC2(31) & 0x1e;
	u32 work = ((u32)radicand) << bitCount;

	for (bitCount ^= 0x1e; bitCount >= 0; bitCount -= 2)
	{
		remainder |= work >> 30;
		u32 trial = remainder - ((root << 2) + 1);
		root <<= 1;
		work <<= 2;

		if ((s32)trial >= 0)
		{
			root++;
			remainder = trial << 2;
		}
		else
		{
			remainder <<= 2;
		}
	}

	return (s32)root;
}

static void DrawTires_BuildWheelLocalPairs(struct DrawTiresScratch *scratch, struct Driver *driver, struct Instance *inst, struct InstDrawPerPlayer *idpp)
{
	int wheelX = (inst->scale.x * 0x90) >> 12;
	int negWheelX = -wheelX;
	int hazardShift = 9;

	scratch->wheelLocal[0].center.x = wheelX;
	scratch->wheelLocal[2].center.x = wheelX;
	scratch->wheelLocal[1].center.x = negWheelX;
	scratch->wheelLocal[3].center.x = negWheelX;
	scratch->wheelLocal[0].rim.x = wheelX - 0x1000;
	scratch->wheelLocal[2].rim.x = wheelX - 0x1000;
	scratch->wheelLocal[1].rim.x = negWheelX + 0x1000;
	scratch->wheelLocal[3].rim.x = negWheelX + 0x1000;

	int wheelY = (inst->scale.y * 0x40) >> 12;
	for (int wheelIndex = 0; wheelIndex < 4; wheelIndex++)
	{
		scratch->wheelLocal[wheelIndex].center.y = wheelY;
		scratch->wheelLocal[wheelIndex].rim.y = 0;
	}

	int wheelFrontZ = (inst->scale.z * 0xc7) >> 12;
	scratch->wheelLocal[0].center.z.word = wheelFrontZ;
	scratch->wheelLocal[1].center.z.word = wheelFrontZ;

	int wheelRearZ = (inst->scale.z * -0x60) >> 12;
	scratch->wheelLocal[2].center.z.word = wheelRearZ;
	scratch->wheelLocal[2].rim.z.word = wheelRearZ;
	scratch->wheelLocal[3].center.z.word = wheelRearZ;
	scratch->wheelLocal[3].rim.z.word = wheelRearZ;

	scratch->otRangeNormal = idpp->otRangeNormal;
	scratch->otRangeSecondary = idpp->otRangeSecondary;
	scratch->wheelSize.word = (s16)VehPhysForce_ScaleValue(driver, driver->wheelSize);

	struct TrigPair steering = DrawTires_TrigAngleSinCos(driver->wheelRotation * 4);
	scratch->wheelLocal[0].rim.x = scratch->wheelLocal[0].center.x - steering.cos;
	scratch->wheelLocal[0].rim.z.word = scratch->wheelLocal[0].center.z.word + steering.sin;
	scratch->wheelLocal[1].rim.x = scratch->wheelLocal[1].center.x + steering.cos;
	scratch->wheelLocal[1].rim.z.word = scratch->wheelLocal[1].center.z.word - steering.sin;

	int hazardAngle = driver->hazardTimer * 32;
	if ((driver->hazardTimer & 1) != 0)
	{
		hazardShift = 6;
		hazardAngle *= 2;
	}

	DrawTires_AddHazardOffset(&scratch->wheelLocal[0].rim, hazardAngle, hazardShift);
	DrawTires_AddHazardOffset(&scratch->wheelLocal[2].rim, hazardAngle + 0x400, hazardShift);
	DrawTires_AddHazardOffset(&scratch->wheelLocal[1].rim, hazardAngle + 0x800, hazardShift);
	DrawTires_AddHazardOffset(&scratch->wheelLocal[3].rim, hazardAngle + 0xc00, hazardShift);
}

static void DrawTiresSolid_SetupGteState(struct DrawTiresScratch *scratch, struct Instance *inst, struct InstDrawPerPlayer *idpp, struct PushBuffer *pb)
{
	int relX = (inst->matrix.t[0] - pb->pos.x) * 4;
	int relY = (inst->matrix.t[1] - pb->pos.y) * 4;
	int relZ = (inst->matrix.t[2] - pb->pos.z) * 4;
	int splitCameraY = (scratch->vertSplit - pb->pos.y) * 4;

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Solid writes
	// instance matrix words to GTE control regs 16-20, IDPP m3x3 words to regs
	// 8-12, and camera-relative translation to regs 5-7 at
	// 0x8006e848-0x8006e8e0. Native uses explicit C parameters instead of the
	// retail a2/a3/s8/scratchpad register contract.
	CTC2(DrawTiresSolid_ReadMatrixWord(&inst->matrix, 0x0), 16);
	CTC2(DrawTiresSolid_ReadMatrixWord(&inst->matrix, 0x4), 17);
	CTC2(DrawTiresSolid_ReadMatrixWord(&inst->matrix, 0x8), 18);
	CTC2(DrawTiresSolid_ReadMatrixWord(&inst->matrix, 0xc), 19);
	CTC2(DrawTiresSolid_ReadMatrixWord(&inst->matrix, 0x10), 20);

	CTC2(DrawTiresSolid_ReadMatrixWord(&idpp->m3x3, 0x0), 8);
	CTC2(DrawTiresSolid_ReadMatrixWord(&idpp->m3x3, 0x4), 9);
	CTC2(DrawTiresSolid_ReadMatrixWord(&idpp->m3x3, 0x8), 10);
	CTC2(DrawTiresSolid_ReadMatrixWord(&idpp->m3x3, 0xc), 11);
	CTC2(DrawTiresSolid_ReadMatrixWord(&idpp->m3x3, 0x10), 12);

	CTC2(relX, 5);
	CTC2(relY, 6);
	CTC2(relZ, 7);

	scratch->splitCameraY = splitCameraY;
}

static void DrawTiresSolid_BuildWheelAxes(struct DrawTiresScratch *scratch)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail uses s7/t8 as scratchpad
	// cursors initialized at 0x8006e8e4-0x8006e8e8, then walks four wheel records
	// backward through scratchpad. Native uses explicit offsets while preserving
	// the same GTE operations and scratch writes.
	for (int wheelIndex = 3; wheelIndex >= 0; wheelIndex--)
	{
		struct DrawTiresWheelLocal *wheelLocal = &scratch->wheelLocal[wheelIndex];
		struct DrawTiresPackedVec3 *viewNormal = &scratch->viewNormalVectors[wheelIndex];
		struct DrawTiresPackedVec3 *transformedRim = &scratch->transformedRimVectors[wheelIndex];
		SVec3Slot *axisA = &scratch->tireAxisA[wheelIndex];
		SVec3Slot *axisB = &scratch->tireAxisB[wheelIndex];

		MTC2(CTR_PackS16Pair(wheelLocal->center.x, wheelLocal->center.y), 0);
		MTC2(wheelLocal->center.z.word, 1);
		MTC2(CTR_PackS16Pair(wheelLocal->rim.x, wheelLocal->rim.y), 2);
		MTC2(wheelLocal->rim.z.word, 3);

		gte_lcv0tr_b();
		scratch->wheelCenters[wheelIndex].x = MFC2_S(25);
		scratch->wheelCenters[wheelIndex].y = MFC2_S(26);
		scratch->wheelCenters[wheelIndex].z = MFC2_S(27);
		int centerX = MFC2_S(9);
		int centerY = MFC2_S(10);
		int centerZ = MFC2_S(11);

		gte_sqr0_b();
		wheelLocal->center.x = centerX;
		wheelLocal->center.y = centerY;
		int len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));

		gte_lcv1_b();
		wheelLocal->center.z.word = centerZ;
		int invLen = len != 0 ? -(0x10000 / len) : 0;

		int rimX = MFC2_S(9);
		int rimY = MFC2_S(10);
		int rimZ = MFC2_S(11);

		transformedRim->x = rimX;
		int normalX = (centerX * invLen) >> 4;
		viewNormal->x = normalX;

		int normalY = (centerY * invLen) >> 4;
		transformedRim->y = rimY;
		viewNormal->y = normalY;

		int normalZ = (centerZ * invLen) >> 4;
		transformedRim->z.word = rimZ;
		viewNormal->z.word = normalZ;

		CTC2(normalX & 0xffff, 0);
		CTC2(normalY & 0xffff, 2);
		CTC2(normalZ, 4);

		gte_op12_b();
		int axisX = MFC2_S(25);
		int axisY = MFC2_S(26);
		int axisZ = MFC2_S(27);

		gte_sqr0_b();
		len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));
		invLen = len != 0 ? 0x10000 / len : 0;

		axisX = (axisX * invLen) >> 4;
		MTC2(axisX, 9);
		axisY = (axisY * invLen) >> 4;
		MTC2(axisY, 10);
		axisZ = (axisZ * invLen) >> 4;
		MTC2(axisZ, 11);

		int wheelSize = scratch->wheelSize.word;
		gte_op12_b();

		axisA->x = (axisX * wheelSize) >> 0x12;
		axisA->y = (axisY * wheelSize) >> 0x12;
		axisA->z = (axisZ * wheelSize) >> 0x12;

		axisX = MFC2_S(25);
		axisY = MFC2_S(26);
		axisZ = MFC2_S(27);

		gte_sqr0_b();
		len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));
		invLen = len != 0 ? (wheelSize * -(0x10000 / len)) >> 12 : 0;

		axisB->x = (axisX * invLen) >> 10;
		axisB->y = (axisY * invLen) >> 10;
		axisB->z = (axisZ * invLen) >> 10;
	}
}

static void DrawTiresSolid_SetupProjectionState(struct PushBuffer *pb)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Solid loads the
	// PushBuffer projection matrix, clears translation, and writes OFX/OFY/H at
	// 0x8006ead4-0x8006eb24 through a2-relative loads. Native uses an explicit
	// PushBuffer pointer until the retail register contract is restored.
	CTC2(DrawTiresSolid_ReadMatrixWord(&pb->matrix_ViewProj, 0x0), 0);
	CTC2(DrawTiresSolid_ReadMatrixWord(&pb->matrix_ViewProj, 0x4), 1);
	CTC2(DrawTiresSolid_ReadMatrixWord(&pb->matrix_ViewProj, 0x8), 2);
	CTC2(DrawTiresSolid_ReadMatrixWord(&pb->matrix_ViewProj, 0xc), 3);
	CTC2(DrawTiresSolid_ReadMatrixWord(&pb->matrix_ViewProj, 0x10), 4);

	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);

	CTC2(pb->rect.w << 0xf, 24);
	CTC2(pb->rect.h << 0xf, 25);
	CTC2(pb->distanceToScreen_PREV, 26);
}

static int DrawTires_ProjectCorner(struct DrawTiresScratch *scratch, int wheelIndex, int axisSign, int rimSign)
{
	const Vec3 *center = &scratch->wheelCenters[wheelIndex];
	SVec3Slot *axisA = &scratch->tireAxisA[wheelIndex];
	SVec3Slot *axisB = &scratch->tireAxisB[wheelIndex];
	int x = center->x + axisSign * axisA->x + rimSign * axisB->x;
	int y = center->y + axisSign * axisA->y + rimSign * axisB->y;
	int z = center->z + axisSign * axisA->z + rimSign * axisB->z;

	// Packing center +/- radius into V0 wraps corners at +/-32768, putting
	// opposite sides of a distant wheel on opposite sides of the camera.
	NativeGte_ProjectWide(x, y, z);
	return MFC2(14);
}

static int DrawTiresSolid_SelectSpriteIndex(int angleValue)
{
	int tableIndex = angleValue >> 5;

	if (angleValue < 0)
	{
		tableIndex = -tableIndex;
	}

	if ((tableIndex - 0x80) > 0)
	{
		tableIndex = 0x80;
	}

	return sDrawTiresSpriteIndexTable[tableIndex];
}

static struct DrawTiresProjectedWheel DrawTiresSolid_SelectProjectedWheel(struct DrawTiresScratch *scratch, int wheelIndex)
{
	struct DrawTiresPackedVec3 *viewNormal = &scratch->viewNormalVectors[wheelIndex];
	struct DrawTiresPackedVec3 *transformedRim = &scratch->transformedRimVectors[wheelIndex];
	int selectedOT = scratch->otRangeNormal;
	int splitDelta = scratch->splitCameraY - scratch->wheelCenters[wheelIndex].y;
	struct DrawTiresProjectedWheel selected = {
	    .selectedOT = selectedOT,
	    .jumpIndex = wheelIndex,
	};

	gte_avsz4_b();

	if (splitDelta >= 0)
	{
		selectedOT = scratch->otRangeSecondary;
	}

	MTC2(CTR_PackS16Pair(viewNormal->x, viewNormal->y), 0);
	MTC2(viewNormal->z.word, 1);
	CTC2(CTR_PackS16Pair(transformedRim->x, transformedRim->y), 8);
	CTC2(transformedRim->z.word, 9);

	scratch->otRangeStart = scratch->depthOffsetStartBytes + selectedOT;
	scratch->otRangeEnd = scratch->depthOffsetEndBytes + selectedOT;

	gte_llv0_b();
	u32 depthValue = MFC2(24);
	selected.selectedOT = selectedOT;
	selected.selectedOTSlot = selectedOT + (int)((depthValue >> 0x11) << 2);
	int angleValue = MFC2_S(9);
	int spriteIndex = DrawTiresSolid_SelectSpriteIndex(angleValue);
	if (angleValue < 0)
	{
		selected.jumpIndex += 4;
	}

	selected.wheelSprite = scratch->wheelSprites[spriteIndex];

	return selected;
}

static void DrawTires_CopyIconUV(POLY_FT4 *p, struct Icon *icon)
{
	u32 uv23 = CTR_ReadU32LE(&icon->texLayout.u2);

	CtrGpu_WritePackedUVWord(&p->u0, CTR_ReadU32LE(&icon->texLayout.u0));
	CtrGpu_WritePackedUVWord(&p->u1, CTR_ReadU32LE(&icon->texLayout.u1));
	CtrGpu_WritePackedUVWord(&p->u2, uv23);
	CtrGpu_WritePackedUVWord(&p->u3, uv23 >> 16);
}

static const u8 *DrawTires_CornerOrder(struct DrawTiresScratch *scratch, int jumpIndex, int *selectedOTSlot)
{
	static const u8 order[][4] = {
	    {3, 1, 2, 0}, {2, 0, 3, 1}, {1, 3, 0, 2}, {0, 2, 1, 3},
	};
	enum { WHEELS = 4, REVERSE_BIAS = 8 };
	if ((unsigned)jumpIndex >= 2 * WHEELS)
	{
		return NULL;
	}
	const int side = jumpIndex % 2;
	const bool reversed = jumpIndex >= WHEELS;
	// The legacy two-slot bias would override the native sub-slot depth.
	if (!sceneOrder.root)
	{
		if (jumpIndex % WHEELS >= 2)
		{
			scratch->cornerDepthBias[side] = reversed ? REVERSE_BIAS : 0;
		}
		*selectedOTSlot -= scratch->cornerDepthBias[side];
	}
	return order[2 * reversed + side];
}

static void DrawTires_ProjectCorners(struct DrawTiresScratch *scratch, int wheelIndex, bool reflected, struct NativeQuadPoint precise[4])
{
	for (int i = 0; i < 4; i++)
	{
		const int axis = i % 2 ? 1 : -1;
		const int rim = i >= 2 ? 1 : -1;
		DrawTires_ProjectCorner(scratch, wheelIndex, axis, rim);
		const int corner = i ^ reflected;
		ProjectedQuad_Capture(&scratch->projectedSxy[corner], &precise[corner], 2);
	}
}

static void DrawTires_LinkPrimitive(struct DrawTiresScratch *scratch, POLY_FT4 *p, int selectedOTSlot, unsigned fineDepth)
{
	int otRangeStart = scratch->otRangeStart;
	int otRangeEnd = scratch->otRangeEnd;

	if ((otRangeStart - selectedOTSlot) > 0)
	{
		selectedOTSlot = otRangeStart;
		fineDepth = 0;
	}

	if ((otRangeEnd - selectedOTSlot) < 0)
	{
		selectedOTSlot = otRangeEnd;
		fineDepth = FACE_FINE_COUNT - 1;
	}

	u32 *otSlot = (u32 *)(u32)selectedOTSlot;
	CTR_GPU_WriteTagWord(p, ProjectedQuad_Tag());
	RenderFaceOrder_Link(otSlot, (u32 *)p, fineDepth);
}

static int DrawTiresSolid_EmitProjectedWheel(struct DrawTiresScratch *scratch, struct DrawTiresProjectedWheel *selected, struct PrimMem *primMem,
                                             int *primCount, const struct NativeQuadPoint precise[4])
{
	POLY_FT4 *p = (POLY_FT4 *)primMem->cursor;
	int selectedOTSlot = selected->selectedOTSlot;

	CtrGpu_WriteColorCode(&p->r0, scratch->tireColor);

	if (selected->wheelSprite == 0)
	{
		return 1;
	}

	DrawTires_CopyIconUV(p, selected->wheelSprite);

	const u8 *order = DrawTires_CornerOrder(scratch, selected->jumpIndex, &selectedOTSlot);
	if (!order)
	{
		return 1;
	}

	if (scratch->otRangeSecondary == selected->selectedOT && (scratch->instFlags & 0x4000) != 0)
	{
		return 0;
	}

	ProjectedQuad_Write(p, scratch->projectedSxy, precise, order);
	if (g_config.renderer == RENDERER_NATIVE && !(scratch->instFlags & SCREENSPACE_INSTANCE))
	{
		p->code |= NATIVE_QUAD_DEPTH;
	}

	DrawTires_LinkPrimitive(scratch, p, selectedOTSlot, selected->fineDepth);
	primMem->cursor = (char *)primMem->cursor + ProjectedQuad_Size();
	(*primCount)++;

	return 1;
}

// These passes write quads straight at the primitive cursor, so they need the
// same guardEnd headroom check the RenderBucket, ground shadow and ground skid
// emitters already perform. Without it, LOD 0 wheels for far racers can be
// pushed past the end of the buffer, and the overflow quads still reach the OT.
static int DrawTires_HasRoomForQuad(struct PrimMem *primMem)
{
	return ((char *)primMem->cursor + ProjectedQuad_Size() < (char *)primMem->guardEnd) ? 1 : 0;
}

static int DrawTiresSolid_ProjectWheelQuads(struct DrawTiresScratch *scratch, struct PrimMem *primMem, int *primCount)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Solid walks the
	// projection loop with s7/t8/t9 scratchpad cursors from 0x8006eb34 onward.
	// Native uses explicit scratch offsets while preserving corner ordering,
	// depth-bias scratch updates, UV copy, and OT linking.
	for (int wheelIndex = 3; wheelIndex >= 0; wheelIndex--)
	{
		if (DrawTires_HasRoomForQuad(primMem) == 0)
		{
			break;
		}

		struct NativeQuadPoint precise[4];
		DrawTires_ProjectCorners(scratch, wheelIndex, false, precise);

		struct DrawTiresProjectedWheel projectedWheel = DrawTiresSolid_SelectProjectedWheel(scratch, wheelIndex);

		if (DrawTiresSolid_EmitProjectedWheel(scratch, &projectedWheel, primMem, primCount, precise) == 0)
		{
			return 0;
		}
	}

	return 1;
}

static int DrawTires_InvLength(const int v[3])
{
	const u32 sum = (u32)v[0] * v[0] + (u32)v[1] * v[1] + (u32)v[2] * v[2];
	const int length = Unknown_8006ef98(sum);
	return length ? 65536 / length : 0;
}

static void DrawTires_Cross(const int normal[3], const int vector[3], int out[3])
{
	for (int i = 0; i < 3; i++)
	{
		const int j = (i + 1) % 3, k = (i + 2) % 3;
		out[i] = ((s64)(s16)normal[j] * (s16)vector[k] - (s64)(s16)normal[k] * (s16)vector[j]) >> 12;
	}
}

// Order the hub in the same space as the model faces. Projecting the scaled
// world position first would introduce a camera-dependent rounding error.
static u32 DrawTires_HubDepth(const s16 row[3], const int origin[3], const int offset[3], int flags)
{
	const int viewDepth = RenderMatrix_Dot(row, origin[0], origin[1], origin[2]);
	const int shift = RenderMatrix_ModelShift(viewDepth);
	const int translation = RenderMatrix_ModelTranslation(viewDepth, shift, flags);
	const int local = RenderMatrix_Dot(row, offset[0], offset[1], offset[2]);
	const int depth = translation + (local >> (MODEL_COORD_SHIFT - shift));
	return RenderFaceOrder_Average(3 * (depth < 0 ? 0 : depth > UINT16_MAX ? UINT16_MAX : depth));
}

// The mirrored centre uses the original distance for normalization.
// Mirroring the rim affects sprite selection, while the axes keep their winding.
static struct DrawTiresProjectedWheel DrawTires_ProjectNative(struct DrawTiresScratch *scratch, const struct Instance *inst,
                                                              const struct PushBuffer *pb, int index, bool reflected,
                                                              struct NativeQuadPoint points[4])
{
	const struct DrawTiresWheelLocal *wheel = &scratch->wheelLocal[index];
	int origin[3], offset[3], center[3], rim[3], normal[3], a[3], b[3];
	ViewProjection_Rotate(inst->matrix.m, wheel->center.x, wheel->center.y, wheel->center.z.word, offset);
	ViewProjection_Rotate(inst->matrix.m, wheel->rim.x, wheel->rim.y, wheel->rim.z.word, rim);
	const int camera[] = {pb->pos.x, pb->pos.y, pb->pos.z};
	const int split = (scratch->vertSplit - pb->pos.y) * MODEL_COORD_SCALE;
	for (int i = 0; i < 3; i++)
	{
		origin[i] = inst->matrix.t[i] - camera[i];
		center[i] = offset[i] + origin[i] * MODEL_COORD_SCALE;
		normal[i] = center[i] < INT16_MIN ? INT16_MIN : center[i] > INT16_MAX ? INT16_MAX : center[i];
		rim[i] = rim[i] < INT16_MIN ? INT16_MIN : rim[i] > INT16_MAX ? INT16_MAX : rim[i];
	}
	scratch->splitCameraY = split;
	const int inverse = -DrawTires_InvLength(normal);
	if (reflected)
	{
		center[1] = 2 * split - center[1];
		offset[1] = center[1] - origin[1] * MODEL_COORD_SCALE;
		normal[1] = 2 * split - normal[1];
		scratch->wheelCenters[index].y = center[1];
	}
	for (int i = 0; i < 3; i++)
	{
		normal[i] = ((s64)normal[i] * inverse) >> 4;
	}
	DrawTires_Cross(normal, rim, a);
	const int scale = DrawTires_InvLength(a);
	for (int i = 0; i < 3; i++)
	{
		a[i] = (a[i] * scale) >> 4;
	}
	DrawTires_Cross(normal, a, b);
	const int size = scratch->wheelSize.word;
	const int rimScale = (-size * DrawTires_InvLength(b)) >> 12;
	for (int i = 0; i < 3; i++)
	{
		a[i] = (s16)((a[i] * size) >> 18);
		b[i] = (s16)((b[i] * rimScale) >> 10);
	}
	for (int corner = 0; corner < 4; corner++)
	{
		int pos[3], eye[3];
		double precise[3];
		for (int i = 0; i < 3; i++)
		{
			pos[i] = center[i] + (corner & 1 ? a[i] : -a[i]) + (corner & 2 ? b[i] : -b[i]);
		}
		for (int i = 0; i < 3; i++)
		{
			const s16 *r = pb->matrix_ViewProj.m[i];
			const s64 d = (s64)r[0] * pos[0] + (s64)r[1] * pos[1] + (s64)r[2] * pos[2];
			eye[i] = d >> 12;
			precise[i] = (double)d / FP_ONE;
		}
		const struct LevelPoint point = ViewProjection_Screen(pb, eye, precise);
		const NativeProjectionVertex v = point.screen;
		points[corner ^ reflected] = (struct NativeQuadPoint){v.x, v.y, v.w / MODEL_COORD_SCALE};
	}
	const int angle = ((s16)normal[0] * rim[0] + (s16)normal[1] * (reflected ? -rim[1] : rim[1]) + (s16)normal[2] * rim[2]) >> 12;
	const int slot = reflected || center[1] <= split ? scratch->otRangeSecondary : scratch->otRangeNormal;
	scratch->otRangeStart = scratch->depthOffsetStartBytes + slot;
	scratch->otRangeEnd = scratch->depthOffsetEndBytes + slot;
	const u32 depth = DrawTires_HubDepth(pb->matrix_ViewProj.m[2], origin, offset, inst->flags);
	const int selected = slot + (depth >> FACE_OT_SHIFT) * sizeof(u32);
	return (struct DrawTiresProjectedWheel){scratch->wheelSprites[DrawTiresSolid_SelectSpriteIndex(angle)], slot, selected,
	                                        index + (angle < 0 ? 4 : 0), RenderFaceOrder_FineDepth(depth)};
}

static int DrawTiresSolid_StagePlayer(struct DrawTiresScratch *scratch, struct Driver *driver, struct Instance *inst, int playerIndex, struct PrimMem *primMem,
                                      int *primCount)
{
	struct InstDrawPerPlayer *idpp = DrawTiresSolid_GetIdpp(inst, playerIndex);
	struct PushBuffer *pb = idpp->pushBuffer;
	int flags = idpp->instFlags;

	scratch->playerCounter = scratch->numPlyr - playerIndex;
	scratch->vertSplit = inst->vertSplit;
	scratch->depthOffsetStartBytes = idpp->depthOffset[0] << 2;
	scratch->depthOffsetEndBytes = idpp->depthOffset[1] << 2;
	scratch->instFlags = flags;

	if ((flags & DRAW_SUCCESSFUL) == 0)
	{
		return 0;
	}

	if ((flags & HIDE_MODEL) != 0)
	{
		return 0;
	}

	if ((idpp->lodIndex - scratch->lodThreshold) > 0)
	{
		return 0;
	}

	scratch->wheelSprites = driver->wheelSprites;
	scratch->tireColor = ((flags & PUSHBUFFER_EXISTS) != 0) ? 0x2e808080 : driver->tireColor;

	if (pb == 0)
	{
		return 0;
	}

	scratch->otRangeNormal = idpp->otRangeNormal;
	scratch->otRangeSecondary = idpp->otRangeSecondary;
	scratch->otRangeStart = scratch->depthOffsetStartBytes + idpp->otRangeNormal;
	scratch->otRangeEnd = scratch->depthOffsetEndBytes + idpp->otRangeNormal;

	DrawTires_BuildWheelLocalPairs(scratch, driver, inst, idpp);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		for (int i = 3; i >= 0 && DrawTires_HasRoomForQuad(primMem); i--)
		{
			struct NativeQuadPoint points[4];
			struct DrawTiresProjectedWheel wheel = DrawTires_ProjectNative(scratch, inst, pb, i, false, points);
			if (!DrawTiresSolid_EmitProjectedWheel(scratch, &wheel, primMem, primCount, points))
			{
				break;
			}
		}
	}
	else
	{
		DrawTiresSolid_SetupGteState(scratch, inst, idpp, pb);
		DrawTiresSolid_BuildWheelAxes(scratch);
		DrawTiresSolid_SetupProjectionState(pb);
		DrawTiresSolid_ProjectWheelQuads(scratch, primMem, primCount);
	}

	return 1;
}

void DrawTires_Solid(struct Thread *thread, struct PrimMem *primMem, u8 numPlyr)
{
	// Native uses the explicit DrawTiresScratch stack/scratch ABI.
	struct DrawTiresScratch scratch = {0};

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Solid owns scratchpad
	// 0x1f800000 and live s7/t8/t9/v0/s0 register cursors. Native uses
	// offset-checked stack state and explicit helpers; PSX backfeed must restore
	// the retail scratchpad/register entry protocol.
	if (primMem == 0)
	{
		return;
	}

	int primCount = primMem->primitiveCount;
	DrawTiresSolid_InitScratch(&scratch, numPlyr);

	for (struct Thread *currThread = thread; currThread != 0; currThread = currThread->siblingThread)
	{
		struct Driver *driver = (struct Driver *)currThread->object;
		struct Instance *inst = currThread->inst;

		if (driver == 0 || inst == 0)
		{
			continue;
		}

		for (int playerIndex = 0; playerIndex < (int)(u8)numPlyr; playerIndex++)
		{
			if (DrawTires_HasRoomForQuad(primMem) == 0)
			{
				break;
			}

			if (DrawTiresSolid_StagePlayer(&scratch, driver, inst, playerIndex, primMem, &primCount) == 0)
			{
				continue;
			}
		}
	}

	primMem->primitiveCount = primCount;
}
static const u32 sDrawTiresReflectionJumpTable[8] = {
    0x8006f7f8, 0x8006f814, 0x8006f830, 0x8006f848, 0x8006f860, 0x8006f87c, 0x8006f898, 0x8006f8b8,
};

static int DrawTiresReflection_GetLodThreshold(u8 numPlyr)
{
	return (sdata->highDetailSplitScreenLevel && (numPlyr > 1)) ? 2 : ((((int)numPlyr - 2) > 0) ? 0 : 2);
}

static struct InstDrawPerPlayer *DrawTiresReflection_GetIdpp(struct Instance *inst, int playerIndex)
{
	return (struct InstDrawPerPlayer *)((char *)INST_GETIDPP(inst) + (playerIndex * sizeof(struct InstDrawPerPlayer)));
}

static int DrawTiresReflection_ReadMatrixWord(const MATRIX *matrix, int offset)
{
	return (int)CTR_ReadU32LE((const char *)matrix + offset);
}

static void DrawTiresReflection_InitScratch(struct DrawTiresScratch *scratch, u8 numPlyr)
{
	scratch->numPlyr = numPlyr;
	scratch->lodThreshold = DrawTiresReflection_GetLodThreshold(numPlyr);

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Reflection copies
	// the eight jump addresses at 0x8008a364 to scratchpad 0x1f800130. Native
	// keeps the executable-backed values as data and dispatches them through the
	// equivalent reflected corner-order switch.
	for (int i = 0; i < 8; i++)
	{
		scratch->jumpTable[i] = sDrawTiresReflectionJumpTable[i];
	}
}

static void DrawTiresReflection_SetupGteState(struct DrawTiresScratch *scratch, struct Instance *inst, struct InstDrawPerPlayer *idpp, struct PushBuffer *pb)
{
	int relX = (inst->matrix.t[0] - pb->pos.x) * 4;
	int relY = (inst->matrix.t[1] - pb->pos.y) * 4;
	int relZ = (inst->matrix.t[2] - pb->pos.z) * 4;
	int splitCameraY = (scratch->vertSplit - pb->pos.y) * 4;

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Reflection writes
	// instance matrix words to GTE control regs 16-20, IDPP m3x3 words to regs
	// 8-12, and camera-relative translation to regs 5-7 at
	// 0x8006f2c4-0x8006f35c. Native uses explicit C parameters instead of the
	// retail a2/a3/s8/scratchpad register contract.
	CTC2(DrawTiresReflection_ReadMatrixWord(&inst->matrix, 0x0), 16);
	CTC2(DrawTiresReflection_ReadMatrixWord(&inst->matrix, 0x4), 17);
	CTC2(DrawTiresReflection_ReadMatrixWord(&inst->matrix, 0x8), 18);
	CTC2(DrawTiresReflection_ReadMatrixWord(&inst->matrix, 0xc), 19);
	CTC2(DrawTiresReflection_ReadMatrixWord(&inst->matrix, 0x10), 20);

	CTC2(DrawTiresReflection_ReadMatrixWord(&idpp->m3x3, 0x0), 8);
	CTC2(DrawTiresReflection_ReadMatrixWord(&idpp->m3x3, 0x4), 9);
	CTC2(DrawTiresReflection_ReadMatrixWord(&idpp->m3x3, 0x8), 10);
	CTC2(DrawTiresReflection_ReadMatrixWord(&idpp->m3x3, 0xc), 11);
	CTC2(DrawTiresReflection_ReadMatrixWord(&idpp->m3x3, 0x10), 12);

	CTC2(relX, 5);
	CTC2(relY, 6);
	CTC2(relZ, 7);

	scratch->splitCameraY = splitCameraY;
}

static void DrawTiresReflection_BuildWheelAxes(struct DrawTiresScratch *scratch)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail uses s7/t8 as scratchpad
	// cursors initialized at 0x8006f360-0x8006f364, then walks four wheel
	// records backward through scratchpad. Native uses explicit offsets while
	// preserving the reflected Y mirror and GTE operation sequence.
	for (int wheelIndex = 3; wheelIndex >= 0; wheelIndex--)
	{
		struct DrawTiresWheelLocal *wheelLocal = &scratch->wheelLocal[wheelIndex];
		struct DrawTiresPackedVec3 *viewNormal = &scratch->viewNormalVectors[wheelIndex];
		struct DrawTiresPackedVec3 *transformedRim = &scratch->transformedRimVectors[wheelIndex];
		SVec3Slot *axisA = &scratch->tireAxisA[wheelIndex];
		SVec3Slot *axisB = &scratch->tireAxisB[wheelIndex];
		int splitCameraY = scratch->splitCameraY;

		MTC2(CTR_PackS16Pair(wheelLocal->center.x, wheelLocal->center.y), 0);
		MTC2(wheelLocal->center.z.word, 1);
		MTC2(CTR_PackS16Pair(wheelLocal->rim.x, wheelLocal->rim.y), 2);
		MTC2(wheelLocal->rim.z.word, 3);

		gte_lcv0tr_b();
		scratch->wheelCenters[wheelIndex].x = MFC2_S(25);
		scratch->wheelCenters[wheelIndex].y = 2 * splitCameraY - MFC2_S(26);
		scratch->wheelCenters[wheelIndex].z = MFC2_S(27);
		int centerX = MFC2_S(9);
		int originalCenterY = MFC2_S(10);
		int centerZ = MFC2_S(11);
		int centerY = splitCameraY - (originalCenterY - splitCameraY);

		gte_sqr0_b();
		wheelLocal->center.x = centerX;
		wheelLocal->center.y = centerY;
		int len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));

		gte_lcv1_b();
		wheelLocal->center.z.word = centerZ;
		int invLen = -(0x10000 / len);

		int rimX = MFC2_S(9);
		int rimY = -MFC2_S(10);
		int rimZ = MFC2_S(11);

		transformedRim->x = rimX;
		int normalX = (centerX * invLen) >> 4;
		viewNormal->x = normalX;

		int normalY = (centerY * invLen) >> 4;
		transformedRim->y = rimY;
		viewNormal->y = normalY;

		int normalZ = (centerZ * invLen) >> 4;
		transformedRim->z.word = rimZ;
		viewNormal->z.word = normalZ;

		CTC2(normalX & 0xffff, 0);
		CTC2(normalY & 0xffff, 2);
		CTC2(normalZ, 4);

		gte_op12_b();
		int axisX = MFC2_S(25);
		int axisY = MFC2_S(26);
		int axisZ = MFC2_S(27);

		gte_sqr0_b();
		len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));
		invLen = 0x10000 / len;

		axisX = (axisX * invLen) >> 4;
		MTC2(axisX, 9);
		axisY = (axisY * invLen) >> 4;
		MTC2(axisY, 10);
		axisZ = (axisZ * invLen) >> 4;
		MTC2(axisZ, 11);

		int wheelSize = scratch->wheelSize.word;
		gte_op12_b();

		axisA->x = (axisX * wheelSize) >> 0x12;
		axisA->y = (axisY * wheelSize) >> 0x12;
		axisA->z = (axisZ * wheelSize) >> 0x12;

		axisX = MFC2_S(25);
		axisY = MFC2_S(26);
		axisZ = MFC2_S(27);

		gte_sqr0_b();
		len = Unknown_8006ef98(MFC2_S(25) + MFC2_S(26) + MFC2_S(27));
		invLen = (wheelSize * -(0x10000 / len)) >> 12;

		axisB->x = (axisX * invLen) >> 10;
		axisB->y = (axisY * invLen) >> 10;
		axisB->z = (axisZ * invLen) >> 10;
	}
}

static void DrawTiresReflection_SetupProjectionState(struct PushBuffer *pb)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Reflection loads
	// the PushBuffer projection matrix, clears translation, and writes OFX/OFY/H
	// at 0x8006f560-0x8006f5b0 through a2-relative loads. Native uses an
	// explicit PushBuffer pointer until the retail register contract is restored.
	CTC2(DrawTiresReflection_ReadMatrixWord(&pb->matrix_ViewProj, 0x0), 0);
	CTC2(DrawTiresReflection_ReadMatrixWord(&pb->matrix_ViewProj, 0x4), 1);
	CTC2(DrawTiresReflection_ReadMatrixWord(&pb->matrix_ViewProj, 0x8), 2);
	CTC2(DrawTiresReflection_ReadMatrixWord(&pb->matrix_ViewProj, 0xc), 3);
	CTC2(DrawTiresReflection_ReadMatrixWord(&pb->matrix_ViewProj, 0x10), 4);

	CTC2(0, 5);
	CTC2(0, 6);
	CTC2(0, 7);

	CTC2(pb->rect.w << 0xf, 24);
	CTC2(pb->rect.h << 0xf, 25);
	CTC2(pb->distanceToScreen_PREV, 26);
}

static struct DrawTiresProjectedWheel DrawTiresReflection_SelectProjectedWheel(struct DrawTiresScratch *scratch, int wheelIndex)
{
	struct DrawTiresPackedVec3 *viewNormal = &scratch->viewNormalVectors[wheelIndex];
	struct DrawTiresPackedVec3 *transformedRim = &scratch->transformedRimVectors[wheelIndex];
	int selectedOT = scratch->otRangeSecondary;
	struct DrawTiresProjectedWheel selected = {
	    .selectedOT = selectedOT,
	    .jumpIndex = wheelIndex,
	};

	MTC2(CTR_PackS16Pair(viewNormal->x, viewNormal->y), 0);
	MTC2(viewNormal->z.word, 1);
	CTC2(CTR_PackS16Pair(transformedRim->x, transformedRim->y), 8);
	CTC2(transformedRim->z.word, 9);

	gte_avsz4_b();
	u32 depthValue = MFC2(24);

	scratch->otRangeStart = scratch->depthOffsetStartBytes + selectedOT;
	scratch->otRangeEnd = scratch->depthOffsetEndBytes + selectedOT;

	gte_llv0_b();
	selected.selectedOTSlot = selectedOT + (int)((depthValue >> 0x11) << 2);
	int angleValue = MFC2_S(9);
	int spriteIndex = DrawTiresSolid_SelectSpriteIndex(angleValue);
	if (angleValue < 0)
	{
		selected.jumpIndex += 4;
	}

	selected.wheelSprite = scratch->wheelSprites[spriteIndex];

	return selected;
}

static void DrawTiresReflection_EmitProjectedWheel(struct DrawTiresScratch *scratch, struct DrawTiresProjectedWheel *selected,
                                                   struct PrimMem *primMem, int *primCount, int wheelIndex, const struct NativeQuadPoint precise[4])
{
	POLY_FT4 *p = (POLY_FT4 *)primMem->cursor;
	int selectedOTSlot = selected->selectedOTSlot;

	CtrGpu_WriteColorCode(&p->r0, scratch->tireColor);

	if (selected->wheelSprite == 0)
	{
		return;
	}

	DrawTires_CopyIconUV(p, selected->wheelSprite);

	const u8 *order = DrawTires_CornerOrder(scratch, selected->jumpIndex, &selectedOTSlot);
	if (!order)
	{
		return;
	}

	int splitDelta = scratch->splitCameraY - scratch->wheelCenters[wheelIndex].y;
	if (splitDelta < 0)
	{
		return;
	}

	ProjectedQuad_Write(p, scratch->projectedSxy, precise, order);
	DrawTires_LinkPrimitive(scratch, p, selectedOTSlot, selected->fineDepth);
	primMem->cursor = (char *)primMem->cursor + ProjectedQuad_Size();
	(*primCount)++;
}

static int DrawTiresReflection_ProjectWheelQuads(struct DrawTiresScratch *scratch, struct PrimMem *primMem, int *primCount)
{
	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Reflection walks
	// the projection loop with s7/t8/t9 scratchpad cursors from 0x8006f5b4
	// onward. Native uses explicit scratch offsets while preserving the
	// reflected SXY scratch order used by the later jump-table primitive path.
	for (int wheelIndex = 3; wheelIndex >= 0; wheelIndex--)
	{
		if (DrawTires_HasRoomForQuad(primMem) == 0)
		{
			break;
		}

		struct NativeQuadPoint precise[4];
		DrawTires_ProjectCorners(scratch, wheelIndex, true, precise);

		struct DrawTiresProjectedWheel projectedWheel = DrawTiresReflection_SelectProjectedWheel(scratch, wheelIndex);
		DrawTiresReflection_EmitProjectedWheel(scratch, &projectedWheel, primMem, primCount, wheelIndex, precise);
	}

	return 1;
}

static int DrawTiresReflection_StagePlayer(struct DrawTiresScratch *scratch, struct Driver *driver, struct Instance *inst, int playerIndex,
                                           struct PrimMem *primMem, int *primCount)
{
	struct InstDrawPerPlayer *idpp = DrawTiresReflection_GetIdpp(inst, playerIndex);
	struct PushBuffer *pb = idpp->pushBuffer;
	int flags = idpp->instFlags;

	scratch->playerCounter = scratch->numPlyr - playerIndex;
	scratch->vertSplit = inst->vertSplit;
	scratch->depthOffsetStartBytes = idpp->depthOffset[0] << 2;
	scratch->depthOffsetEndBytes = idpp->depthOffset[1] << 2;
	scratch->instFlags = flags;

	if ((flags & DRAW_SUCCESSFUL) == 0)
	{
		return 0;
	}

	if ((flags & 0x4000) == 0)
	{
		return 0;
	}

	if ((idpp->lodIndex - scratch->lodThreshold) > 0)
	{
		return 0;
	}

	if (pb == 0)
	{
		return 0;
	}

	scratch->wheelSprites = driver->wheelSprites;
	scratch->tireColor = ((flags & PUSHBUFFER_EXISTS) != 0) ? 0x2e808080 : driver->tireColor;

	DrawTires_BuildWheelLocalPairs(scratch, driver, inst, idpp);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		for (int i = 3; i >= 0 && DrawTires_HasRoomForQuad(primMem); i--)
		{
			struct NativeQuadPoint points[4];
			struct DrawTiresProjectedWheel wheel = DrawTires_ProjectNative(scratch, inst, pb, i, true, points);
			DrawTiresReflection_EmitProjectedWheel(scratch, &wheel, primMem, primCount, i, points);
		}
	}
	else
	{
		DrawTiresReflection_SetupGteState(scratch, inst, idpp, pb);
		DrawTiresReflection_BuildWheelAxes(scratch);
		DrawTiresReflection_SetupProjectionState(pb);
		DrawTiresReflection_ProjectWheelQuads(scratch, primMem, primCount);
	}

	return 1;
}

void DrawTires_Reflection(struct Thread *thread, struct PrimMem *primMem, u8 numPlyr)
{
	// Native uses the explicit DrawTiresScratch stack/scratch ABI.
	struct DrawTiresScratch scratch = {0};

	// NOTE(aalhendi): PSX-backfeed blocker: retail DrawTires_Reflection owns
	// scratchpad 0x1f800000 and live s7/t8/t9/v0/s0 register cursors. Native uses
	// offset-checked stack state and explicit helpers; PSX backfeed must restore
	// the retail scratchpad/register entry protocol.
	if (primMem == 0)
	{
		return;
	}

	int primCount = primMem->primitiveCount;
	DrawTiresReflection_InitScratch(&scratch, numPlyr);

	for (struct Thread *currThread = thread; currThread != 0; currThread = currThread->siblingThread)
	{
		struct Driver *driver = (struct Driver *)currThread->object;
		struct Instance *inst = currThread->inst;

		if (driver == 0 || inst == 0)
		{
			continue;
		}

		for (int playerIndex = 0; playerIndex < (int)(u8)numPlyr; playerIndex++)
		{
 			if (DrawTires_HasRoomForQuad(primMem) == 0)
			{
				break;
			}

			if (DrawTiresReflection_StagePlayer(&scratch, driver, inst, playerIndex, primMem, &primCount) == 0)
			{
				continue;
			}
		}
	}

	primMem->primitiveCount = primCount;
}
