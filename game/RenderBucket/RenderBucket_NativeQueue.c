static void RenderBucket_CopyDispatchTables(void)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();

	RenderBucket_CopyDispatchWindow(sRenderBucketDispatchTable8008a428, scratch->setupDispatch);
	RenderBucket_CopyDispatchWindow(sRenderBucketDispatchTable8008a444, scratch->primitiveState.primDispatch);
}

static void RenderBucket_WriteInstanceCallbackLabels(struct Instance *inst, u32 instFlags)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	u32 *setupTable = scratch->setupDispatch;
	u32 *primTable = scratch->primitiveState.primDispatch;
	int func01Index = ((instFlags >> 14) & 0x1c) >> 2;
	int func23Index = ((instFlags >> 18) & 0x0c) >> 2;

	// NOTE(aalhendi): Source-backs QueueDraw's retail Instance+0x5c/0x60 and
	// Instance+0x64/0x68 label stores at 0x800714b0-0x800714f8. These are retail
	// labels, not native host-callable pointers.
	inst->funcPtr[2] = (void *)(u32)sRenderBucketInstanceFunc2Table8008a460[func23Index];
	inst->funcPtr[3] = (void *)(u32)sRenderBucketInstanceFunc3Table8008a470[func23Index];
	inst->funcPtr[0] = (void *)(u32)setupTable[func01Index];
	inst->funcPtr[1] = (void *)(u32)primTable[func01Index];
}

static struct RenderBucketSplitState RenderBucket_InitSplitState(const struct ModelFrame *nextFrame)
{
	struct RenderBucketSplitState state = {0};

	state.hasNextFrame = nextFrame != 0;
	return state;
}

static s32 RenderBucket_MipsSll(int value, int shift)
{
	return (s32)((u32)value << shift);
}

static s32 RenderBucket_MipsSub(int lhs, int rhs)
{
	return (s32)((u32)lhs - (u32)rhs);
}

static s32 RenderBucket_MipsAdd(int lhs, int rhs)
{
	return (s32)((u32)lhs + (u32)rhs);
}

static int RenderBucket_AddressSub(const void *lhs, const void *rhs)
{
	return RenderBucket_MipsSub((int)(u32)(u32)lhs, (int)(u32)(u32)rhs);
}

static int RenderBucket_AddressSubOffset(const void *lhs, int rhs)
{
	return RenderBucket_MipsSub((int)(u32)(u32)lhs, rhs);
}

static int RenderBucket_HasSplitOutput(const struct RenderBucketSplitState *split)
{
	return (split->scratch68 | split->scratch6c) != 0;
}

static void RenderBucket_SelectRetailDefaultHandlers(u32 instFlags, const struct RenderBucketSplitState *split, int *drawFunc, int *uncompressFunc)
{
	if (((instFlags & 0x1000) != 0) && (split->scratch70 != 0))
	{
		*drawFunc = RB_RETAIL_DRAWFUNC_NORMAL_ALT;
		*uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_REFLECT : RB_RETAIL_UNCOMPRESS_SPLIT;
		return;
	}

	*drawFunc = RB_RETAIL_DRAWFUNC_NORMAL;
	*uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_NEXTFRAME : RB_RETAIL_UNCOMPRESS_NORMAL;
}

static void RenderBucket_SelectRetailHandlers(u32 *instFlags, const struct RenderBucketSplitState *split, int *drawFuncOut, int *uncompressFuncOut)
{
	int drawFunc;
	int uncompressFunc;

	if ((*instFlags & (SPLIT_LINE | REFLECTIVE)) != 0)
	{
		if (RenderBucket_HasSplitOutput(split) != 0)
		{
			if (split->scratch6c != 0)
			{
				drawFunc = ((*instFlags & REFLECTIVE) != 0) ? RB_RETAIL_DRAWFUNC_REFLECTION : RB_RETAIL_DRAWFUNC_SPLIT;
				if ((*instFlags & REFLECTIVE) != 0)
				{
					*instFlags |= REFLECTION_FUNC23;
				}
				uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_REFLECT : RB_RETAIL_UNCOMPRESS_SPLIT;
			}
			else if (split->scratch68 < 0)
			{
				if ((*instFlags & REFLECTIVE) != 0)
				{
					drawFunc = RB_RETAIL_DRAWFUNC_SPECIAL;
					uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_NEXTFRAME : RB_RETAIL_UNCOMPRESS_NORMAL;
				}
				else
				{
					RenderBucket_SelectRetailDefaultHandlers(*instFlags, split, &drawFunc, &uncompressFunc);
				}
			}
			else
			{
				drawFunc = ((*instFlags & REFLECTIVE) != 0) ? RB_RETAIL_DRAWFUNC_REFLECTION : RB_RETAIL_DRAWFUNC_SPLIT;
				if ((*instFlags & REFLECTIVE) != 0)
				{
					*instFlags |= REFLECTION_FUNC23;
				}
				uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_NEXTFRAME : RB_RETAIL_UNCOMPRESS_NORMAL;
			}
		}
		else
		{
			drawFunc = RB_RETAIL_DRAWFUNC_SPECIAL;
			uncompressFunc = (split->hasNextFrame != 0) ? RB_RETAIL_UNCOMPRESS_NEXTFRAME : RB_RETAIL_UNCOMPRESS_NORMAL;
		}
	}
	else
	{
		RenderBucket_SelectRetailDefaultHandlers(*instFlags, split, &drawFunc, &uncompressFunc);
	}

	// NOTE(aalhendi): Source-backs QueueDraw's retail selector branch tree at
	// 0x800713b8-0x80071498. The successful epilogue owns the field stores after
	// the render-bucket entry is queued and DRAW_SUCCESSFUL is set.
	*drawFuncOut = drawFunc;
	*uncompressFuncOut = uncompressFunc;
}

static int RenderBucket_ClampOTByteOffset(int depthBin)
{
	int byteOffset = RenderBucket_MipsSll(depthBin, 2);

	if (depthBin < 0)
	{
		return 0;
	}

	if (RenderBucket_MipsSub(byteOffset, 0xffc) > 0)
	{
		return 0xffc;
	}

	return byteOffset;
}

static int RenderBucket_WriteAlphaScale(struct Instance *inst, struct InstDrawPerPlayer *idpp, int viewDepth, u32 instFlags)
{
	int alpha = (u16)inst->alphaScale;

	// NOTE(aalhendi): Source-backs QueueDraw's 0x80070a5c depth-fade alpha gate.
	if ((instFlags & DEPTH_FADE) != 0)
	{
		int depthFade = RenderBucket_MipsSll(viewDepth, 1);
		int firstReject = RenderBucket_MipsSub(depthFade, 0x1000);

		if (firstReject > 0)
		{
			return 0;
		}

		alpha = (int)(u32)((u32)alpha + (u32)depthFade);
		if (RenderBucket_MipsSub(alpha, 0x1000) > 0)
		{
			idpp->alphaScale = (s16)alpha;
			return 0;
		}
	}

	idpp->alphaScale = (s16)alpha;
	return 1;
}

