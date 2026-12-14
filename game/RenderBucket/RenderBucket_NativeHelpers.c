struct RenderBucketEntry
{
	struct Instance *inst;
	struct Instance *instPlayerBase;
};

struct RenderBucketQueueState
{
	struct PushBuffer *lastPushBuffer;
	u32 *otBase;
	u32 *otCurr;
	u32 *otEndMinusOne;
};
CTR_STATIC_ASSERT(sizeof(struct RenderBucketEntry) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketEntry, inst) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketEntry, instPlayerBase) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct Item, next) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct Item, prev) == 0x4);
CTR_STATIC_ASSERT(sizeof(struct Item) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct CameraDC, visInstSrc) == 0x28);
CTR_STATIC_ASSERT(sizeof(struct CameraDC) == 0xdc);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_2D_ARRAY(MATRIX, m, 0, 0) == 0x0);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_2D_ARRAY(MATRIX, m, 0, 2) == 0x4);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_2D_ARRAY(MATRIX, m, 1, 1) == 0x8);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_2D_ARRAY(MATRIX, m, 2, 0) == 0xc);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_2D_ARRAY(MATRIX, m, 2, 2) == 0x10);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(MATRIX, t, 0) == 0x14);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(MATRIX, t, 1) == 0x18);
CTR_STATIC_ASSERT(CTR_OFFSET_OF_ARRAY(MATRIX, t, 2) == 0x1c);
CTR_STATIC_ASSERT(sizeof(MATRIX) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct ModelFrame, pos.x) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct ModelFrame, pos.y) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct ModelFrame, pos.z) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct ModelFrame, vertexOffset) == 0x18);
CTR_STATIC_ASSERT(sizeof(struct ModelFrame) == 0x1c);
CTR_STATIC_ASSERT(offsetof(struct Thread, object) == 0x30);
CTR_STATIC_ASSERT(offsetof(struct Driver, driverID) == 0x4a);
CTR_STATIC_ASSERT(offsetof(struct Model, numHeaders) == 0x12);
CTR_STATIC_ASSERT(offsetof(struct Model, headers) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, maxDistanceLOD) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, flags) == 0x16);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, scale) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, ptrCommandList) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, ptrFrameData) == 0x24);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, ptrTexLayout) == 0x28);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, ptrColors) == 0x2c);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, unk3) == 0x30);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, numAnimations) == 0x34);
CTR_STATIC_ASSERT(offsetof(struct ModelHeader, ptrAnimations) == 0x38);
CTR_STATIC_ASSERT(sizeof(struct ModelHeader) == 0x40);
CTR_STATIC_ASSERT(offsetof(struct ModelAnim, numFrames) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct ModelAnim, frameSize) == 0x12);
CTR_STATIC_ASSERT(offsetof(struct ModelAnim, ptrDeltaArray) == 0x14);
CTR_STATIC_ASSERT(sizeof(struct ModelAnim) == 0x18);
CTR_STATIC_ASSERT(sizeof(u32) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct PushBuffer, pos.x) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct PushBuffer, pos.y) == 0x2);
CTR_STATIC_ASSERT(offsetof(struct PushBuffer, pos.z) == 0x4);

typedef struct
{
	u8 x;
	u8 y;
	u8 z;
} RenderBucketCompVertex;

typedef struct
{
	u8 x;
	u8 y;
	u8 z;
	u8 w;
} RenderBucketVertex;

struct RenderBucketPackedVertex
{
	u32 xy;
	u32 z;
};

enum
{
	RENDER_BUCKET_PAYLOAD_SCRATCH_OFFSET = 0x140,
};

CTR_STATIC_ASSERT(sizeof(struct RenderBucketPackedVertex) == 0x8);

struct RenderBucketUncompressResult
{
	struct RenderBucketPackedVertex packed;
	int color;
};

struct RenderBucketSplitVertex
{
	u32 xy;
	u32 z;
	u32 color;
	u16 uv;
	s16 splitDist;
	u32 sxy;
	u32 sz;
};

CTR_STATIC_ASSERT(sizeof(struct RenderBucketSplitVertex) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, xy) == 0x0);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, z) == 0x4);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, color) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, uv) == 0xc);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, splitDist) == 0xe);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, sxy) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitVertex, sz) == 0x14);

