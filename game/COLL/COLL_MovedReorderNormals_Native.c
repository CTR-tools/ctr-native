
// The COLL unity supplies CollTriangleProjection and CollMoved_SelectProjection
// before this include; retain that helper and the maintained call chronology.
s32 COLL_MOVED_TRIANGL_ReorderNormals(struct BspSearchResult *candidate, struct BspSearchVertex *v1, struct BspSearchVertex *v2, struct BspSearchVertex *v3)
{
	struct BspSearchVertex *baryV2 = v2;
	struct BspSearchVertex *baryV3 = v3;
	struct CollTriangleProjection projection;
	s32 baryA = COLL_FRACTION_INVALID;
	s32 baryB = COLL_FRACTION_INVALID;

	CollMoved_SelectProjection(candidate->normalAxis, candidate, v1, &baryV2, &baryV3, &projection);

	if (projection.firstA == 0)
	{
		if (projection.firstB == 0)
		{
			return COLL_TRIANGLE_CLIP_MISS;
		}

		baryB = CTR_MipsDiv(CTR_MipsSll(projection.firstHit, 12), projection.firstB);

		if (projection.secondA != 0)
		{
			baryA = CTR_MipsDiv(CTR_MipsSubLo(CTR_MipsSll(projection.secondHit, 12), CTR_MipsMulLo(baryB, projection.secondB)), projection.secondA);
		}
	}
	else
	{
		s32 denom = CTR_MipsSra(CTR_MipsSubLo(CTR_MipsMulLo(projection.secondB, projection.firstA), CTR_MipsMulLo(projection.firstB, projection.secondA)), 6);

		if (denom != 0)
		{
			baryB = CTR_MipsDiv(
			    CTR_MipsSll(CTR_MipsSubLo(CTR_MipsMulLo(projection.secondHit, projection.firstA), CTR_MipsMulLo(projection.firstHit, projection.secondA)), 6),
			    denom);
			baryA = CTR_MipsDiv(CTR_MipsSubLo(CTR_MipsSll(projection.firstHit, 12), CTR_MipsMulLo(baryB, projection.firstB)), projection.firstA);
		}
	}

	if (baryA == COLL_FRACTION_INVALID)
	{
		return COLL_TRIANGLE_CLIP_MISS;
	}

	s32 sum = CTR_MipsSubLo(CTR_MipsAddLo(baryA, baryB), COLL_FRACTION_ONE);

	if (baryA < 0)
	{
		if (baryB < 0)
		{
			candidate->hitPos = v1->pos;
			return COLL_TRIANGLE_CLIP_V1;
		}

		if (sum >= 0)
		{
			candidate->hitPos = baryV3->pos;
			return COLL_TRIANGLE_CLIP_V3;
		}

		COLL_FIXED_TRIANGL_Barycentrics(&candidate->hitPos, &v1->pos, &baryV3->pos, &candidate->pushOut);
		return COLL_TRIANGLE_CLIP_EDGE_V1_V3;
	}

	if (baryB >= 0)
	{
		if (sum <= 0)
		{
			candidate->hitPos = candidate->pushOut;
			return COLL_TRIANGLE_CLIP_FACE;
		}

		COLL_FIXED_TRIANGL_Barycentrics(&candidate->hitPos, &baryV2->pos, &baryV3->pos, &candidate->pushOut);
		return COLL_TRIANGLE_CLIP_EDGE_V2_V3;
	}

	if (sum >= 0)
	{
		candidate->hitPos = baryV2->pos;
		return COLL_TRIANGLE_CLIP_V2;
	}

	COLL_FIXED_TRIANGL_Barycentrics(&candidate->hitPos, &v1->pos, &baryV2->pos, &candidate->pushOut);
	return COLL_TRIANGLE_CLIP_EDGE_V1_V2;
}