static void RenderBucket_ApplyOwnerPushBufferGate(struct Instance *inst, int playerIndex, u32 *instFlags)
{
	struct Thread *thread;
	struct Driver *driver;

	if ((*instFlags & OWNER_PUSHBUFFER_GATE) == 0)
	{
		return;
	}

	thread = inst->thread;
	// NOTE(aalhendi): Retail dereferences this owner path directly; native keeps
	// the host stable for malformed/incomplete instance ownership.
	if (thread == 0 || thread->object == 0)
	{
		return;
	}

	driver = (struct Driver *)thread->object;

	// NOTE(aalhendi): Source-backs QueueDraw's 0x800709d4 owner PB clear gate.
	if ((s8)driver->driverID == playerIndex)
	{
		*instFlags &= ~PUSHBUFFER_EXISTS;
	}
}

static int RenderBucket_PackedSxyX(u32 sxy)
{
	return (s16)sxy;
}

static int RenderBucket_PackedSxyY(u32 sxy)
{
	return (s16)(sxy >> 16);
}

static void RenderBucket_BoundsInit(struct RenderBucketBounds *bounds, u32 sxy, int depth)
{
	int x = RenderBucket_PackedSxyX(sxy);
	int y = RenderBucket_PackedSxyY(sxy);

	bounds->minX = x;
	bounds->maxX = x;
	bounds->minY = y;
	bounds->maxY = y;
	bounds->minZ = depth;
	bounds->maxZ = depth;
}

static void RenderBucket_BoundsUpdate_80071524(struct RenderBucketBounds *bounds, u32 sxy, int depth)
{
	RENDER_BUCKET_EXPAND_PROJECTED_BOUNDS(sxy, depth, bounds->minX, bounds->maxX, bounds->minY, bounds->maxY, bounds->minZ, bounds->maxZ);
}

static void RenderBucket_ProjectBoundsUpdate3(struct RenderBucketBounds *bounds, int skipFirstPoint)
{
	int sxy0 = MFC2(12);
	int depth0 = MFC2(17);
	int sxy1 = MFC2(13);
	int depth1 = MFC2(18);
	int sxy2 = MFC2(14);
	int depth2 = MFC2(19);

	if (skipFirstPoint == 0)
	{
		RenderBucket_BoundsUpdate_80071524(bounds, sxy0, depth0);
	}
	RenderBucket_BoundsUpdate_80071524(bounds, sxy1, depth1);
	RenderBucket_BoundsUpdate_80071524(bounds, sxy2, depth2);
}

static u32 RenderBucket_PackedFrameXY(struct ModelFrame *frame, struct ModelFrame *nextFrame)
{
	u32 packedXY = RenderBucket_ReadPackedWord(&frame->pos.x);
	int blendedY;
	int blendedX;

	if (nextFrame == 0)
	{
		return packedXY;
	}

	// NOTE(aalhendi): Retail QueueDraw averages current/next frame bounds at
	// 0x80070db4-0x80070df0 before the 0x3fc bbox projection.
	blendedY = RenderBucket_MipsSll(RenderBucket_MipsAdd(nextFrame->pos.y, (s32)packedXY >> 16) >> 2, 17);
	blendedX = (RenderBucket_MipsAdd(nextFrame->pos.x, (s16)packedXY) >> 1) & 0xffff;
	return blendedY | blendedX;
}

static int RenderBucket_FrameZ(struct ModelFrame *frame, struct ModelFrame *nextFrame)
{
	if (nextFrame == 0)
	{
		return frame->pos.z;
	}

	return RenderBucket_MipsAdd(frame->pos.z, nextFrame->pos.z) >> 1;
}

static void RenderBucket_ProjectFrameBounds(struct ModelFrame *frame, struct ModelFrame *nextFrame, struct PushBuffer *pb, const MATRIX *projectionMvp,
                                            struct RenderBucketBounds *bounds, int *geomScreenHalf)
{
	u32 minXY = RenderBucket_MipsSll(RenderBucket_PackedFrameXY(frame, nextFrame), 2) & 0xfff8ffff;
	u32 minZ = RenderBucket_MipsSll(RenderBucket_FrameZ(frame, nextFrame), 2);
	u32 maxXMinY = RenderBucket_MipsAdd(minXY, 0x3fc) & 0xfff8ffff;
	u32 maxXMaxY = RenderBucket_MipsAdd(maxXMinY, 0x03fc0000);
	u32 minXMaxY = RenderBucket_MipsAdd(minXY, 0x03fc0000);
	u32 maxZ = RenderBucket_MipsAdd(minZ, 0x3fc);

	// NOTE(aalhendi): Retail projects the bbox through packed GTE VXY/VZ
	// registers at 0x80071054-0x80071164 and folds min/max through helper
	// 0x80071524. Native keeps the register tuple as explicit bounds fields.
	gte_SetRotMatrix(projectionMvp);
	gte_SetTransMatrix(projectionMvp);
	gte_SetGeomOffset(pb->rect.w >> 1, pb->rect.h >> 1);
	gte_SetGeomScreen(pb->distanceToScreen_PREV);

	MTC2(minXY, 0);
	MTC2(minZ, 1);
	MTC2(maxXMinY, 2);
	MTC2(minZ, 3);
	MTC2(maxXMaxY, 4);
	MTC2(minZ, 5);
	gte_rtpt();
	RenderBucket_BoundsInit(bounds, MFC2(12), MFC2(17));
	RenderBucket_ProjectBoundsUpdate3(bounds, 1);

	MTC2(maxZ, 1);
	MTC2(maxZ, 3);
	MTC2(maxZ, 5);
	gte_rtpt();
	RenderBucket_ProjectBoundsUpdate3(bounds, 0);

	MTC2(minXMaxY, 0);
	MTC2(minZ, 1);
	MTC2(minXMaxY, 2);
	MTC2(0, 4);
	MTC2(0, 5);
	gte_rtpt();
	RenderBucket_BoundsUpdate_80071524(bounds, MFC2(12), MFC2(17));
	*geomScreenHalf = (int)CFC2(26) >> 1;
	RenderBucket_BoundsUpdate_80071524(bounds, MFC2(13), MFC2(18));
}