struct RenderBucketGhostMaskPacket
{
	u32 tag;
	u32 drawMode;
	u32 pad;
	u32 colorAndCode;
	u32 xy0;
	u32 xy1;
	u32 xy2;
};

struct RenderBucketTaglessG3
{
	u32 color0AndCode;
	u32 xy0;
	u32 color1;
	u32 xy1;
	u32 color2;
	u32 xy2;
};

struct RenderBucketTaglessGT3
{
	u32 color0AndCode;
	u32 xy0;
	u32 uv0;
	u32 color1;
	u32 xy1;
	u32 uv1;
	u32 color2;
	u32 xy2;
	u32 uv2;
};

struct RenderBucketGhostFlatPacket
{
	struct RenderBucketGhostMaskPacket mask;
	u32 drawMode;
	u32 pad;
	struct RenderBucketTaglessG3 body;
};

struct RenderBucketGhostTexturedPacket
{
	struct RenderBucketGhostMaskPacket mask;
	struct RenderBucketTaglessGT3 body;
};

CTR_STATIC_ASSERT(sizeof(struct RenderBucketGhostMaskPacket) == 0x1C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, tag) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, drawMode) == 0x04);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, pad) == 0x08);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, colorAndCode) == 0x0C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, xy0) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, xy1) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostMaskPacket, xy2) == 0x18);

CTR_STATIC_ASSERT(sizeof(struct RenderBucketTaglessG3) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, color0AndCode) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, xy0) == 0x04);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, color1) == 0x08);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, xy1) == 0x0C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, color2) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessG3, xy2) == 0x14);

CTR_STATIC_ASSERT(sizeof(struct RenderBucketTaglessGT3) == 0x24);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, color0AndCode) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, xy0) == 0x04);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, uv0) == 0x08);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, color1) == 0x0C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, xy1) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, uv1) == 0x14);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, color2) == 0x18);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, xy2) == 0x1C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketTaglessGT3, uv2) == 0x20);

CTR_STATIC_ASSERT(sizeof(struct RenderBucketGhostFlatPacket) == 0x3C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostFlatPacket, mask) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostFlatPacket, drawMode) == 0x1C);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostFlatPacket, pad) == 0x20);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostFlatPacket, body) == 0x24);

CTR_STATIC_ASSERT(sizeof(struct RenderBucketGhostTexturedPacket) == 0x40);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostTexturedPacket, mask) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketGhostTexturedPacket, body) == 0x1C);

#define RB_RETAIL_INST_FUNC3_SPLIT_WHITE  ((u32)0x8006d404U)
#define RB_RETAIL_INST_FUNC3_SPLIT_INTERP ((u32)0x8006d428U)

struct RenderBucketBounds
{
	int minX;
	int maxX;
	int minY;
	int maxY;
	int minZ;
	int maxZ;
};

struct RenderBucketSplitState
{
	int hasNextFrame;
	int scratch68;
	int scratch6c;
	int scratch70;
};

struct RenderBucketMatrixState
{
	int scratch74;
	int scratch76;
	int scratch78;
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;
};

struct RenderBucketProjectedRegs
{
	u32 sxy0;
	u32 sz1;
	u32 sxy1;
	u32 sz2;
	u32 sxy2;
	u32 sz3;
};

struct RenderBucketDrawContext
{
	struct Instance *inst;
	struct InstDrawPerPlayer *idpp;
	struct PushBuffer *pb;
	struct PrimMem *primMem;
	struct ModelHeader *mh;
	struct ModelFrame *mf;
	struct ModelAnim *anim;
	char *vertData;
	char *nextVertData;
	RenderBucketVertex tempCoords[4];
	struct RenderBucketPackedVertex tempPacked[4];
	struct RenderBucketSplitVertex tempSplit[4];
	struct RenderBucketProjectedRegs specialMirrorRegs;
	int tempColor[4];
	RenderBucketVertex stack[256];
	struct RenderBucketPackedVertex packedStack[256];
	int bitIndex;
	int nextBitIndex;
	int x_alu;
	int y_alu;
	int z_alu;
	int x_next_alu;
	int y_next_alu;
	int z_next_alu;
	int stripLength;
	u32 primCommand;
	int vertexIndex;
	int splitPlane;
	int waterSplitSide;
};

