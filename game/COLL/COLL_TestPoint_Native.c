
#include "COLL_FixedTriangleShared.h"

internal void COLL_FIXED_TRIANGL_TestPoint_Body(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2,
                                                struct BspSearchVertex *v3, s32 normalZW);

void COLL_FIXED_TRIANGL_UNUSED(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3)
{
	// NOTE(aalhendi): Retail skips the TestPoint setup and jumps into the
	// shared body with t2 preloaded from sps+0x58. Native makes a0-a3 and t2
	// explicit.
	COLL_FIXED_TRIANGL_TestPoint_Body(sps, v1, v2, v3, (s32)CTR_PackS16Pair(sps->candidate.plane.normal.z, sps->candidate.plane.halfDistance));
}


internal void COLL_FIXED_TRIANGL_TestPoint_Body(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2,
                                                struct BspSearchVertex *v3, s32 normalZW)
{
	struct CollTriangleProjection projection;
	struct BspSearchVertex *baryVertex1;
	struct BspSearchVertex *baryVertex2;
	struct QuadBlock *quad;
	CollNormalAxis normalAxis;
	s32 startX;
	s32 startY;
	s32 startZ;
	s32 deltaX;
	s32 deltaY;
	s32 deltaZ;
	s32 lineDot;
	s32 planeDot;
	s32 factor;
	s32 hitX;
	s32 hitY;
	s32 hitZ;
	s32 baryA;
	s32 baryB;

	startX = sps->Union.QuadBlockColl.pos.x;
	startY = sps->Union.QuadBlockColl.pos.y;
	startZ = sps->Union.QuadBlockColl.pos.z;
	deltaX = sps->Union.QuadBlockColl.hitPos.x - startX;
	deltaY = sps->Union.QuadBlockColl.hitPos.y - startY;
	deltaZ = sps->Union.QuadBlockColl.hitPos.z - startZ;

	CollFixed_GteLoadR11R12(CTR_PackS16Pair(startX, startY));
	CollFixed_GteLoadR13R21(CTR_PackS16Pair(startZ, deltaX));
	CollFixed_GteLoadR22R23(CTR_PackS16Pair(deltaY, deltaZ));
	CollFixed_GteLoadVXY0(CTR_PackS16Pair(sps->candidate.plane.normal.x, sps->candidate.plane.normal.y));
	CollFixed_GteLoadVZ0(normalZW);

	normalZW = CTR_MipsSll(CTR_MipsSra(normalZW, 16), 13);

	CollFixed_GteMVMVA();
	lineDot = CollFixed_GteReadMAC2();
	planeDot = CTR_MipsSubLo(CollFixed_GteReadMAC1(), normalZW);

	if (lineDot >= 0)
	{
		return;
	}

	factor = CTR_MipsDiv(CTR_MipsNegLo(planeDot), CTR_MipsSra(lineDot, 12));

	CollFixed_GteLoadMAC(startX, startY, startZ);
	CollFixed_GteLoadIR(deltaX, deltaY, deltaZ);
	CollFixed_GteLoadIR0(factor);

	if ((factor < 0) || (factor > COLL_FRACTION_ONE))
	{
		return;
	}

	CollFixed_GteGPL12();
	hitX = CollFixed_GteReadMAC1();
	hitY = CollFixed_GteReadMAC2();
	hitZ = CollFixed_GteReadMAC3();

	CTR_SET_VEC3(CTR_VECTOR_DATA(&(sps->candidate.hitPos)), (s16)hitX, (s16)hitY, (s16)hitZ);

	baryVertex1 = v2;
	baryVertex2 = v3;
	normalAxis = sps->candidate.normalAxis;