static int RenderBucket_AcceptProjectedBounds(const struct RenderBucketBounds *bounds, struct PushBuffer *pb, int geomScreenHalf)
{
	// NOTE(aalhendi): Retail performs these viewport/depth rejects only after the
	// PUSHBUFFER_EXISTS metadata path at 0x80071164-0x800711c8.
	if (bounds->maxX < 0)
	{
		return 0;
	}

	if (bounds->maxY < 0)
	{
		return 0;
	}

	if (RenderBucket_MipsSub(bounds->maxZ, geomScreenHalf) < 0)
	{
		return 0;
	}

	if (RenderBucket_MipsSub(bounds->minX, (u16)pb->rect.w) > 0)
	{
		return 0;
	}

	if (RenderBucket_MipsSub(bounds->minY, (u16)pb->rect.h) > 0)
	{
		return 0;
	}

	return 1;
}

static void RenderBucket_GetViewPosition(struct Instance *inst, struct PushBuffer *pb, VECTOR *viewPos)
{
	VECTOR pos;

	if ((inst->flags & SCREENSPACE_INSTANCE) != 0)
	{
		viewPos->vx = inst->matrix.t[0];
		viewPos->vy = inst->matrix.t[1];
		viewPos->vz = inst->matrix.t[2];
		return;
	}

	pos.vx = RenderBucket_MipsSub(inst->matrix.t[0], pb->pos.x);
	pos.vy = RenderBucket_MipsSub(inst->matrix.t[1], pb->pos.y);
	pos.vz = RenderBucket_MipsSub(inst->matrix.t[2], pb->pos.z);
	RenderBucket_StoreRawViewScratch(&pos);

	// NOTE(aalhendi): Source-backs QueueDraw's view-space position transform at
	// 0x80070a1c-0x80070ae0. Retail routes the camera-relative vector through the
	// PushBuffer view matrix loaded as the GTE light matrix.
	RenderBucket_GteLoadLightMatrixWords(&pb->matrix_ViewProj);
	MTC2(pos.vx, 9);
	MTC2(pos.vy, 10);
	MTC2(pos.vz, 11);
	doCOP2(0x04be012);
	viewPos->vx = MFC2(9);
	viewPos->vy = MFC2(10);
	viewPos->vz = MFC2(11);
}

static void RenderBucket_AdjustViewPositionForMvp(struct Instance *inst, VECTOR *viewPos)
{
	// NOTE(aalhendi): Retail stores raw depth for LOD, then adjusts the MVP
	// translation at 0x80070a8c-0x80070ac8. Near instances are shifted left by 2
	// to match the full-scale model matrix; DRAW_HUGE shifts that translation
	// back down.
	if ((s32)((u32)viewPos->vz - 0x1000u) < 0)
	{
		viewPos->vx = RenderBucket_MipsSll(viewPos->vx, 2);
		viewPos->vy = RenderBucket_MipsSll(viewPos->vy, 2);
		viewPos->vz = RenderBucket_MipsSll(viewPos->vz, 2);
	}

	if ((inst->flags & DRAW_HUGE) != 0)
	{
		viewPos->vx >>= 2;
		viewPos->vy >>= 2;
		viewPos->vz >>= 2;
	}
}

static void RenderBucket_StoreMvpTranslation(struct InstDrawPerPlayer *idpp, const VECTOR *viewPos)
{
	// NOTE(aalhendi): Retail writes IDPP MVP translation and GTE TRX/TRY/TRZ
	// before LOD selection, so exhausted-LOD exits keep this side effect.
	idpp->mvp.t[0] = viewPos->vx;
	idpp->mvp.t[1] = viewPos->vy;
	idpp->mvp.t[2] = viewPos->vz;
	CTC2(viewPos->vx, 5);
	CTC2(viewPos->vy, 6);
	CTC2(viewPos->vz, 7);
}

static struct ModelHeader *RenderBucket_SelectModelHeader(struct Instance *inst, struct PushBuffer *pb, int *lodIndexOut, int *lodExhaustedOut, int viewDepth)
{
	struct ModelHeader *mh;
	int headersRemaining;
	int lodIndex;
	int projectedDistance;

	*lodIndexOut = 0;
	*lodExhaustedOut = 0;

	// NOTE(aalhendi): Retail trusts ModelHeader count and will walk raw model
	// data; native keeps malformed host-side models from trapping.
	if (inst->model->numHeaders <= 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Retail reaches a raw div by GTE H here; native guards the
	// host divide-by-zero case.
	if (pb->distanceToScreen_PREV == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Retail keeps the low 32 bits of this product before dividing by GTE H.
	projectedDistance = (int)(u32)((s64)(pb->rect.w >> 1) * viewDepth) / pb->distanceToScreen_PREV;
	mh = inst->model->headers;
	headersRemaining = inst->model->numHeaders;
	lodIndex = 0;

	// NOTE(aalhendi): Retail 0x80070ae4-0x80070b34 uses transformed GTE depth,
	// GTE H, and a post-decrement s4/s5 header walk. Native keeps the same
	// comparison and walk as explicit C state.
	for (;;)
	{
		if (RenderBucket_MipsSub(projectedDistance, (u16)mh->maxDistanceLOD) < 0)
		{
			*lodIndexOut = lodIndex;
			return mh;
		}

		lodIndex++;
		headersRemaining--;
		mh++;
		if (headersRemaining == 0)
		{
			break;
		}
	}

	*lodExhaustedOut = 1;
	return 0;
}

static void RenderBucket_GteLoadRotMatrixWords(u32 m0, u32 m1, u32 m2, u32 m3, u32 m4)
{
	// NOTE(aalhendi): The retail loader consumes t3-t7, not C ABI arguments.
	MATRIX_SET_r11r12r13r14r15(m0, m1, m2, m3, m4);
}

static void RenderBucket_StoreMatrixWords(MATRIX *m, u32 m0, u32 m1, u32 m2, u32 m3, u32 m4)
{
	RenderBucket_WriteMatrixWord(m, offsetof(MATRIX, m[0][0]), m0);
	RenderBucket_WriteMatrixWord(m, offsetof(MATRIX, m[0][2]), m1);
	RenderBucket_WriteMatrixWord(m, offsetof(MATRIX, m[1][1]), m2);
	RenderBucket_WriteMatrixWord(m, offsetof(MATRIX, m[2][0]), m3);
	RenderBucket_WriteMatrixWord(m, offsetof(MATRIX, m[2][2]), m4);
}

static void RenderBucket_LoadMatrixWords(const MATRIX *m, u32 *m0, u32 *m1, u32 *m2, u32 *m3, u32 *m4)
{
	*m0 = RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][0]));
	*m1 = RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][2]));
	*m2 = RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[1][1]));
	*m3 = RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][0]));
	*m4 = RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][2]));
}

