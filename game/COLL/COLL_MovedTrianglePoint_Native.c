
// NOTE(aalhendi): Retain the maintained portable body at its COLL.c seam,
// after the existing CollFixed and CollMoved GTE helper definitions.
void COLL_MOVED_TRIANGL_TestPoint(struct ScratchpadStruct *sps, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3)
{
	s32 usedSegmentProjection;

	sps->numTrianglesTested = (s16)CTR_MipsAddLo(sps->numTrianglesTested, 1);
	sps->candidate.normalAxis = v1->normalAxis;
	sps->candidate.plane = v1->plane;

	struct QuadBlock *quad = sps->candidate.ptrQuadblock;
	s32 normalZW = (s32)CTR_PackS16Pair(sps->candidate.plane.normal.z, sps->candidate.plane.halfDistance);

	if (((quad->quadFlags & QUADBLOCK_FLAG_DOOR) != 0) && (((s32)(s8)quad->terrain_type & doorAccessFlags) != 0))
	{
		return;
	}

	CollFixed_GteLoadR11R12(CTR_PackS16Pair(sps->Input1.pos.x, sps->Input1.pos.y));
	CollFixed_GteLoadR13R21(CTR_PackS16Pair(sps->Input1.pos.z, sps->Union.QuadBlockColl.pos.x));
	CollFixed_GteLoadR22R23(CTR_PackS16Pair(sps->Union.QuadBlockColl.pos.y, sps->Union.QuadBlockColl.pos.z));
	CollFixed_GteLoadVXY0(CTR_PackS16Pair(sps->candidate.plane.normal.x, sps->candidate.plane.normal.y));
	CollFixed_GteLoadVZ0(normalZW);
	CollMoved_GteRTV0();

	s32 halfDistance = sps->candidate.plane.halfDistance;
	s32 planeOffset = CTR_MipsSll(halfDistance, 1);
	s32 planeNear = CTR_MipsSubLo(CollFixed_GteReadMAC1(), planeOffset);
	s32 planeFar = CTR_MipsSubLo(CollFixed_GteReadMAC2(), planeOffset);

	if (planeFar < 0)
	{
		if (((quad->quadFlags & QUADBLOCK_FLAG_TRIGGER) == 0) && ((quad->draw_order_low & QUADBLOCK_DRAW_ORDER_LOW_DOUBLE_SIDED) == 0))
		{
			goto KeepNormal;
		}

		planeNear = CTR_MipsNegLo(planeNear);
		planeFar = CTR_MipsNegLo(planeFar);
		sps->candidate.plane.normal.x = (s16)CTR_MipsNegLo(sps->candidate.plane.normal.x);
		sps->candidate.plane.normal.y = (s16)CTR_MipsNegLo(sps->candidate.plane.normal.y);
		sps->candidate.plane.normal.z = (s16)CTR_MipsNegLo(sps->candidate.plane.normal.z);
		sps->candidate.plane.halfDistance = (s16)CTR_MipsNegLo(sps->candidate.plane.halfDistance);
	}

KeepNormal:;
	u16 quadFlags = quad->quadFlags;
	sps->numTrianglesTested = (s16)CTR_MipsAddLo(sps->numTrianglesTested, 1);

	if (CTR_MipsSubLo(planeNear, sps->Input1.hitRadius) >= 0)
	{
		return;
	}

	if (planeFar < 0)
	{
		return;
	}

	if (((quadFlags & QUADBLOCK_FLAG_TRIGGER) == 0) && (CTR_MipsSubLo(planeNear, planeFar) > 0))
	{
		return;
	}

	if (planeNear >= 0)
	{
		CollFixed_GteLoadIR0(planeNear);
		CollFixed_GteLoadIR(sps->candidate.plane.normal.x, sps->candidate.plane.normal.y, sps->candidate.plane.normal.z);
		usedSegmentProjection = 0;
	}
	else
	{
		CollFixed_GteLoadIR(CTR_MipsSubLo(sps->Input1.pos.x, sps->Union.QuadBlockColl.pos.x), CTR_MipsSubLo(sps->Input1.pos.y, sps->Union.QuadBlockColl.pos.y),
		                    CTR_MipsSubLo(sps->Input1.pos.z, sps->Union.QuadBlockColl.pos.z));
		CollFixed_GteLoadIR0(CTR_MipsDiv(CTR_MipsSll(CTR_MipsNegLo(planeNear), 12), CTR_MipsSubLo(planeFar, planeNear)));
		usedSegmentProjection = 1;
	}

	CollMoved_GteGPF12();
	s32 hitX = CollFixed_GteReadMAC1();
	s32 hitY = CollFixed_GteReadMAC2();
	s32 hitZ = CollFixed_GteReadMAC3();

	CTR_SET_VEC3(CTR_VECTOR_DATA(&(sps->candidate.pushOut)), (s16)CTR_MipsSubLo(sps->Input1.pos.x, hitX), (s16)CTR_MipsSubLo(sps->Input1.pos.y, hitY),
	             (s16)CTR_MipsSubLo(sps->Input1.pos.z, hitZ));

	sps->hitBspSearchTriangle.v0 = v1;
	sps->hitBspSearchTriangle.v1 = v2;
	sps->hitBspSearchTriangle.v2 = v3;

	s32 reorderResult = COLL_MOVED_TRIANGL_ReorderNormals(&sps->candidate, v1, v2, v3);
	if (reorderResult < 0)
	{
		return;
	}

	if (usedSegmentProjection != 0)
	{
		sps->candidateDelta.x = (s16)CTR_MipsSubLo(sps->candidate.pushOut.x, sps->candidate.hitPos.x);
		sps->candidateDelta.y = (s16)CTR_MipsSubLo(sps->candidate.pushOut.y, sps->candidate.hitPos.y);
		sps->candidateDelta.z = (s16)CTR_MipsSubLo(sps->candidate.pushOut.z, sps->candidate.hitPos.z);
	}
	else
	{
		sps->candidateDelta.x = (s16)CTR_MipsSubLo(sps->Input1.pos.x, sps->candidate.hitPos.x);
		sps->candidateDelta.y = (s16)CTR_MipsSubLo(sps->Input1.pos.y, sps->candidate.hitPos.y);
		sps->candidateDelta.z = (s16)CTR_MipsSubLo(sps->Input1.pos.z, sps->candidate.hitPos.z);
	}

	CollFixed_GteLoadR11R12(CTR_PackS16Pair(sps->candidateDelta.x, sps->candidateDelta.y));
	CollFixed_GteLoadR13R21(sps->candidateDelta.z);
	CollFixed_GteLoadVXY0(CTR_PackS16Pair(sps->candidateDelta.x, sps->candidateDelta.y));
	// NOTE(aalhendi): Retail's LWC2 retains the adjacent padding halfword too.
	CollFixed_GteLoadVZ0((s32)CTR_PackS16Pair(sps->candidateDelta.z, sps->padEA));
	CollFixed_GteMVMVA();
	s32 distanceSq = CollFixed_GteReadMAC1();

	if (CTR_MipsSubLo(distanceSq, sps->Input1.hitRadiusSquared) > 0)
	{
		return;
	}

	if ((quadFlags & QUADBLOCK_FLAG_TRIGGER) != 0)
	{
		if ((planeNear < 0) || ((CTR_MipsSubLo(planeNear, sps->Input1.hitRadius) | CTR_MipsSubLo(planeFar, sps->Input1.hitRadius)) < 0))
		{
			sps->collision.stepFlags |= (u8)quad->terrain_type;
			return;
		}
	}

	s32 distance = CTR_MipsSubLo(planeFar, planeNear);
	if (distance != 0)
	{
		distance = CTR_MipsSubLo(COLL_FRACTION_ONE, CTR_MipsDiv(CTR_MipsSll(CTR_MipsSubLo(sps->Input1.hitRadius, planeNear), 12), distance));
	}

	if (CTR_MipsSubLo(distance, sps->hitFraction) >= 0)
	{
		return;
	}

	if ((quadFlags & QUADBLOCK_FLAG_NO_COLLISION_RESPONSE) != 0)
	{
		if ((quadFlags & QUADBLOCK_FLAG_KILL_PLANE) != 0)
		{
			sps->collision.stepFlags |= COLL_STEP_FLAG_KILL_PLANE;
		}

		return;
	}

	sps->hitFraction = distance;
	sps->hitLevelTriangle.v0 = v1->pLevelVertex;
	sps->hitLevelTriangle.v1 = v2->pLevelVertex;
	sps->hitLevelTriangle.v2 = v3->pLevelVertex;

	sps->hit.hitPos = sps->candidate.hitPos;
	sps->hit.normalAxis = sps->candidate.normalAxis;
	sps->hit.plane = sps->candidate.plane;
	sps->hit.pushOut = sps->candidate.pushOut;
	sps->hit.ptrQuadblock = quad;

	sps->hit.triangleID = sps->candidate.triangleID;
	sps->hit.reorderResult = (CollTriangleClipResult)reorderResult;

	if (distance <= 0)
	{
		sps->Union.QuadBlockColl.hitPos = sps->Union.QuadBlockColl.pos;
	}
	else
	{
		CollFixed_GteLoadIR0(distance);
		CollFixed_GteLoadIR(CTR_MipsSubLo(sps->Input1.pos.x, sps->Union.QuadBlockColl.pos.x), CTR_MipsSubLo(sps->Input1.pos.y, sps->Union.QuadBlockColl.pos.y),
		                    CTR_MipsSubLo(sps->Input1.pos.z, sps->Union.QuadBlockColl.pos.z));
		CollMoved_GteGPF12();

		sps->Union.QuadBlockColl.hitPos.x = (s16)CTR_MipsAddLo(sps->Union.QuadBlockColl.pos.x, CollFixed_GteReadMAC1());
		sps->Union.QuadBlockColl.hitPos.y = (s16)CTR_MipsAddLo(sps->Union.QuadBlockColl.pos.y, CollFixed_GteReadMAC2());
		sps->Union.QuadBlockColl.hitPos.z = (s16)CTR_MipsAddLo(sps->Union.QuadBlockColl.pos.z, CollFixed_GteReadMAC3());
	}

	sps->boolDidTouchQuadblock = (s16)CTR_MipsAddLo(sps->boolDidTouchQuadblock, 1);
}