	if (normalAxis == COLL_NORMAL_AXIS_Y)
	{
		s32 origin = v1->pos.z;
		projection.firstA = v2->pos.z - origin;
		projection.firstB = v3->pos.z - origin;
		projection.firstHit = hitZ - origin;

		if (Coll_MipsAbsS32(projection.firstA) < Coll_MipsAbsS32(projection.firstB))
		{
			s32 tmp = projection.firstA;
			projection.firstA = projection.firstB;
			projection.firstB = tmp;
			baryVertex1 = v3;
			baryVertex2 = v2;
		}

		origin = v1->pos.x;
		projection.secondA = baryVertex1->pos.x - origin;
		projection.secondB = baryVertex2->pos.x - origin;
		projection.secondHit = hitX - origin;
	}
	else if (normalAxis == COLL_NORMAL_AXIS_Z)
	{
		s32 origin = v1->pos.x;
		projection.firstA = v2->pos.x - origin;
		projection.firstB = v3->pos.x - origin;
		projection.firstHit = hitX - origin;

		if (Coll_MipsAbsS32(projection.firstA) < Coll_MipsAbsS32(projection.firstB))
		{
			s32 tmp = projection.firstA;
			projection.firstA = projection.firstB;
			projection.firstB = tmp;
			baryVertex1 = v3;
			baryVertex2 = v2;
		}

		origin = v1->pos.y;
		projection.secondA = baryVertex1->pos.y - origin;
		projection.secondB = baryVertex2->pos.y - origin;
		projection.secondHit = hitY - origin;
	}
	else
	{
		s32 origin = v1->pos.y;
		projection.firstA = v2->pos.y - origin;
		projection.firstB = v3->pos.y - origin;
		projection.firstHit = hitY - origin;

		if (Coll_MipsAbsS32(projection.firstA) < Coll_MipsAbsS32(projection.firstB))
		{
			s32 tmp = projection.firstA;
			projection.firstA = projection.firstB;
			projection.firstB = tmp;
			baryVertex1 = v3;
			baryVertex2 = v2;
		}

		origin = v1->pos.z;
		projection.secondA = baryVertex1->pos.z - origin;
		projection.secondB = baryVertex2->pos.z - origin;
		projection.secondHit = hitZ - origin;
	}

	baryA = COLL_FRACTION_INVALID;
	baryB = COLL_FRACTION_INVALID;

	if (projection.firstA != 0)
	{
		s32 denom = CTR_MipsSra(CTR_MipsSubLo(CTR_MipsMulLo(projection.secondB, projection.firstA), CTR_MipsMulLo(projection.firstB, projection.secondA)), 6);

		if (denom != 0)
		{
			baryB = CTR_MipsDiv(
			    CTR_MipsSll(CTR_MipsSubLo(CTR_MipsMulLo(projection.secondHit, projection.firstA), CTR_MipsMulLo(projection.firstHit, projection.secondA)), 6),
			    denom);

			if ((baryB >= 0) && (baryB <= COLL_FRACTION_ONE))
			{
				baryA = CTR_MipsDiv(CTR_MipsSubLo(CTR_MipsSll(projection.firstHit, 12), CTR_MipsMulLo(baryB, projection.firstB)), projection.firstA);
			}
		}
	}
	else
	{
		if (projection.firstB == 0)
		{
			return;
		}

		baryB = CTR_MipsDiv(CTR_MipsSll(projection.firstHit, 12), projection.firstB);

		if ((baryB >= 0) && (baryB <= COLL_FRACTION_ONE))
		{
			baryA = CTR_MipsDiv(CTR_MipsSubLo(CTR_MipsSll(projection.secondHit, 12), CTR_MipsMulLo(baryB, projection.secondB)), projection.secondA);
		}
	}

	quad = sps->candidate.ptrQuadblock;

	if ((baryA < 0) || (CTR_MipsSubLo(CTR_MipsAddLo(baryA, baryB), COLL_FRACTION_ONE) > 0))
	{
		return;
	}

	if ((quad->quadFlags & QUADBLOCK_FLAG_TRIGGER) != 0)
	{
		sps->collision.stepFlags |= (u8)quad->terrain_type;
		return;
	}

	sps->hit.ptrQuadblock = quad;
	sps->hitBarycentrics.v1 = (s16)baryA;
	sps->hitBarycentrics.v2 = (s16)baryB;
	sps->hitLevelTriangle.v0 = v1->pLevelVertex;
	sps->hitLevelTriangle.v1 = baryVertex1->pLevelVertex;
	sps->hitLevelTriangle.v2 = baryVertex2->pLevelVertex;
	sps->boolDidTouchQuadblock = (s16)CTR_MipsAddLo(sps->boolDidTouchQuadblock, 1);
	sps->hit.hitPos = sps->candidate.hitPos;
	sps->Union.QuadBlockColl.hitPos = sps->candidate.hitPos;
	sps->hit.plane = sps->candidate.plane;
}

void COLL_FIXED_TRIANGL_TestPoint(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3)
{
	s32 normalZW = (s32)CTR_PackS16Pair(v1->plane.normal.z, v1->plane.halfDistance);

	sps->numTrianglesTested = (s16)CTR_MipsAddLo(sps->numTrianglesTested, 1);
	sps->candidate.normalAxis = v1->normalAxis;
	sps->candidate.plane = v1->plane;

	COLL_FIXED_TRIANGL_TestPoint_Body(sps, v1, v2, v3, normalZW);
}