static void RenderBucket_GteLoadLightMatrixWords(const MATRIX *m)
{
	// NOTE(aalhendi): The retail loader consumes t3-t7, not C ABI arguments.
	Unknown_8006c600(RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][0])), RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][2])),
	                 RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[1][1])), RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][0])),
	                 RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][2])));
}

#include "RenderBucket_LightMatrix.c"

static void RenderBucket_BuildM3x3(struct Instance *inst, struct ModelHeader *mh, int viewDepth, struct RenderBucketMatrixState *matrixState)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;
	u32 packedScaleXY;
	int depthShift;
	int scaleXYShift;
	int scaleZShift;
	int scaleX;
	int scaleY;
	int scaleZ;
	u32 scaledX;
	u32 scaledY;
	u32 scaledZ;

	// NOTE(aalhendi): Retail 0x80070b38-0x80070c18 computes the m3x3 tuple
	// through t3/t4/t5/t6/t7, ModelHeader scale, and helper 0x8006c49c. The
	// later IDPP store happens after frame selection at 0x80070dfc.
	// NOTE(aalhendi): Retail treats MATRIX halfwords as packed GTE register words here.
	m0 = RenderBucket_ReadMatrixWord(&inst->matrix, offsetof(MATRIX, m[0][0]));
	m1 = RenderBucket_ReadMatrixWord(&inst->matrix, offsetof(MATRIX, m[0][2]));
	m2 = RenderBucket_ReadMatrixWord(&inst->matrix, offsetof(MATRIX, m[1][1]));
	m3 = RenderBucket_ReadMatrixWord(&inst->matrix, offsetof(MATRIX, m[2][0]));
	m4 = RenderBucket_ReadMatrixWord(&inst->matrix, offsetof(MATRIX, m[2][2]));
	RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);

	depthShift = (RenderBucket_MipsSub(viewDepth, 0x1000) < 0) ? 2 : 0;
	scaleXYShift = 0x12 - depthShift;
	scaleZShift = 2 - depthShift;
	packedScaleXY = RenderBucket_ReadPackedWord(&mh->scale.x);

	CTC2((packedScaleXY << 16) >> scaleXYShift, 16);
	CTC2(0, 17);
	CTC2(packedScaleXY >> scaleXYShift, 18);
	CTC2(0, 19);
	CTC2((u16)mh->scale.z >> scaleZShift, 20);

	scaleX = inst->scale.x;
	scaleY = inst->scale.y;
	scaleZ = inst->scale.z;
	if ((inst->flags & PIXEL_LOD) != 0)
	{
		int pixelScale = RenderBucket_MipsAdd(viewDepth >> 1, 0x1000);

		scaleX = RenderBucket_MipsMulLoSra12(pixelScale, scaleX);
		scaleY = RenderBucket_MipsMulLoSra12(pixelScale, scaleY);
		scaleZ = RenderBucket_MipsMulLoSra12(pixelScale, scaleZ);
	}

	MTC2(RenderBucket_PackXY(scaleX, scaleY), 0);
	MTC2(scaleZ, 1);
	doCOP2(0x04c6012);

	scaledX = MFC2(9);
	scaledY = MFC2(10);
	scaledZ = MFC2(11);
	matrixState->scratch74 = (s16)scaledX;
	matrixState->scratch76 = (s16)scaledY;
	matrixState->scratch78 = (int)scaledZ;
	// NOTE(aalhendi): Retail passes the lcv0 result as a diagonal matrix into helper 0x8006c49c.
	m0 = scaledX & 0xffff;
	m1 = 0;
	m2 = scaledY & 0xffff;
	m3 = 0;
	m4 = scaledZ & 0xffff;
	CTR_GteComposeRotationWords(&m0, &m1, &m2, &m3, &m4);
	matrixState->m0 = m0;
	matrixState->m1 = m1;
	matrixState->m2 = m2;
	matrixState->m3 = m3;
	matrixState->m4 = m4;
}

static void RenderBucket_BuildMvp(struct PushBuffer *pb, struct InstDrawPerPlayer *idpp, MATRIX *projectionMvp)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;

	// NOTE(aalhendi): Source-backs QueueDraw's normal MVP rotation path through
	// helper 0x8006c558. Split/reflection variants keep a separate projection
	// matrix because retail projects bounds through live GTE state while storing
	// a different matrix in IDPP for Execute.
	RenderBucket_LoadMatrixWords(&idpp->m3x3, &m0, &m1, &m2, &m3, &m4);
	RenderBucket_GteLoadLightMatrixWords(&pb->matrix_ViewProj);
	RenderBucket_GteMulLightMatrixColumns(&m0, &m1, &m2, &m3, &m4);
	RenderBucket_StoreMatrixWords(&idpp->mvp, m0, m1, m2, m3, m4);
	*projectionMvp = idpp->mvp;
	RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);
}

static void RenderBucket_BuildSplitViewMvp(struct PushBuffer *pb, struct InstDrawPerPlayer *idpp, MATRIX *projectionMvp)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;

	// NOTE(aalhendi): Source-backs QueueDraw 0x80070ea4-0x80070ed8. Retail
	// composes the projection matrix, stores the PushBuffer view matrix in IDPP,
	// then reloads the composed tuple for immediate bbox projection.
	RenderBucket_LoadMatrixWords(&idpp->m3x3, &m0, &m1, &m2, &m3, &m4);
	RenderBucket_GteLoadLightMatrixWords(&pb->matrix_ViewProj);
	RenderBucket_GteMulLightMatrixColumns(&m0, &m1, &m2, &m3, &m4);
	*projectionMvp = idpp->mvp;
	RenderBucket_StoreMatrixWords(projectionMvp, m0, m1, m2, m3, m4);
	RenderBucket_StoreViewMatrixForSplit(idpp);
	RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);
}

static void RenderBucket_StoreViewMatrixForSplit(struct InstDrawPerPlayer *idpp)
{
	RenderBucket_StoreMatrixWords(&idpp->mvp, CFC2(8), CFC2(9), CFC2(10), CFC2(11), CFC2(12));
}

static int RenderBucket_NeedsCustomMatrix(u32 instFlags, const struct ModelHeader *mh)
{
	return ((instFlags & CUSTOM_MATRIX) != 0) || ((mh->flags & RB_MODEL_ALWAYS_POINT_NORTH) != 0);
}