enum
{
	RENDER_BUCKET_TEX_WORD0_OFFSET = 0,
	RENDER_BUCKET_TEX_WORD1_OFFSET = offsetof(struct TextureLayout, u1) - offsetof(struct TextureLayout, u0),
	RENDER_BUCKET_TEX_WORD2_OFFSET = offsetof(struct TextureLayout, u2) - offsetof(struct TextureLayout, u0),
};

static u32 RenderBucket_ReadPackedWord(const void *src)
{
	const u8 *bytes = (const u8 *)src;

	return (u32)bytes[0] | ((u32)bytes[1] << 8) | ((u32)bytes[2] << 16) | ((u32)bytes[3] << 24);
}

static void RenderBucket_WritePackedWord(void *dst, u32 value)
{
	u8 *bytes = (u8 *)dst;

	bytes[0] = (u8)value;
	bytes[1] = (u8)(value >> 8);
	bytes[2] = (u8)(value >> 16);
	bytes[3] = (u8)(value >> 24);
}

static u32 RenderBucket_ReadMatrixWord(const MATRIX *m, u32 offset)
{
	return RenderBucket_ReadPackedWord((const u8 *)m + offset);
}

static void RenderBucket_WriteMatrixWord(MATRIX *m, u32 offset, u32 value)
{
	RenderBucket_WritePackedWord((u8 *)m + offset, value);
}

static u32 RenderBucket_ReadTextureWord(const struct TextureLayout *tex, u32 offset)
{
	return RenderBucket_ReadPackedWord((const u8 *)&tex->u0 + offset);
}

static u32 *RenderBucket_OTSlotAtByteOffset(u32 *otBase, int byteOffset)
{
	return otBase + ((u32)byteOffset >> 2);
}

static u8 *RenderBucket_ModelAnimFirstFrameBytes(struct ModelAnim *anim)
{
	return (u8 *)anim + sizeof(struct ModelAnim);
}

static struct ModelFrame *RenderBucket_ModelFrameAtByteOffset(u8 *base, u32 byteOffset)
{
	return (struct ModelFrame *)(void *)(base + byteOffset);
}

static struct Instance *RenderBucket_InstancePlayerBase(struct Instance *inst, int playerIndex)
{
	return (struct Instance *)(void *)((u8 *)inst + (playerIndex * sizeof(struct InstDrawPerPlayer)));
}

static struct InstDrawPerPlayer *RenderBucket_InstancePlayerIdpp(struct Instance *instPlayerBase)
{
	return (struct InstDrawPerPlayer *)(void *)((u8 *)instPlayerBase + sizeof(struct Instance));
}

static int RenderBucket_SignExtendBits(u32 value, int bits)
{
	int shift = 32 - bits;
	return (s32)(value << shift) >> shift;
}

static int RenderBucket_GetSignedBits(const u8 *vertData, int *bitIndex, int bits)
{
	int const b = *bitIndex >> 5;
	int const e = 32 - bits;
	int const s = e - (*bitIndex & 31);
	u32 const word = RenderBucket_ReadPackedWord(vertData + (b * sizeof(u32)));
	u32 const ret = s < 0 ? (word << -s) | (RenderBucket_ReadPackedWord(vertData + ((b + 1) * sizeof(u32))) >> (s & 31)) : word >> s;

	// NOTE(aalhendi): Source-backs the retail s1/s3 MSB-first bitstream reader
	// at 0x8006a92c-0x8006aa30. The stream uses little-endian 32-bit loads, then
	// sign-extends each requested field through arithmetic shift.
	*bitIndex += bits;
	return RenderBucket_SignExtendBits(ret, bits);
}

static int RenderBucket_SignedByte(int value)
{
	return (s8)value;
}

static u32 RenderBucket_PackXY(int x, int y);

static inline int RenderBucket_MipsSllSigned(int value, int shift)
{
	return (s32)((u32)value << shift);
}

static inline int RenderBucket_MipsMulLoSra16(int lhs, int rhs)
{
	return (s32)(u32)((s64)lhs * (s64)rhs) >> 16;
}

static inline int RenderBucket_MipsMulLoSra12(int lhs, int rhs)
{
	return (s32)(u32)((s64)lhs * (s64)rhs) >> 12;
}

static inline u32 RenderBucket_MipsMultuLo(u32 lhs, u32 rhs)
{
	return (u32)((u64)lhs * (u64)rhs);
}

static inline u8 RenderBucket_InterpU8(u8 from, u8 to, int factor)
{
	int delta = (int)to - (int)from;
	return (u8)(RenderBucket_MipsMulLoSra16(delta, factor) + from);
}

static inline s16 RenderBucket_InterpS16(s16 from, s16 to, int factor)
{
	int delta = (int)to - (int)from;
	return (s16)(RenderBucket_MipsMulLoSra16(delta, factor) + from);
}

static inline void RenderBucket_SplitInterpolateVertex(struct RenderBucketSplitVertex *dst, const struct RenderBucketSplitVertex *from,
                                                       const struct RenderBucketSplitVertex *to, int hasTexture)
{
	int denom = (int)to->z - (int)from->z;
	int factor = RenderBucket_MipsSllSigned(from->splitDist, 16) / denom;

	// NOTE(aalhendi): Source-backs helper 0x8006b82c. Intersections live on the
	// split plane; callers prefill dst->z, matching retail scratchpad 0xdc/0xf4.
	dst->splitDist = 0;
	if (hasTexture != 0)
	{
		u8 u = RenderBucket_InterpU8((u8)from->uv, (u8)to->uv, factor);
		u8 v = RenderBucket_InterpU8((u8)(from->uv >> 8), (u8)(to->uv >> 8), factor);
		dst->uv = (u16)u | ((u16)v << 8);
	}

	dst->xy = RenderBucket_PackXY(RenderBucket_InterpS16((s16)from->xy, (s16)to->xy, factor),
	                              RenderBucket_InterpS16((s16)(from->xy >> 16), (s16)(to->xy >> 16), factor));
	dst->color = (u32)RenderBucket_InterpU8((u8)from->color, (u8)to->color, factor) |
	             ((u32)RenderBucket_InterpU8((u8)(from->color >> 8), (u8)(to->color >> 8), factor) << 8) |
	             ((u32)RenderBucket_InterpU8((u8)(from->color >> 16), (u8)(to->color >> 16), factor) << 16);
}

static inline void RenderBucket_WaterSplitInterpolateVertex(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                                            const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to,
                                                            int hasTexture, s16 splitLine)
{
	int denom = (s16)(to->xy >> 16) - (s16)(from->xy >> 16);
	int factor = RenderBucket_MipsSllSigned(from->splitDist, 16) / denom;
	u32 colorHelper = (u32)(u32)ctx->inst->funcPtr[3];

	// This split clips against model-space Y, not the depth plane used by 0x8006b4c8.
	if (hasTexture != 0)
	{
		u8 u = RenderBucket_InterpU8((u8)from->uv, (u8)to->uv, factor);
		u8 v = RenderBucket_InterpU8((u8)(from->uv >> 8), (u8)(to->uv >> 8), factor);
		dst->uv = (u16)u | ((u16)v << 8);
	}

	dst->xy = RenderBucket_PackXY(RenderBucket_InterpS16((s16)from->xy, (s16)to->xy, factor), splitLine);
	dst->z = (u32)(RenderBucket_MipsMulLoSra16((s32)to->z - (s32)from->z, factor) + (s32)from->z);
	if (colorHelper == RB_RETAIL_INST_FUNC3_SPLIT_WHITE)
	{
		dst->color = 0x00ffffff;
	}
	else
	{
		// The retail table uses this non-white generated-vertex color path.
		dst->color = (u32)RenderBucket_InterpU8((u8)from->color, (u8)to->color, factor) |
		             ((u32)RenderBucket_InterpU8((u8)(from->color >> 8), (u8)(to->color >> 8), factor) << 8) |
		             ((u32)RenderBucket_InterpU8((u8)(from->color >> 16), (u8)(to->color >> 16), factor) << 16);
	}
	dst->splitDist = 0;
}

static struct ModelAnim *RenderBucket_GetAnim(struct Instance *inst, struct ModelHeader *mh)
{
	// NOTE(aalhendi): Retail indexes this table directly when ptrAnimations is
	// non-null; native keeps malformed/incomplete model data from trapping.
	if (mh->numAnimations == 0)
	{
		return 0;
	}