static void RenderBucket_BuildCustomMatrix(struct InstDrawPerPlayer *idpp, u32 instFlags, const struct RenderBucketMatrixState *matrixState,
                                           MATRIX *projectionMvp)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;
	int viewX = idpp->mvp.t[0];
	int viewZ = idpp->mvp.t[2];
	int length;

	// NOTE(aalhendi): Source-backs QueueDraw's 0x80070f84 custom/always-north
	// matrix producer. Retail builds a view-facing basis from TRX/TRZ, scales it
	// through helper 0x8006c49c, then applies the fixed tilt matrix before bbox
	// projection.
	if ((instFlags & REVERSE_CULL_DIRECTION) != 0)
	{
		viewX = RenderBucket_MipsSub(0, viewX);
	}

	MTC2(viewX, 9);
	MTC2(viewZ, 10);
	doCOP2(0x0a00428);
	length = SquareRoot0_stub(RenderBucket_MipsAdd(MFC2(25), MFC2(26)));
	// NOTE(aalhendi): Retail falls through to raw divs by this value; native
	// keeps the host from trapping on impossible/degenerate camera-facing input.
	if (length == 0)
	{
		return;
	}

	m0 = (u16)(RenderBucket_MipsSll(viewZ, 12) / length);
	m1 = (u16)(RenderBucket_MipsSll(viewX, 12) / length);
	m2 = 0x1000;
	m3 = (u16)RenderBucket_MipsSub(0, m1);
	m4 = m0;

	RenderBucket_GteLoadRotMatrixWords(matrixState->m0, matrixState->m1, matrixState->m2, matrixState->m3, matrixState->m4);
	CTR_GteComposeRotationWords(&m0, &m1, &m2, &m3, &m4);
	RenderBucket_GteLoadRotMatrixWords(0x1000, 0, 0xfffff600, 0, 0x1000);
	CTR_GteComposeRotationWords(&m0, &m1, &m2, &m3, &m4);
	RenderBucket_StoreMatrixWords(&idpp->mvp, m0, m1, m2, m3, m4);
	*projectionMvp = idpp->mvp;
}

static struct RenderBucketSplitState RenderBucket_BuildSplitState(struct Instance *inst, struct ModelHeader *mh, struct ModelFrame *frame,
                                                                  struct ModelFrame *nextFrame, struct PushBuffer *pb, struct InstDrawPerPlayer *idpp,
                                                                  int viewDepth, u32 *instFlags, const struct RenderBucketMatrixState *matrixState,
                                                                  MATRIX *projectionMvp)
{
	struct RenderBucketSplitState split = RenderBucket_InitSplitState(nextFrame);
	u32 matrixOr;
	int frameY;
	int baseY;
	int rawSplit;
	int splitLine;

	if ((*instFlags & SPLIT_STATE_MASK) == 0)
	{
		if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
		{
			RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
		}
		else
		{
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
		}
		return split;
	}

	if ((*instFlags & SPLIT_SPECIAL) != 0)
	{
		int specialDepth = RenderBucket_MipsSub(RenderBucket_MipsSub(viewDepth, RenderBucket_MipsSll(pb->distanceToScreen_PREV, 2)),
		                                        RenderBucket_MipsMulLoSra12(matrixState->scratch78, 1448));

		if (specialDepth < 0)
		{
			u32 m0;
			u32 m1;
			u32 m2;
			u32 m3;
			u32 m4;

			// NOTE(aalhendi): Source-backs the 0x80070edc-0x80070f48 special
			// split producer: retail stores the live composed matrix in IDPP
			// m3x3, but keeps bbox projection on the live GTE matrix.
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
			RenderBucket_LoadMatrixWords(projectionMvp, &m0, &m1, &m2, &m3, &m4);
			RenderBucket_StoreMatrixWords(&idpp->m3x3, m0, m1, m2, m3, m4);
			RenderBucket_StoreMatrixWords(&idpp->mvp, 0x1000, 0, 0x1000, 0, 0x1000);
			split.scratch70 = *instFlags;
		}
		else if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
		{
			RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
		}
		else
		{
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
		}

		return split;
	}

	if (matrixState->scratch76 == 0)
	{
		// NOTE(aalhendi): Retail reaches raw MIPS divs by this value. PS1 div
		// by zero writes HI/LO instead of trapping; see PSX-SPX CPU
		// Specifications:
		// https://psx-spx.consoledev.net/cpuspecifications/#cpu-alu-opcodes
		// Native cannot execute host C division by zero, so preserve the retail
		// reflective zero-scale path instead of selecting the special mirrored
		// handler with stale MVP state.
		if ((*instFlags & REFLECTIVE) != 0)
		{
			*instFlags &= ~PUSHBUFFER_EXISTS;
			split.scratch6c = -257;
		}

		if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
		{
			RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
		}
		else if ((*instFlags & REFLECTIVE) != 0)
		{
			RenderBucket_BuildSplitViewMvp(pb, idpp, projectionMvp);
		}
		else
		{
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
		}
		return split;
	}

	frameY = (s16)(RenderBucket_PackedFrameXY(frame, nextFrame) >> 16);
	baseY = RenderBucket_MipsAdd(inst->matrix.t[1], (frameY / matrixState->scratch76) >> 12);
	rawSplit = RenderBucket_MipsSub(inst->vertSplit, baseY);
	matrixOr = matrixState->m0 | matrixState->m1 | matrixState->m2 | matrixState->m3 | matrixState->m4;

	if (matrixOr == 0x1000)
	{
		splitLine = RenderBucket_MipsSll(RenderBucket_MipsSll(rawSplit, 12) / matrixState->scratch76, 2);
		idpp->splitLine = (s16)splitLine;
		split.scratch68 = splitLine;
		*instFlags &= ~PUSHBUFFER_EXISTS;
		if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
		{
			RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
		}
		else
		{
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
		}
		return split;
	}

	splitLine = RenderBucket_MipsSll(rawSplit, 2);
	idpp->splitLine = (s16)splitLine;
	if (((*instFlags & REFLECTIVE) == 0) && (RenderBucket_MipsAdd(splitLine, 362) < 0))
	{
		if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
		{
			RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
		}
		else
		{
			RenderBucket_BuildMvp(pb, idpp, projectionMvp);
		}
		return split;
	}

	*instFlags &= ~PUSHBUFFER_EXISTS;
	split.scratch6c = -257;

	if (RenderBucket_NeedsCustomMatrix(*instFlags, mh) != 0)
	{
		RenderBucket_BuildCustomMatrix(idpp, *instFlags, matrixState, projectionMvp);
	}
	else
	{
		RenderBucket_BuildSplitViewMvp(pb, idpp, projectionMvp);
	}

	return split;
}

static int RenderBucket_AllocateOTRange(struct RenderBucketQueueState *queueState, struct PushBuffer *pb, int minDepth, int maxDepth, int viewDepth,
                                        int depthBias, int usePushBuffer)
{
	u32 *rangeStart;
	u32 *rangeEnd;
	u32 *newCurr;
	u32 *otSlot;
	u32 prevOtSlotHead;
	int range;
	int byteOffset;

	// NOTE(aalhendi): Retail consumes the OT allocator scratch pointers
	// directly; native keeps malformed host-side render state from trapping.
	if (queueState->otCurr == 0)
	{
		return 0;
	}

	if (queueState->otEndMinusOne == 0)
	{
		return 0;
	}

	if ((usePushBuffer == 0) && (queueState->otBase == 0))
	{
		return 0;
	}

	range = RenderBucket_MipsSub(maxDepth, minDepth);
	// NOTE(aalhendi): Retail reaches allocation with cull-ordered depths and
	// does not guard this separately.
	if (range < 0)
	{
		return 0;
	}

	rangeStart = queueState->otCurr;
	rangeEnd = rangeStart + range;
	newCurr = rangeEnd + 1;

	// NOTE(aalhendi): Retail callers seed scratch 0x38 with `otMem->end - 4`;
	// QueueDraw rejects when `(end - 4) - newCurr <= 0` at 0x80071230-0x80071234.
	if (RenderBucket_AddressSub(queueState->otEndMinusOne, newCurr) <= 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Retail 0x80071218-0x800712f4 links per-instance OT ranges
	// by writing raw 24-bit primitive tags. Native uses the same tag-chain shape
	// with explicit C pointer masking.
	queueState->otCurr = newCurr;

	byteOffset = RenderBucket_ClampOTByteOffset(RenderBucket_MipsAdd(viewDepth >> 6, depthBias));

	if (usePushBuffer != 0)
	{
		// NOTE(aalhendi): Source-backs QueueDraw 0x800712bc-0x800712c8.
		// PUSHBUFFER_EXISTS reuses PushBuffer 0xf4/0xf8/0xfc as range
		// start/end/byte-offset metadata after DecalMP seeds ptrOT.
		pb->ptrOT = rangeStart;
		pb->renderBucketOTRangeEnd = rangeEnd;
		pb->renderBucketOTByteOffset = byteOffset;
		rangeStart[0] = 0;
	}
	else
	{
		otSlot = RenderBucket_OTSlotAtByteOffset(queueState->otBase, byteOffset);
		prevOtSlotHead = otSlot[0];
		// NOTE(aalhendi): Retail stores the OT slot before rangeStart[0].
		otSlot[0] = RenderBucket_OTAddress(rangeEnd);
		rangeStart[0] = prevOtSlotHead;
	}

	{
		u32 *entry = rangeStart;
		for (; entry != rangeEnd; entry++)
		{
			entry[1] = RenderBucket_OTAddress(entry);
		}
	}

	return RenderBucket_AddressSubOffset(rangeStart, RenderBucket_MipsSll(minDepth, 2));
}

static void RenderBucket_UpdatePushBufferMetadata(struct PushBuffer *pb, const struct RenderBucketBounds *bounds, u32 *instFlags)
{
	int width;
	int height;
	int packedWidth;

	if ((*instFlags & PUSHBUFFER_EXISTS) == 0)
	{
		return;
	}

	// NOTE(aalhendi): Retail 0x80071164-0x800711c8 writes projected screen
	// pos/size to PushBuffer 0x100/0x104 and clears PUSHBUFFER_EXISTS when the
	// projected bounds exceed the small-buffer constraints.
	width = RenderBucket_MipsSub(bounds->maxX, bounds->minX);
	height = RenderBucket_MipsSub(bounds->maxY, bounds->minY);
	packedWidth = (u16)width;
	pb->renderBucketScreenPos.packed = RenderBucket_PackXY(bounds->minX, bounds->minY);
	pb->renderBucketScreenSize.packed = RenderBucket_PackXY(width, height);

	if ((bounds->minX < 0) || (bounds->minY < 0) || (RenderBucket_MipsSub(height, 0x40) > 0) || (RenderBucket_MipsSub(packedWidth, 0x60) > 0) ||
	    (RenderBucket_MipsSub(bounds->maxX, (s16)pb->rect.w) >= 0) || (RenderBucket_MipsSub(bounds->maxY, (s16)pb->rect.h) >= 0))
	{
		*instFlags &= ~PUSHBUFFER_EXISTS;
	}
}

static int RenderBucket_ShouldAllocateSecondaryRange(u32 instFlags, const struct RenderBucketSplitState *split)
{
	if ((instFlags & PUSHBUFFER_EXISTS) != 0)
	{
		return 0;
	}

	if ((instFlags & (SPLIT_LINE | REFLECTIVE)) == 0)
	{
		return 0;
	}

	if ((instFlags & REFLECTIVE) != 0)
	{
		return 1;
	}

	// NOTE(aalhendi): Source-backs QueueDraw's secondary-range gate at
	// 0x80071300-0x80071320 using the split/reflection producer state.
	return RenderBucket_HasSplitOutput(split);
}

static int RenderBucket_BuildDepthRange(struct Instance *inst, struct ModelFrame *frame, struct ModelFrame *nextFrame, struct PushBuffer *pb,
                                        struct InstDrawPerPlayer *idpp, struct RenderBucketQueueState *queueState, int viewDepth, int normalDepthBias,
                                        int secondaryDepthBias, u32 *instFlags, const struct RenderBucketSplitState *split, const MATRIX *projectionMvp)
{
	struct RenderBucketBounds bounds;
	int primaryRange;
	int secondaryRange;
	int geomScreenHalf;
	int minDepth;
	int maxDepth;

	(void)inst;
	RenderBucket_ProjectFrameBounds(frame, nextFrame, pb, projectionMvp, &bounds, &geomScreenHalf);
	RenderBucket_UpdatePushBufferMetadata(pb, &bounds, instFlags);
	if (RenderBucket_AcceptProjectedBounds(&bounds, pb, geomScreenHalf) == 0)
	{
		return 0;
	}

	if ((*instFlags & RB_INSTANCE_SKIP_OT_RANGE) != 0)
	{
		// NOTE(aalhendi): Source-backs QueueDraw 0x800711f4-0x80071200. Retail
		// still performs bbox projection/cull, then skips OT range allocation.
		// If split/reflection selection runs, 0x800713c8 stores the stale t1
		// value from the cull path, which is still the unsigned viewport height.
		if ((*instFlags & (SPLIT_LINE | REFLECTIVE)) != 0)
		{
			idpp->otRangeSecondary = (u16)pb->rect.h;
		}
		return 1;
	}

	minDepth = RenderBucket_MipsAdd(bounds.minZ >> 5, -2);
	maxDepth = RenderBucket_MipsAdd(bounds.maxZ >> 5, 1);

	idpp->depthOffset[0] = minDepth;
	idpp->depthOffset[1] = maxDepth;

	primaryRange = RenderBucket_AllocateOTRange(queueState, pb, minDepth, maxDepth, viewDepth, normalDepthBias, (*instFlags & PUSHBUFFER_EXISTS) != 0);
	if (primaryRange == 0)
	{
		return 0;
	}

	idpp->otRangeNormal = primaryRange;
	idpp->otRangeSecondary = primaryRange;

	if (RenderBucket_ShouldAllocateSecondaryRange(*instFlags, split) != 0)
	{
		// NOTE(aalhendi): Retail QueueDraw allocates this distinct
		// reflected/split OT range at 0x80071320-0x800713b4 with signed
		// Instance.depthBiasSecondary as the second depth bias. The allocation predicate is
		// source-backed through RenderBucketSplitState.
		secondaryRange = RenderBucket_AllocateOTRange(queueState, pb, minDepth, maxDepth, viewDepth, secondaryDepthBias, 0);
		if (secondaryRange == 0)
		{
			return 0;
		}

		idpp->otRangeSecondary = secondaryRange;
	}

	return 1;
}

static void RenderBucket_StoreInstanceAnimWord(struct Instance *inst, int frame)
{
	// NOTE(aalhendi): Retail QueueDraw uses `sw` at Instance+0x54, so this
	// intentionally writes the full animFrame/vertSplit word.
	RenderBucket_WritePackedWord((u8 *)inst + offsetof(struct Instance, animFrame), (u32)frame);
}

static void RenderBucket_AdvanceInstanceAnimWord(struct Instance *inst, int gameMode1, int playerIndex, int lastFrame, u32 *queuedFlags)
{
	int frame;

	if (gameMode1 != 0)
	{
		return;
	}

	// NOTE(aalhendi): Retail tests `sp == s8`; caller `s8 = inst + player*0x88`.
	if (playerIndex != 0)
	{
		return;
	}

	if (lastFrame < 0)
	{
		return;
	}

	if ((*queuedFlags & 0x30) == 0)
	{
		return;
	}

	frame = (u16)inst->animFrame;

	if ((*queuedFlags & 0x20) == 0)
	{
		if (RenderBucket_MipsSub(lastFrame, frame) > 0)
		{
			frame = RenderBucket_MipsAdd(frame, 1);
		}
		else
		{
			frame = 0;
		}
	}

	else if ((*queuedFlags & 0x10) != 0)
	{
		if (RenderBucket_MipsSub(lastFrame, frame) > 0)
		{
			frame = RenderBucket_MipsAdd(frame, 1);
		}
		else
		{
			*queuedFlags &= ~0x10;
			frame = RenderBucket_MipsAdd(lastFrame, -1);
		}
	}

	else
	{
		if (frame > 0)
		{
			frame = RenderBucket_MipsAdd(frame, -1);
		}
		else
		{
			*queuedFlags |= 0x10;
			frame = 1;
		}
	}

	RenderBucket_StoreInstanceAnimWord(inst, frame);
}

static struct ModelFrame *RenderBucket_GetFrame(struct Instance *inst, struct ModelHeader *mh, struct ModelFrame **nextFrameOut, int *deltaArrayOut,
                                                int *lastFrameAdvanceOut)
{
	struct ModelAnim *anim;
	int frameIndex;
	int lastFrame;
	int hasNextFrame;
	u16 frameSize;
	u8 *firstFrame;
	struct ModelFrame *currentFrame;

	*nextFrameOut = 0;
	*deltaArrayOut = 0;
	*lastFrameAdvanceOut = -1;

	if (mh->ptrAnimations == 0)
	{
		*deltaArrayOut = mh->unk3;
		return mh->ptrFrameData;
	}

	anim = RenderBucket_GetAnim(inst, mh);
	// NOTE(aalhendi): Retail uses the selected animation pointer directly;
	// native tolerates sparse host-side model data while keeping PSX behavior
	// as the default path.
	if (anim == 0)
	{
		return 0;
	}
	if (anim->numFrames == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Retail 0x80070ca0-0x80070dfc checks ptrAnimations first,
	// then carries current/next frame through s6/s1 plus ptrDeltaArray through
	// IDPP 0xd4. Native keeps those values as explicit return values.
	*deltaArrayOut = (int)anim->ptrDeltaArray;
	frameIndex = (u16)inst->animFrame;
	lastFrame = (anim->numFrames & 0x7fff) - 1;
	*lastFrameAdvanceOut = lastFrame;
	hasNextFrame = 0;

	if ((s16)anim->numFrames < 0)
	{
		lastFrame >>= 1;
		hasNextFrame = frameIndex & 1;
		frameIndex >>= 1;
	}

	if (RenderBucket_MipsSub(lastFrame, frameIndex) < 0)
	{
		frameIndex = lastFrame;
	}

	firstFrame = RenderBucket_ModelAnimFirstFrameBytes(anim);
	frameSize = (u16)anim->frameSize;
	currentFrame = RenderBucket_ModelFrameAtByteOffset(firstFrame, RenderBucket_MipsMultuLo((u32)frameIndex, frameSize));

	if (hasNextFrame != 0)
	{
		*nextFrameOut = RenderBucket_ModelFrameAtByteOffset((u8 *)currentFrame, frameSize);
	}

	return currentFrame;
}

static struct RenderBucketEntry *RenderBucket_QueueDraw(struct Instance *inst, struct RenderBucketEntry *rbi, int playerIndex, u32 lodMask, int gameMode1,
                                                        struct RenderBucketQueueState *queueState)
{
	struct ModelHeader *mh;
	struct ModelFrame *frame;
	struct ModelFrame *nextFrame;
	struct InstDrawPerPlayer *idpp;
	struct Instance *instPlayerBase;
	struct PushBuffer *pb;
	struct RenderBucketMatrixState matrixState;
	struct RenderBucketSplitState split;
	MATRIX projectionMvp;
	u32 queuedFlags;
	int deltaArray;
	int lastFrameAdvance;
	int lodIndex;
	int lodExhausted;
	int normalDepthBias;
	int secondaryDepthBias;
	int viewDepth;
	int drawFunc;
	int uncompressFunc;
	VECTOR viewPos;

	// NOTE(aalhendi): Retail QueueDraw consumes implicit scratchpad/register
	// state from QueueLev/QueueNonLev. Native spells the verified same state out
	// as C parameters and RenderBucketQueueState.

	// NOTE(aalhendi): Retail callers provide a valid visible-list instance and
	// model; native keeps malformed host-side lists from trapping.
	if (inst == 0)
	{
		return rbi;
	}

	if (inst->model == 0)
	{
		return rbi;
	}

	if (inst->model->headers == 0)
	{
		return rbi;
	}

	queuedFlags = inst->flags;
	instPlayerBase = RenderBucket_InstancePlayerBase(inst, playerIndex);
	idpp = RenderBucket_InstancePlayerIdpp(instPlayerBase);
	pb = idpp->pushBuffer;

	if ((queuedFlags & lodMask) == 0)
	{
		// NOTE(aalhendi): Retail 0x80070950-0x80070964 exits through the common
		// epilogue and still stores the current gp flags to IDPP+0xb8.
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	if (pb == 0)
	{
		// NOTE(aalhendi): Retail 0x80070964 reaches the same epilogue store.
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	if (queueState->lastPushBuffer != pb)
	{
		// NOTE(aalhendi): Retail 0x80070968-0x800709d0 refreshes scratch
		// `at+0x30` from PushBuffer+0xf4 only when the PushBuffer changes.
		queueState->lastPushBuffer = pb;
		queueState->otBase = pb->ptrOT;
	}

	RenderBucket_ApplyOwnerPushBufferGate(inst, playerIndex, &queuedFlags);
	RenderBucket_GetViewPosition(inst, pb, &viewPos);
	viewDepth = viewPos.vz;
	if (RenderBucket_WriteAlphaScale(inst, idpp, viewDepth, queuedFlags) == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	RenderBucket_AdjustViewPositionForMvp(inst, &viewPos);
	RenderBucket_StoreMvpTranslation(idpp, &viewPos);
	mh = RenderBucket_SelectModelHeader(inst, pb, &lodIndex, &lodExhausted, viewDepth);
	if (mh == 0)
	{
		if (lodExhausted != 0)
		{
			// NOTE(aalhendi): Source-backs the no-LOD branch at 0x80070b28.
			idpp->mh = 0;
		}
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	idpp->mh = mh;
	idpp->lodIndex = lodIndex;
	normalDepthBias = RenderBucket_SignExtendByte(inst->depthBiasNormal);
	secondaryDepthBias = RenderBucket_SignExtendByte(inst->depthBiasSecondary);
	RenderBucket_BuildM3x3(inst, mh, viewDepth, &matrixState);
	RenderBucket_AdjustDepthBiasForNormal(inst, playerIndex, &normalDepthBias, &secondaryDepthBias);

	frame = RenderBucket_GetFrame(inst, mh, &nextFrame, &deltaArray, &lastFrameAdvance);
	idpp->ptrDeltaArray = deltaArray;
	// NOTE(aalhendi): Retail uses the selected frame pointer directly; native
	// tolerates incomplete host-side model data.
	if (frame == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	RenderBucket_AdvanceInstanceAnimWord(inst, gameMode1, playerIndex, lastFrameAdvance, &queuedFlags);
	idpp->ptrCurrFrame = frame;
	idpp->ptrNextFrame = nextFrame;
	RenderBucket_StoreMatrixWords(&idpp->m3x3, matrixState.m0, matrixState.m1, matrixState.m2, matrixState.m3, matrixState.m4);
	split = RenderBucket_BuildSplitState(inst, mh, frame, nextFrame, pb, idpp, viewDepth, &queuedFlags, &matrixState, &projectionMvp);

	if (RenderBucket_BuildDepthRange(inst, frame, nextFrame, pb, idpp, queueState, viewDepth, normalDepthBias, secondaryDepthBias, &queuedFlags, &split,
	                                 &projectionMvp) == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	RenderBucket_SelectRetailHandlers(&queuedFlags, &split, &drawFunc, &uncompressFunc);
	rbi->inst = inst;
	rbi->instPlayerBase = instPlayerBase;
	queuedFlags |= DRAW_SUCCESSFUL;
	idpp->unkEC = drawFunc;
	idpp->unkF0 = uncompressFunc;
	RenderBucket_WriteInstanceCallbackLabels(inst, queuedFlags);
	idpp->ptrCommandList = mh->ptrCommandList;
	idpp->ptrTexLayout = mh->ptrTexLayout;
	idpp->ptrColorLayout = (u32)mh->ptrColors;
	idpp->instFlags = queuedFlags;
	return rbi + 1;
}

void *RenderBucket_QueueLevInstances(struct CameraDC *cDC, struct OTMem *otState, void *rbi, u32 lodMask, u8 numPlyr, int gameMode1)
{
	struct RenderBucketEntry *entry = (struct RenderBucketEntry *)rbi;
	struct RenderBucketQueueState queueState = {0};
	int count = (int)(u8)numPlyr;

	// Retail enters QueueDraw through a scratch/register
	// ABI; native passes the same state as explicit C parameters.
	RenderBucket_CopyDispatchTables();

	if (otState != 0)
	{
		queueState.otCurr = otState->cursor;
		queueState.otEndMinusOne = otState->end - 1;
	}

	{
		int player = count - 1;
		for (; player >= 0; player--)
		{
			struct Instance **visInstSrc = cDC[player].visInstSrc;

			if (visInstSrc == 0)
			{
				continue;
			}

			for (; *visInstSrc != 0; visInstSrc++)
			{
				entry = RenderBucket_QueueDraw(*visInstSrc, entry, player, lodMask, gameMode1, &queueState);
			}
		}
	}

	if (otState != 0)
	{
		otState->cursor = queueState.otCurr;
	}

	return entry;
}

void *RenderBucket_QueueNonLevInstances(struct Item *item, struct OTMem *otState, void *rbi, u32 lodMask, u8 numPlyr, int gameMode1)
{
	struct RenderBucketEntry *entry = (struct RenderBucketEntry *)rbi;
	struct RenderBucketQueueState queueState = {0};
	int count = (int)(u8)numPlyr;

	// Retail enters QueueDraw through a scratch/register
	// ABI; native passes the same state as explicit C parameters.
	RenderBucket_CopyDispatchTables();

	if (otState != 0)
	{
		queueState.otCurr = otState->cursor;
		queueState.otEndMinusOne = otState->end - 1;
	}

	{
		int player = count - 1;
		for (; player >= 0; player--)
		{
			struct Item *curr = item;
			for (; curr != 0; curr = curr->next)
			{
				entry = RenderBucket_QueueDraw((struct Instance *)curr, entry, player, lodMask, gameMode1, &queueState);
			}
		}
	}

	if (otState != 0)
	{
		otState->cursor = queueState.otCurr;
	}

	return entry;
}