	if (inst->animIndex >= mh->numAnimations)
	{
		return 0;
	}

	return mh->ptrAnimations[inst->animIndex];
}

static u32 RenderBucket_PackXY(int x, int y)
{
	return ((u32)(u16)x) | ((u32)(u16)y << 16);
}

static struct RenderBucketExecuteScratch *RenderBucket_Scratch(void)
{
	return CTR_SCRATCHPAD_PTR(struct RenderBucketExecuteScratch, 0);
}

static struct RenderBucketPackedVertex *RenderBucket_PackedVertexScratch(u16 stackIndex)
{
	return CTR_SCRATCHPAD_PTR(struct RenderBucketPackedVertex, RENDER_BUCKET_PAYLOAD_SCRATCH_OFFSET + (stackIndex * sizeof(struct RenderBucketPackedVertex)));
}

static u32 *RenderBucket_ColorCacheScratch(void)
{
	return CTR_SCRATCHPAD_PTR(u32, RENDER_BUCKET_PAYLOAD_SCRATCH_OFFSET);
}

static int RenderBucket_SignExtendByte(u8 value)
{
	return ((value & 0x80) != 0) ? (int)value - 0x100 : value;
}

static void RenderBucket_StoreRawViewScratch(const VECTOR *rawViewPos)
{
	SVec3Slot *rawView = &RenderBucket_Scratch()->rawView;

	// NOTE(aalhendi): Retail 0x80070a40-0x80070a4c writes these as halfwords,
	// and the later compressed-normal test reads words from 0xb4/0xb8. The high
	// halfword at 0xba is intentionally left with scratchpad lifetime.
	rawView->x = rawViewPos->vx;
	rawView->y = rawViewPos->vy;
	rawView->z = rawViewPos->vz;
}

static void RenderBucket_AdjustDepthBiasForNormal(struct Instance *inst, int playerIndex, int *normalBias, int *reflectBias)
{
	SVec3Slot *rawView;
	u32 compressed = inst->compressedNormalAndDriverIndex;
	int driverIndex;
	int normalX;
	int normalY;
	int normalZ;

	if (compressed == 0)
	{
		return;
	}

	driverIndex = compressed >> 24;
	if ((playerIndex + 1) == driverIndex)
	{
		return;
	}

	normalX = (s8)compressed;
	normalY = (s8)(compressed >> 8);
	normalZ = (s8)(compressed >> 16);

	// NOTE(aalhendi): Source-backs QueueDraw 0x80070c2c-0x80070c9c. Retail
	// tests the compressed ground normal against the pre-view-transform vector
	// and biases both OT ranges by +10 when MAC2 is positive.
	rawView = &RenderBucket_Scratch()->rawView;
	CTC2((u16)normalX | ((u32)(u16)normalY << 16), 16);
	CTC2(normalZ, 17);
	MTC2(CTR_PackS16Pair(rawView->x, rawView->y), 0);
	MTC2(CTR_PackS16Pair(rawView->z, rawView->w), 1);
	doCOP2(0x04c6012);

	if ((s32)MFC2(25) > 0)
	{
		*normalBias += 10;
		*reflectBias += 10;
	}
}

static u32 RenderBucket_OTAddress(void *ptr)
{
	return CtrGpu_PrimToOTLink24(ptr);
}

static void RenderBucket_GteLoadLightMatrixWords(const MATRIX *m);
static void RenderBucket_StoreViewMatrixForSplit(struct InstDrawPerPlayer *idpp);

static void RenderBucket_LinkPrimRaw(u32 *otEntry, void *prim, u32 lenWord)
{
	// NOTE(aalhendi): Source-backs DrawInstPrim_Normal's retail OT tag write at
	// 0x8006ae50-0x8006ae64.
	RenderBucket_WritePackedWord(prim, CtrGpu_PackOTTag(*otEntry, lenWord));
	*otEntry = RenderBucket_OTAddress(prim);
}

static const u32 sRenderBucketDispatchTable8008a428[8] = {
    0x8006c948, 0x8006c974, 0x8006c928, 0x8006c928, 0x8006c948, 0x8006c948, 0x8006c984, 0x8006ad88,
};
CTR_STATIC_ASSERT(sizeof(sRenderBucketDispatchTable8008a428) == 0x20);

static const u32 sRenderBucketDispatchTable8008a444[8] = {
    0x8006ad88, 0x8006b968, 0x8006ae90, 0x8006c778, 0x8006bad0, 0x8006ad6c, 0x8006d670, 0x8006d55c,
};
CTR_STATIC_ASSERT(sizeof(sRenderBucketDispatchTable8008a444) == 0x20);

static const u32 sRenderBucketInstanceFunc2Table8008a460[4] = {
    0x8006d55c,
    0x8006d588,
    0x8006d5b8,
    0x8006d59c,
};
CTR_STATIC_ASSERT(sizeof(sRenderBucketInstanceFunc2Table8008a460) == 0x10);

static const u32 sRenderBucketInstanceFunc3Table8008a470[4] = {
    0x8006d428,
    0x8006d428,
    0x8006d404,
    0x8006d428,
};
CTR_STATIC_ASSERT(sizeof(sRenderBucketInstanceFunc3Table8008a470) == 0x10);

#include "RenderBucket_Tables.c"
#define sRenderBucketKeyRelicBrightness8008a2c4 RenderBucket_KeyRelicBrightness

#define RB_RETAIL_INST_SETUP_LIGHT_COLOR        ((u32)0x8006c928U)
#define RB_RETAIL_INST_SETUP_COLOR              ((u32)0x8006c948U)
#define RB_RETAIL_INST_SETUP_ZERO_COLOR         ((u32)0x8006c974U)
#define RB_RETAIL_INST_SETUP_FADE_COLOR         ((u32)0x8006c984U)
#define RB_RETAIL_INST_PRIM_SELECT_RANGE        ((u32)0x8006ad6cU)
#define RB_RETAIL_INST_PRIM_NORMAL              ((u32)0x8006ad88U)
#define RB_RETAIL_INST_PRIM_DEPTH_FADE          ((u32)0x8006b968U)
#define RB_RETAIL_INST_PRIM_KEY_TOKEN           ((u32)0x8006ae90U)
#define RB_RETAIL_INST_PRIM_CLAMP_DEPTH         ((u32)0x8006bad0U)
#define RB_RETAIL_INST_PRIM_LIT_TEXTURE         ((u32)0x8006c778U)
#define RB_RETAIL_INST_PRIM_GHOST               ((u32)0x8006d670U)
#define RB_RETAIL_INST_FUNC2_SPLIT_BOTH_MASK    ((u32)0x8006d55cU)
#define RB_RETAIL_INST_FUNC2_SPLIT_NEGATIVE     ((u32)0x8006d588U)
#define RB_RETAIL_INST_FUNC2_SPLIT_XOR          ((u32)0x8006d59cU)
#define RB_RETAIL_INST_FUNC2_SPLIT_DIM_XOR      ((u32)0x8006d5b8U)

#define RB_RETAIL_DRAWFUNC_NORMAL               ((int)0x8006a52cU)
#define RB_RETAIL_DRAWFUNC_NORMAL_ALT           ((int)0x8006a6b8U)
#define RB_RETAIL_DRAWFUNC_SPLIT                ((int)0x8006b030U)
#define RB_RETAIL_DRAWFUNC_SPECIAL              ((int)0x8006bbc0U)
#define RB_RETAIL_DRAWFUNC_REFLECTION           ((int)0x8006c9c4U)
#define RB_RETAIL_UNCOMPRESS_NORMAL             ((int)0x8006a8e0U)
#define RB_RETAIL_UNCOMPRESS_NEXTFRAME          ((int)0x8006b24cU)
#define RB_RETAIL_UNCOMPRESS_SPLIT              ((int)0x8006bf30U)
#define RB_RETAIL_UNCOMPRESS_REFLECT            ((int)0x8006cdecU)
#define RB_INSTANCE_SKIP_OT_RANGE               0x2000000U
#define RB_MODEL_ALWAYS_POINT_NORTH             0x1U
CTR_STATIC_ASSERT(VISIBLE_DURING_GAMEPLAY == RB_INSTANCE_SKIP_OT_RANGE);

#include "RenderBucket_CopyDispatchTables.c"
