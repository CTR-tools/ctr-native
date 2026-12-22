#include <common.h>
#include <platform/native_perf.h>
#include <platform/graphics/native_model_stream.h>
#include <platform/config/native_config.h>
#include <platform/graphics/native_draw_distance.h>
#include <render_bucket_scratch.h>
#include "RenderBucket_ModelProjection.h"
#include "RenderPoseCache.h"
#include "RenderFace.h"
#include "RenderFaceOrder.h"
#include "../ProjectionEye.h"
#include <widescreen.h>


struct RenderBucketEntry
{
	struct Instance *inst;
	struct Instance *instPlayerBase;
};

struct RenderBucketQueueState
{
	const struct RenderPose *sample;
	bool sampleUI;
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

struct RenderBucketFrameOriginScratch
{
	SVec2 xy;
	s32 z;
};

union RenderBucketScratchColor
{
	struct
	{
		u8 r;
		u8 g;
		u8 b;
		u8 code;
	};
	u32 word;
};

struct RenderBucketSplitScratch
{
	u8 pad_000[0x16];
	s16 splitLineSecondary;
	u8 pad_018[0x04];
	u32 splitCounterPrimary;
	u8 pad_020[0x0e];
	s16 splitLineTertiary;
	u8 pad_030[0x04];
	u32 splitCounterSecondary;
	u8 pad_038[0x20];
	u32 splitFixedLine;
	s16 alphaScale;
	u8 pad_05e[0x02];
	union RenderBucketScratchColor fadeColor;
};

struct RenderBucketExecuteScratch
{
	u32 savedSp;
	u32 nextEntryPtr32;
	u32 pushBufferPtr32;
	u32 primMemPtr32;
	u32 instPtr32;
	u8 pad_014[0x08];
	s16 geomW;
	s16 geomH;
	u32 pad_020;
	u32 instFlags;
	u8 pad_028[0x08];
	struct RenderBucketFrameOriginScratch frameOrigin;
	u8 pad_038[0x0c];
	s16 splitLinePrimary;
	u8 pad_046[0x02];
	u8 splitInstanceSpecLightX;
	u8 pad_049[0x03];
	u32 splitReflectionRGBA;
	u8 pad_050[0x08];
	u32 setupDrawClear;
	u8 pad_05c[0x38];
	u32 setupDispatch[8];
	SVec3Slot rawView;
	u8 pad_0bc[0x08];
	union
	{
		u32 primDispatch[8];
		struct RenderBucketSplitScratch split;
	};
};

CTR_STATIC_ASSERT(sizeof(struct RenderBucketPackedVertex) == RENDER_BUCKET_PACKED_VERTEX_BYTES);
CTR_STATIC_ASSERT(sizeof(struct RenderBucketFrameOriginScratch) == 0x8);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketFrameOriginScratch, xy) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketFrameOriginScratch, z) == 0x04);
CTR_STATIC_ASSERT(sizeof(union RenderBucketScratchColor) == 0x4);
CTR_STATIC_ASSERT(sizeof(struct RenderBucketSplitScratch) == 0x64);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, savedSp) == 0x00);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, nextEntryPtr32) == 0x04);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, pushBufferPtr32) == 0x08);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, primMemPtr32) == 0x0c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, instPtr32) == 0x10);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, geomW) == 0x1c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, geomH) == 0x1e);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, instFlags) == 0x24);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, frameOrigin) == 0x30);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, splitLinePrimary) == 0x44);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, splitInstanceSpecLightX) == 0x48);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, splitReflectionRGBA) == 0x4c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, setupDrawClear) == 0x58);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, setupDispatch) == 0x94);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, rawView) == 0xb4);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, primDispatch) == 0xc4);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split) == 0xc4);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, splitLineSecondary) == 0x16);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, splitCounterPrimary) == 0x1c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, splitLineTertiary) == 0x2e);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, splitCounterSecondary) == 0x34);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, splitFixedLine) == 0x58);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, alphaScale) == 0x5c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketSplitScratch, fadeColor) == 0x60);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.splitLineSecondary) == 0xda);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.splitCounterPrimary) == 0xe0);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.splitLineTertiary) == 0xf2);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.splitCounterSecondary) == 0xf8);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.splitFixedLine) == 0x11c);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.alphaScale) == 0x120);
CTR_STATIC_ASSERT(offsetof(struct RenderBucketExecuteScratch, split.fadeColor) == 0x124);
CTR_STATIC_ASSERT(sizeof(struct RenderBucketExecuteScratch) == 0x128);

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
	union
	{
		struct
		{
			u32 sxy;
			u32 sz;
		};
		NativeProjectionVertex point;
	};
};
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
	const struct CameraProjection *projection;
	double rotation[9], translation[3];
	bool composed;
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
	bool saved;
	u32 sxy0;
	u32 sz1;
	u32 sxy1;
	u32 sz2;
	u32 sxy2;
	u32 sz3;
};

struct RenderBucketDrawContext
{
	struct RenderFaceOrder *faceOrder;
	bool directOpaque;
	bool depthModel;
	float projectedDepthScale;
	struct NativeModelStream *models;
	bool projectScreen;
	u32 fadeTarget;
	NativeProjectionVertex screen[3];
	u32 queueIndex, transform;
	double eye[4];
	struct Instance *inst;
	struct InstDrawPerPlayer *idpp;
	struct PushBuffer *pb;
	struct PrimMem *primMem;
	struct ModelHeader *mh;
	struct ModelFrame *mf;
	char *vertData;
	char *nextVertData;
	struct RenderBucketPackedVertex tempPacked[4];
	struct RenderBucketSplitVertex tempSplit[4];
	struct RenderBucketProjectedRegs specialMirrorRegs;
	int tempColor[4];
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
	s32 distance;
	if (g_config.renderer == RENDERER_NATIVE)
	{
		distance = (normalX * (s16)rawView->x + normalY * (s16)rawView->y + normalZ * (s16)rawView->z) >> 12;
	}
	else
	{
		CTC2((u16)normalX | ((u32)(u16)normalY << 16), 16);
		CTC2(normalZ, 17);
		MTC2(CTR_PackS16Pair(rawView->x, rawView->y), 0);
		MTC2(CTR_PackS16Pair(rawView->z, rawView->w), 1);
		doCOP2(0x04c6012);
		distance = (s32)MFC2(25);
	}

	if (distance > 0)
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
	RenderBucket_WritePackedWord(prim, lenWord);
	AddPrim(otEntry, prim);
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

static const u8 sRenderBucketKeyRelicBrightness8008a2c4[0x80] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x02, 0x02,
    0x02, 0x02, 0x02, 0x03, 0x03, 0x03, 0x03, 0x03, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x06, 0x06, 0x07, 0x07, 0x08, 0x08, 0x09, 0x09, 0x0a, 0x0b, 0x0b,
    0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x16, 0x17, 0x19, 0x1a, 0x1c, 0x1e, 0x20, 0x22, 0x24, 0x27, 0x29, 0x2c, 0x2f, 0x32, 0x35, 0x38, 0x3c,
    0x40, 0x44, 0x48, 0x4c, 0x51, 0x56, 0x5c, 0x62, 0x68, 0x6e, 0x75, 0x7c, 0x84, 0x8c, 0x95, 0x9e, 0xa8, 0xb3, 0xbe, 0xc9, 0xd5, 0xe3, 0xf0, 0xff,
};

#define RB_RETAIL_INST_SETUP_LIGHT_COLOR     ((u32)0x8006c928U)
#define RB_RETAIL_INST_SETUP_COLOR           ((u32)0x8006c948U)
#define RB_RETAIL_INST_SETUP_ZERO_COLOR      ((u32)0x8006c974U)
#define RB_RETAIL_INST_SETUP_FADE_COLOR      ((u32)0x8006c984U)
#define RB_RETAIL_INST_PRIM_SELECT_RANGE     ((u32)0x8006ad6cU)
#define RB_RETAIL_INST_PRIM_NORMAL           ((u32)0x8006ad88U)
#define RB_RETAIL_INST_PRIM_DEPTH_FADE       ((u32)0x8006b968U)
#define RB_RETAIL_INST_PRIM_KEY_TOKEN        ((u32)0x8006ae90U)
#define RB_RETAIL_INST_PRIM_CLAMP_DEPTH      ((u32)0x8006bad0U)
#define RB_RETAIL_INST_PRIM_LIT_TEXTURE      ((u32)0x8006c778U)
#define RB_RETAIL_INST_PRIM_GHOST            ((u32)0x8006d670U)
#define RB_RETAIL_INST_FUNC2_SPLIT_BOTH_MASK ((u32)0x8006d55cU)
#define RB_RETAIL_INST_FUNC2_SPLIT_NEGATIVE  ((u32)0x8006d588U)
#define RB_RETAIL_INST_FUNC2_SPLIT_XOR       ((u32)0x8006d59cU)
#define RB_RETAIL_INST_FUNC2_SPLIT_DIM_XOR   ((u32)0x8006d5b8U)

#define RB_RETAIL_DRAWFUNC_NORMAL            ((int)0x8006a52cU)
#define RB_RETAIL_DRAWFUNC_NORMAL_ALT        ((int)0x8006a6b8U)
#define RB_RETAIL_DRAWFUNC_SPLIT             ((int)0x8006b030U)
#define RB_RETAIL_DRAWFUNC_SPECIAL           ((int)0x8006bbc0U)
#define RB_RETAIL_DRAWFUNC_REFLECTION        ((int)0x8006c9c4U)
#define RB_RETAIL_UNCOMPRESS_NORMAL          ((int)0x8006a8e0U)
#define RB_RETAIL_UNCOMPRESS_NEXTFRAME       ((int)0x8006b24cU)
#define RB_RETAIL_UNCOMPRESS_SPLIT           ((int)0x8006bf30U)
#define RB_RETAIL_UNCOMPRESS_REFLECT         ((int)0x8006cdecU)
#define RB_INSTANCE_SKIP_OT_RANGE            0x2000000U
#define RB_MODEL_ALWAYS_POINT_NORTH          0x1U
CTR_STATIC_ASSERT(VISIBLE_DURING_GAMEPLAY == RB_INSTANCE_SKIP_OT_RANGE);

static void RenderBucket_CopyDispatchTables(void)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	u32 *dst0 = scratch->setupDispatch;
	u32 *dst1 = scratch->primDispatch;

	// Copy two eight-word windows from 0x8008a428/0x8008a444 into scratch 0x94/0xc4.
	for (int i = 0; i < 8; i++)
	{
		dst0[i] = sRenderBucketDispatchTable8008a428[i];
	}

	for (int i = 0; i < 8; i++)
	{
		dst1[i] = sRenderBucketDispatchTable8008a444[i];
	}
}

static void RenderBucket_WriteInstanceCallbackLabels(struct Instance *inst, u32 instFlags)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	u32 *setupTable = scratch->setupDispatch;
	u32 *primTable = scratch->primDispatch;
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
		int fadeDepth = NativeDrawDistance_TurboFadeDepth(viewDepth, g_config.increaseDrawDistance && RenderPose_IsTurboFrame(inst));
		int depthFade = RenderBucket_MipsSll(fadeDepth, 1);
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
	int x;
	int y;
	s32 diff;

	// Native models the retail t1/t2 -> t3/t4/t5/t6/t7/s0 tuple explicitly.
	y = RenderBucket_PackedSxyY(sxy);
	diff = RenderBucket_MipsSub(y, bounds->minY);
	if (diff < 0)
	{
		bounds->minY = y;
	}
	diff = RenderBucket_MipsSub(y, bounds->maxY);
	if (diff > 0)
	{
		bounds->maxY = y;
	}

	x = RenderBucket_PackedSxyX(sxy);
	diff = RenderBucket_MipsSub(x, bounds->minX);
	if (diff < 0)
	{
		bounds->minX = x;
	}
	diff = RenderBucket_MipsSub(x, bounds->maxX);
	if (diff > 0)
	{
		bounds->maxX = x;
	}

	diff = RenderBucket_MipsSub(depth, bounds->minZ);
	if (diff < 0)
	{
		bounds->minZ = depth;
	}
	diff = RenderBucket_MipsSub(depth, bounds->maxZ);
	if (diff > 0)
	{
		bounds->maxZ = depth;
	}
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

static void RenderBucket_ProjectFrameBounds(SVec3 origin, struct PushBuffer *pb, const MATRIX *projectionMvp,
                                            struct RenderBucketBounds *bounds, int *geomScreenHalf)
{
	u32 minXY = RenderBucket_MipsSll(CTR_PackS16Pair(origin.x, origin.y), 2) & 0xfff8ffff;
	u32 minZ = RenderBucket_MipsSll(origin.z, 2);
	u32 maxXMinY = RenderBucket_MipsAdd(minXY, 0x3fc) & 0xfff8ffff;
	u32 maxXMaxY = RenderBucket_MipsAdd(maxXMinY, 0x03fc0000);
	u32 minXMaxY = RenderBucket_MipsAdd(minXY, 0x03fc0000);
	u32 maxZ = RenderBucket_MipsAdd(minZ, 0x3fc);

	if (renderCapture.renderer.nativeModels)
	{
		const u32 corners[] = {minXY, maxXMinY, maxXMaxY, minXMaxY};
		const int lens = (u16)pb->distanceToScreen_PREV;
		*geomScreenHalf = lens / 2;
		for (int side = 0; side < 2; side++)
		{
			for (size_t i = 0; i < len(corners); i++)
			{
				const struct RenderBucketPackedVertex v = {corners[i], side ? maxZ : minZ};
				const int depth = RenderFace_Depth(projectionMvp, v);
				const int x = RenderFace_BoundPixel(RenderFace_ViewAxis(projectionMvp, v, 0), pb->rect.w >> 1, lens, depth);
				const int y = RenderFace_BoundPixel(RenderFace_ViewAxis(projectionMvp, v, 1), pb->rect.h >> 1, lens, depth);
				const u32 xy = CTR_PackS16Pair(x, y);
				if (!side && !i)
				{
					RenderBucket_BoundsInit(bounds, xy, depth);
				}
				else
				{
					RenderBucket_BoundsUpdate_80071524(bounds, xy, depth);
				}
			}
		}
		return;
	}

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

	int gsh = NativeDrawDistance_GeomScreenHalf(geomScreenHalf, g_config.increaseDrawDistance);
	if (RenderBucket_MipsSub(bounds->maxZ, gsh) < 0)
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

static void RenderBucket_GetViewPosition(const struct RenderPose *pose, struct PushBuffer *pb, VECTOR *viewPos)
{
	VECTOR pos;

	if ((pose->flags & SCREENSPACE_INSTANCE) != 0)
	{
		viewPos->vx = pose->matrix.t[0];
		viewPos->vy = pose->matrix.t[1];
		viewPos->vz = pose->matrix.t[2];
		return;
	}

	pos.vx = RenderBucket_MipsSub(pose->matrix.t[0], pb->pos.x);
	pos.vy = RenderBucket_MipsSub(pose->matrix.t[1], pb->pos.y);
	pos.vz = RenderBucket_MipsSub(pose->matrix.t[2], pb->pos.z);
	RenderBucket_StoreRawViewScratch(&pos);
	if (renderCapture.renderer.nativeModels)
	{
		viewPos->vx = RenderMatrix_Dot(pb->matrix_ViewProj.m[0], pos.vx, pos.vy, pos.vz);
		viewPos->vy = RenderMatrix_Dot(pb->matrix_ViewProj.m[1], pos.vx, pos.vy, pos.vz);
		viewPos->vz = RenderMatrix_Dot(pb->matrix_ViewProj.m[2], pos.vx, pos.vy, pos.vz);
		return;
	}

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

static void RenderBucket_AdjustViewPositionForMvp(const struct RenderPose *pose, VECTOR *viewPos)
{
	// NOTE(aalhendi): Retail stores raw depth for LOD, then adjusts the MVP
	// translation at 0x80070a8c-0x80070ac8. Near instances are shifted left by 2
	// to match the full-scale model matrix; DRAW_HUGE shifts that translation
	// back down.
	const int shift = RenderMatrix_ModelShift(viewPos->vz);
	viewPos->vx = RenderMatrix_ModelTranslation(viewPos->vx, shift, pose->flags);
	viewPos->vy = RenderMatrix_ModelTranslation(viewPos->vy, shift, pose->flags);
	viewPos->vz = RenderMatrix_ModelTranslation(viewPos->vz, shift, pose->flags);
}

static void RenderBucket_StoreMvpTranslation(struct InstDrawPerPlayer *idpp, const VECTOR *viewPos)
{
	// NOTE(aalhendi): Retail writes IDPP MVP translation and GTE TRX/TRY/TRZ
	// before LOD selection, so exhausted-LOD exits keep this side effect.
	idpp->mvp.t[0] = viewPos->vx;
	idpp->mvp.t[1] = viewPos->vy;
	idpp->mvp.t[2] = viewPos->vz;
	if (!renderCapture.renderer.nativeModels)
	{
		CTC2(viewPos->vx, 5);
		CTC2(viewPos->vy, 6);
		CTC2(viewPos->vz, 7);
	}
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
	// NOTE(aalhendi): maxDrawDistance LOD scaling must skip screenspace instances
	// (e.g. instBigNum) whose viewDepth is a digit selector, not a 3D camera distance.
	projectedDistance = NativeDrawDistance_ProjectedLodDistance(
	    projectedDistance, g_config.increaseDrawDistance && (inst->flags & SCREENSPACE_INSTANCE) == 0);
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
	// Load the retail t3/t4/t5/t6/t7 tuple into GTE rotation registers 0-4.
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
	// Load the retail t3/t4/t5/t6/t7 tuple into GTE light matrix registers 8-12.
	Unknown_8006c600(RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][0])), RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[0][2])),
	                 RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[1][1])), RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][0])),
	                 RenderBucket_ReadMatrixWord(m, offsetof(MATRIX, m[2][2])));
}

static void RenderBucket_GteScaleMatrixColumns(u32 *m0, u32 *m1, u32 *m2, u32 *m3, u32 *m4)
{
	// Transform the retail t3/t4/t5/t6/t7 tuple and fall through to 0x8006c540.
	Unknown_8006c49c(m0, m1, m2, m3, m4);
}

static void RenderBucket_GteMulLightMatrixColumns(u32 *m0, u32 *m1, u32 *m2, u32 *m3, u32 *m4)
{
	// Compose the retail t3/t4/t5/t6/t7 tuple through the current GTE light matrix.
	Unknown_8006c558(m0, m1, m2, m3, m4);
}

static void RenderBucket_BuildM3x3(const struct RenderPose *pose, struct ModelHeader *mh, int viewDepth, struct RenderBucketMatrixState *matrixState)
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

	depthShift = RenderMatrix_ModelShift(viewDepth);
	scaleXYShift = 0x12 - depthShift;
	scaleZShift = 2 - depthShift;
	packedScaleXY = RenderBucket_ReadPackedWord(&mh->scale.x);

	scaleX = pose->scale.x;
	scaleY = pose->scale.y;
	scaleZ = pose->scale.z;
	if ((pose->flags & PIXEL_LOD) != 0)
	{
		int pixelScale = RenderBucket_MipsAdd(viewDepth >> 1, 0x1000);

		scaleX = RenderBucket_MipsMulLoSra12(pixelScale, scaleX);
		scaleY = RenderBucket_MipsMulLoSra12(pixelScale, scaleY);
		scaleZ = RenderBucket_MipsMulLoSra12(pixelScale, scaleZ);
	}

	if (renderCapture.renderer.nativeModels)
	{
		const s16 x = RenderMatrix_Component((s16)((u16)mh->scale.x >> scaleZShift) * (s16)scaleX);
		const s16 y = RenderMatrix_Component((s16)((u16)mh->scale.y >> scaleZShift) * (s16)scaleY);
		const s16 z = RenderMatrix_Component((s16)((u16)mh->scale.z >> scaleZShift) * (s16)scaleZ);
		matrixState->scratch76 = y;
		matrixState->scratch78 = z;
		MATRIX model = {0};
		RenderMatrix_Scale(&model, &pose->matrix, x, y, z);
		RenderBucket_LoadMatrixWords(&model, &matrixState->m0, &matrixState->m1, &matrixState->m2, &matrixState->m3, &matrixState->m4);
		return;
	}

	RenderBucket_LoadMatrixWords(&pose->matrix, &m0, &m1, &m2, &m3, &m4);
	RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);
	CTC2((packedScaleXY << 16) >> scaleXYShift, 16);
	CTC2(0, 17);
	CTC2(packedScaleXY >> scaleXYShift, 18);
	CTC2(0, 19);
	CTC2((u16)mh->scale.z >> scaleZShift, 20);

	MTC2(RenderBucket_PackXY(scaleX, scaleY), 0);
	MTC2(scaleZ, 1);
	doCOP2(0x04c6012);

	scaledX = MFC2(9);
	scaledY = MFC2(10);
	scaledZ = MFC2(11);
	matrixState->scratch76 = (s16)scaledY;
	matrixState->scratch78 = (int)scaledZ;
	// NOTE(aalhendi): Retail passes the lcv0 result as a diagonal matrix into helper 0x8006c49c.
	m0 = scaledX & 0xffff;
	m1 = 0;
	m2 = scaledY & 0xffff;
	m3 = 0;
	m4 = scaledZ & 0xffff;
	RenderBucket_GteScaleMatrixColumns(&m0, &m1, &m2, &m3, &m4);
	matrixState->m0 = m0;
	matrixState->m1 = m1;
	matrixState->m2 = m2;
	matrixState->m3 = m3;
	matrixState->m4 = m4;
}

static void RenderBucket_BuildMvp(struct PushBuffer *pb, struct InstDrawPerPlayer *idpp, MATRIX *projectionMvp,
                                  struct RenderBucketMatrixState *state)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;

	if (renderCapture.renderer.nativeModels)
	{
		RenderMatrix_Compose(&idpp->mvp, &pb->matrix_ViewProj, &idpp->m3x3);
	}
	else
	{
		RenderBucket_LoadMatrixWords(&idpp->m3x3, &m0, &m1, &m2, &m3, &m4);
		RenderBucket_GteLoadLightMatrixWords(&pb->matrix_ViewProj);
		RenderBucket_GteMulLightMatrixColumns(&m0, &m1, &m2, &m3, &m4);
		RenderBucket_StoreMatrixWords(&idpp->mvp, m0, m1, m2, m3, m4);
	}

	if (state->projection || NATIVE_PGXP_ACTIVE())
	{
		// Keep the unrounded product for the queue. Legacy consumers still
		// receive the same matrix through the GTE banks.
		double legacy[9], unused[3];
		const double *view = state->projection ? state->projection->rotation : legacy;
		if (!state->projection)
		{
			NativePgxp_GetTransform(&pb->matrix_ViewProj, &pb->matrix_ViewProj.m[0][0], pb->matrix_ViewProj.t, legacy, unused);
		}
		double *result = state->rotation;
		for (int row = 0; row < 3; row++)
		{
			for (int col = 0; col < 3; col++)
			{
				result[row * 3 + col] = 0.0;
				for (int k = 0; k < 3; k++)
				{
					result[row * 3 + col] += view[row * 3 + k] * idpp->m3x3.m[k][col] / 4096.0;
				}
			}
		}
		state->composed = true;
		if (!state->projection)
		{
			RenderBucket_StoreMvpRotationPrecise(idpp, result, state->translation);
		}
	}

	*projectionMvp = idpp->mvp;
	if (!renderCapture.renderer.nativeModels)
	{
		RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);
	}
}

static void RenderBucket_BuildSplitViewMvp(struct PushBuffer *pb, struct InstDrawPerPlayer *idpp, MATRIX *projectionMvp)
{
	u32 m0;
	u32 m1;
	u32 m2;
	u32 m3;
	u32 m4;

	if (renderCapture.renderer.nativeModels)
	{
		// Bounds use the full product. Split vertices are already rotated
		// in model space when the draw pass applies the camera.
		*projectionMvp = idpp->mvp;
		RenderMatrix_Compose(projectionMvp, &pb->matrix_ViewProj, &idpp->m3x3);
		memcpy(idpp->mvp.m, pb->matrix_ViewProj.m, sizeof(idpp->mvp.m));
		return;
	}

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

static u32 RenderBucket_WidescreenScaleLowHalf(u32 word)
{
	return (word & 0xffff0000u) | (u16)Widescreen_ScaleWidth((s16)(word & 0xffff));
}

static u32 RenderBucket_WidescreenScaleHighHalf(u32 word)
{
	return (word & 0xffffu) | ((u32)(u16)Widescreen_ScaleWidth((s16)(word >> 16)) << 16);
}

// The custom basis replaces the PushBuffer view matrix, so it needs the same
// horizontal compression that matrix applies to every other model.
static void RenderBucket_WidescreenCompressCustomX(u32 *m0, u32 *m1)
{
	*m0 = RenderBucket_WidescreenScaleHighHalf(RenderBucket_WidescreenScaleLowHalf(*m0));
	*m1 = RenderBucket_WidescreenScaleLowHalf(*m1);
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

	if (renderCapture.renderer.nativeModels)
	{
		const double x = (s16)viewX, z = (s16)viewZ;
		length = (int)sqrt(x * x + z * z);
	}
	else
	{
		MTC2(viewX, 9);
		MTC2(viewZ, 10);
		doCOP2(0x0a00428);
		length = SquareRoot0_stub(RenderBucket_MipsAdd(MFC2(25), MFC2(26)));
	}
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

	if (renderCapture.renderer.nativeModels)
	{
		const MATRIX facing = {.m = {{(s16)m0, 0, (s16)m1}, {0, FP_ONE, 0}, {(s16)m3, 0, (s16)m4}}};
		// The packed tilt word 0xfffff600 supplies both Y and Z coefficients.
		const MATRIX tilt = {.m = {{FP_ONE, 0, 0}, {0, -5 * FP_ONE / 8, -1}, {0, 0, FP_ONE}}};
		RenderMatrix_Compose(&idpp->mvp, &idpp->m3x3, &facing);
		RenderMatrix_Compose(&idpp->mvp, &tilt, &idpp->mvp);
		if (Widescreen_GetFactor() != 1000)
		{
			for (int col = 0; col < 3; col++)
			{
				idpp->mvp.m[0][col] = Widescreen_ScaleWidth(idpp->mvp.m[0][col]);
			}
		}
		*projectionMvp = idpp->mvp;
		return;
	}

	RenderBucket_GteLoadRotMatrixWords(matrixState->m0, matrixState->m1, matrixState->m2, matrixState->m3, matrixState->m4);
	RenderBucket_GteScaleMatrixColumns(&m0, &m1, &m2, &m3, &m4);
	RenderBucket_GteLoadRotMatrixWords(0x1000, 0, 0xfffff600, 0, 0x1000);
	RenderBucket_GteScaleMatrixColumns(&m0, &m1, &m2, &m3, &m4);
	if (Widescreen_GetFactor() != 1000)
	{
		RenderBucket_WidescreenCompressCustomX(&m0, &m1);
		RenderBucket_GteLoadRotMatrixWords(m0, m1, m2, m3, m4);
	}
	RenderBucket_StoreMatrixWords(&idpp->mvp, m0, m1, m2, m3, m4);
	*projectionMvp = idpp->mvp;
}

static struct RenderBucketSplitState RenderBucket_BuildSplitState(const struct RenderPose *pose, struct ModelHeader *mh, SVec3 origin,
                                                                  struct ModelFrame *nextFrame, struct PushBuffer *pb, struct InstDrawPerPlayer *idpp,
                                                                  int viewDepth, u32 *instFlags, struct RenderBucketMatrixState *matrixState,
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
		}
		return split;
	}

	frameY = origin.y;
	baseY = RenderBucket_MipsAdd(pose->matrix.t[1], (frameY / matrixState->scratch76) >> 12);
	rawSplit = RenderBucket_MipsSub(pose->vertSplit, baseY);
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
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
			RenderBucket_BuildMvp(pb, idpp, projectionMvp, matrixState);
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

	queueState->otCurr = newCurr;

	byteOffset = RenderBucket_ClampOTByteOffset(RenderBucket_MipsAdd(viewDepth >> 6, depthBias));

	if (sceneOrder.root)
	{
		SceneOrder_Clear(rangeStart, range + 1);
	}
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
		SceneOrder_AttachRange(otSlot, rangeStart, rangeEnd);
	}

	if (!sceneOrder.root)
	{
		for (u32 *entry = rangeStart; entry != rangeEnd; entry++)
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

static int RenderBucket_BuildDepthRange(struct Instance *inst, SVec3 origin, struct PushBuffer *pb,
                                        struct InstDrawPerPlayer *idpp, struct RenderBucketQueueState *queueState, int viewDepth, int normalDepthBias,
                                        int secondaryDepthBias, u32 *instFlags, const struct RenderBucketSplitState *split, const MATRIX *projectionMvp)
{
	struct RenderBucketBounds bounds;
	int primaryRange;
	int secondaryRange;
	int geomScreenHalf;
	int minDepth;
	int maxDepth;

	RenderBucket_ProjectFrameBounds(origin, pb, projectionMvp, &bounds, &geomScreenHalf);
	const bool coversKart = bounds.minX <= pb->rect.w / 2 && bounds.maxX >= pb->rect.w / 2 &&
	    bounds.minY <= pb->rect.h / 2 && bounds.maxY >= pb->rect.h / 2;
	if (Chaos_HideCameraInstance(pb, inst, bounds.minZ, coversKart))
	{
		return 0;
	}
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
	if (gameMode1 != 0 && g_config.livePauseBackground && inst->thread != NULL &&
	    (inst->thread->flags & 0xff) == HUD)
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

	struct RenderCandidate *candidate = NULL;
	struct RenderPose pose = queueState->sample ? *queueState->sample : RenderPose_Capture(inst);
	if (renderCapture.recording)
	{
		// Podium rewards switch projection without changing their 3D model flags.
		pose.uiProjection = pb == &renderCapture.game->pushBuffer_UI;
		RenderHistory_Record(inst, &pose);
		candidate = RenderCapture_Add(inst, idpp, playerIndex, lodMask);
	}
	RenderBucket_ApplyOwnerPushBufferGate(inst, playerIndex, &queuedFlags);
	RenderBucket_GetViewPosition(&pose, pb, &viewPos);
	viewDepth = viewPos.vz;
	if (RenderBucket_WriteAlphaScale(inst, idpp, viewDepth, queuedFlags) == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	RenderBucket_AdjustViewPositionForMvp(&pose, &viewPos);
	RenderBucket_StoreMvpTranslation(idpp, &viewPos);
	matrixState.composed = false;
	matrixState.projection = NULL;
	if (renderCapture.renderer.nativeModels)
	{
		const bool ui = queueState->sample ? queueState->sampleUI :
		    pb == &renderCapture.game->pushBuffer_UI || pb == &sdata->pushBuffer_DecalMP;
		matrixState.projection = ui ? CameraView_UIProjection() : CameraView_Projection(pb);
	}
	RenderBucket_StoreMvpTranslationPrecise(pb, &pose, idpp, viewDepth, matrixState.projection, matrixState.translation);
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
	RenderBucket_BuildM3x3(&pose, mh, viewDepth, &matrixState);
	RenderBucket_AdjustDepthBiasForNormal(inst, playerIndex, &normalDepthBias, &secondaryDepthBias);

	const struct RenderPoseFrames frames = RenderPose_Resolve(&pose, mh);
	frame = frames.current;
	nextFrame = frames.next;
	idpp->ptrDeltaArray = frames.deltaArray;
	// NOTE(aalhendi): Retail uses the selected frame pointer directly; native
	// tolerates incomplete host-side model data.
	if (frame == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	if (!queueState->sample)
	{
		RenderPose_Advance(inst, &pose, frames.lastTick, gameMode1, playerIndex, &queuedFlags);
	}
	idpp->ptrCurrFrame = frame;
	idpp->ptrNextFrame = nextFrame;
	idpp->vertexBlend = frames.vertexBlend;
	SVec3 origin = RenderVertex_Origin(&frames);
	RenderBucket_StoreMatrixWords(&idpp->m3x3, matrixState.m0, matrixState.m1, matrixState.m2, matrixState.m3, matrixState.m4);
	split = RenderBucket_BuildSplitState(&pose, mh, origin, nextFrame, pb, idpp, viewDepth, &queuedFlags, &matrixState, &projectionMvp);

	if (RenderBucket_BuildDepthRange(inst, origin, pb, idpp, queueState, viewDepth, normalDepthBias, secondaryDepthBias, &queuedFlags, &split,
	                                 &projectionMvp) == 0)
	{
		idpp->instFlags = queuedFlags;
		return rbi;
	}

	RenderBucket_SelectRetailHandlers(&queuedFlags, &split, &drawFunc, &uncompressFunc);
	rbi->inst = inst;
	rbi->instPlayerBase = instPlayerBase;
	if (renderCapture.renderer.nativeModels)
	{
		// One slot per admitted queue entry. The retail entry ABI is eight bytes.
		struct NativeModelTransform transform = {0};
		transform.lens[3] = RenderMatrix_DepthScale(viewDepth, pose.flags);
		if (renderCapture.renderer.nativeWorld && matrixState.projection && matrixState.composed && !(inst->flags & SCREENSPACE_INSTANCE))
		{
			CameraProjection_Rows(transform.rows, matrixState.rotation, matrixState.translation);
			transform.lens[0] = pb->rect.w >> 1;
			transform.lens[1] = pb->rect.h >> 1;
			transform.lens[2] = (u16)pb->distanceToScreen_PREV;
		}
		struct NativeModelStream *stream = &nativeModels[queueState->sample != NULL];
		const u32 index = NativeModels_AddTransform(stream, &transform);
		if (matrixState.projection && index)
		{
			struct NativeModelProjection *queued = &stream->projections[index - 1];
			queued->active = true;
			memcpy(queued->translation, matrixState.translation, sizeof(queued->translation));
			// A split can replace the composed rotation with identity for Execute.
			if (matrixState.composed && !memcmp(projectionMvp.m, idpp->mvp.m, sizeof(projectionMvp.m)))
			{
				memcpy(queued->rotation, matrixState.rotation, sizeof(queued->rotation));
			}
			else
			{
				for (int i = 0; i < 9; i++)
				{
					queued->rotation[i] = idpp->mvp.m[i / 3][i % 3];
				}
			}
		}
	}
	if (candidate)
	{
		candidate->queued = true;
	}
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

	for (int player = count - 1; player >= 0; player--)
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

	for (int player = count - 1; player >= 0; player--)
	{
		for (struct Item *curr = item; curr != 0; curr = curr->next)
		{
			entry = RenderBucket_QueueDraw((struct Instance *)curr, entry, player, lodMask, gameMode1, &queueState);
		}
	}

	if (otState != 0)
	{
		otState->cursor = queueState.otCurr;
	}

	return entry;
}

static struct RenderBucketPackedVertex RenderBucket_CacheInterpolatedPackedVertex(struct RenderBucketDrawContext *ctx, u16 stackIndex,
                                                                                  const RenderBucketVertex *curr, const RenderBucketVertex *next)
{
	struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);
	struct RenderBucketPackedVertex packed = RenderVertex_Blend(ctx->mf, ctx->idpp->ptrNextFrame, curr, next, ctx->idpp->vertexBlend);
	*scratchVertex = packed;
	return packed;
}

static void RenderBucket_CopyScratchColorCache(struct RenderBucketDrawContext *ctx)
{
	u32 *scratchColor = RenderBucket_ColorCacheScratch();
	u32 *commandList = (u32 *)ctx->idpp->ptrCommandList;
	u32 *colorLayout = (u32 *)ctx->idpp->ptrColorLayout;
	u32 count = commandList[0];

	// NOTE(aalhendi): Retail Execute copies ptrColorLayout to scratchpad 0x140
	// before DrawFunc_Normal so UncompressAnimationFrame can service command
	// bit 0x08000000 from the same cache.
	for (u32 i = 0; i < count; i++)
	{
		scratchColor[i] = colorLayout[i];
	}
}

static int RenderBucket_GetCommandColor(struct RenderBucketDrawContext *ctx, u32 command)
{
	u32 *colorLayout = (u32 *)ctx->idpp->ptrColorLayout;
	u32 colorOffset = (command >> 7) & 0x1fc;

	if ((s32)(command << 4) < 0)
	{
		return RenderBucket_ColorCacheScratch()[colorOffset / sizeof(u32)];
	}

	return RenderBucket_ReadPackedWord((const u8 *)colorLayout + colorOffset);
}

static int RenderBucket_GetIndexedColor(struct RenderBucketDrawContext *ctx, u32 colorOffset, int useScratch)
{
	if (useScratch != 0)
	{
		return RenderBucket_ColorCacheScratch()[colorOffset / sizeof(u32)];
	}

	return RenderBucket_ReadPackedWord((const u8 *)ctx->idpp->ptrColorLayout + colorOffset);
}

static void RenderBucket_ApplyColorOnlyCommand(struct RenderBucketDrawContext *ctx, u32 command)
{
	int colorA = RenderBucket_GetIndexedColor(ctx, (command >> 7) & 0x1fc, command & 1);
	int colorB = RenderBucket_GetIndexedColor(ctx, command & 0x1fc, command & 2);

	// NOTE(aalhendi): Source-backs DrawFunc_Normal's high-16-zero color-only
	// command path at 0x8006a620-0x8006a674.
	ctx->tempColor[1] = colorA;
	ctx->tempColor[2] = colorA;
	ctx->tempColor[3] = colorB;
}

static int RenderBucket_ReadDeltaComponentFromStream(const u8 *vertData, int *bitIndex, u8 bits, int temporalBase, int *accum)
{
	int value = RenderBucket_GetSignedBits(vertData, bitIndex, bits + 1);

	if (bits == 7)
	{
		*accum = RenderBucket_SignedByte(value);
	}
	else
	{
		*accum = RenderBucket_SignedByte(*accum + value + temporalBase);
	}

	return *accum;
}

static int RenderBucket_ReadDeltaComponent(struct RenderBucketDrawContext *ctx, u8 bits, int temporalBase, int *accum)
{
	return RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->vertData, &ctx->bitIndex, bits, temporalBase, accum);
}

static void RenderBucket_ReadNextFrameDeltaComponent(struct RenderBucketDrawContext *ctx, u8 bits, int temporalBase, int *currAccum, int *nextAccum)
{
	RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->vertData, &ctx->bitIndex, bits, temporalBase, currAccum);
	RenderBucket_ReadDeltaComponentFromStream((const u8 *)ctx->nextVertData, &ctx->nextBitIndex, bits, temporalBase, nextAccum);
}

struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	RenderBucketVertex vertex;
	struct RenderBucketUncompressResult result;
	u32 *deltaArray = (u32 *)ctx->idpp->ptrDeltaArray;
	u8 flags = (command >> 24) & 0xff;

	if ((flags & 4) != 0)
	{
		struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);

		// Command bit 0x04000000 returns the cached packed vertex.
		result.packed = *scratchVertex;
		result.color = RenderBucket_GetCommandColor(ctx, command);
		return result;
	}

	if (deltaArray != 0)
	{
		u32 temporal = deltaArray[ctx->vertexIndex];
		u8 xBits = (temporal >> 6) & 7;
		u8 zBits = (temporal >> 3) & 7;
		u8 yBits = temporal & 7;
		int bx = RenderBucket_SignExtendBits(temporal >> 25, 7) * 2;
		int bz = RenderBucket_SignExtendBits(temporal >> 17, 8);
		int by = RenderBucket_SignExtendBits(temporal >> 9, 8);

		// NOTE(aalhendi): Retail delta decode keeps the reset rule: an 8-bit
		// field skips the temporal base add.
		RenderBucket_ReadDeltaComponent(ctx, xBits, bx, &ctx->x_alu);
		RenderBucket_ReadDeltaComponent(ctx, zBits, bz, &ctx->y_alu);
		RenderBucket_ReadDeltaComponent(ctx, yBits, by, &ctx->z_alu);

		vertex.x = ctx->x_alu;
		vertex.y = ctx->z_alu;
		vertex.z = ctx->y_alu;
	}
	else
	{
		RenderBucketCompVertex *ptrVerts = (RenderBucketCompVertex *)ctx->vertData;

		vertex.x = ptrVerts[ctx->vertexIndex].x;
		vertex.y = ptrVerts[ctx->vertexIndex].y;
		vertex.z = ptrVerts[ctx->vertexIndex].z;
	}

	result.packed = RenderVertex_Pack(ctx->mf, &vertex);
	*RenderBucket_PackedVertexScratch(stackIndex) = result.packed;
	result.color = RenderBucket_GetCommandColor(ctx, command);
	return result;
}

static struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame_NextFrame(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	RenderBucketVertex vertex;
	struct RenderBucketUncompressResult result;
	u32 *deltaArray = (u32 *)ctx->idpp->ptrDeltaArray;
	u8 flags = (command >> 24) & 0xff;
	RenderBucketVertex nextVertex;

	// Native carries retail register state in the explicit draw context.
	if ((ctx->idpp->ptrNextFrame == 0) || (ctx->nextVertData == 0))
	{
		return RenderBucket_UncompressAnimationFrame(ctx, command, stackIndex);
	}

	if ((flags & 4) != 0)
	{
		struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);

		// NOTE(aalhendi): Retail next-frame entry shares the cached-vertex
		// command bit path with 0x8006a8e0 before returning color.
		result.packed = *scratchVertex;
		result.color = RenderBucket_GetCommandColor(ctx, command);
		return result;
	}

	if (deltaArray != 0)
	{
		u32 temporal = deltaArray[ctx->vertexIndex];
		u8 xBits = (temporal >> 6) & 7;
		u8 zBits = (temporal >> 3) & 7;
		u8 yBits = temporal & 7;
		int bx = RenderBucket_SignExtendBits(temporal >> 25, 7) * 2;
		int bz = RenderBucket_SignExtendBits(temporal >> 17, 8);
		int by = RenderBucket_SignExtendBits(temporal >> 9, 8);

		*CTR_SCRATCHPAD_PTR(u32, 0x20) = CTR_SCRATCHPAD_ADDR + ((command >> 13) & 0x7f8u);

		// Current and next compressed streams use the same temporal word. Both start
		// from zeroed accumulators: retail keeps the previous draw's next-frame values,
		// which shifts every next frame of meshes whose first vertex is a delta.
		RenderBucket_ReadNextFrameDeltaComponent(ctx, xBits, bx, &ctx->x_alu, &ctx->x_next_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x58) = (u8)ctx->x_alu;
		*CTR_SCRATCHPAD_PTR(u8, 0x5c) = (u8)ctx->x_next_alu;
		RenderBucket_ReadNextFrameDeltaComponent(ctx, zBits, bz, &ctx->y_alu, &ctx->y_next_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x5a) = (u8)ctx->y_alu;
		*CTR_SCRATCHPAD_PTR(u8, 0x5e) = (u8)ctx->y_next_alu;
		RenderBucket_ReadNextFrameDeltaComponent(ctx, yBits, by, &ctx->z_alu, &ctx->z_next_alu);
		*CTR_SCRATCHPAD_PTR(u8, 0x59) = (u8)ctx->z_alu;
		*CTR_SCRATCHPAD_PTR(u8, 0x5d) = (u8)ctx->z_next_alu;

		vertex.x = ctx->x_alu;
		vertex.y = ctx->z_alu;
		vertex.z = ctx->y_alu;
		nextVertex.x = ctx->x_next_alu;
		nextVertex.y = ctx->z_next_alu;
		nextVertex.z = ctx->y_next_alu;
	}
	else
	{
		RenderBucketCompVertex *currVerts = (RenderBucketCompVertex *)ctx->vertData;
		RenderBucketCompVertex *nextVerts = (RenderBucketCompVertex *)ctx->nextVertData;

		// Both frame vertex streams advance together before the interpolated pack.
		vertex.x = currVerts[ctx->vertexIndex].x;
		vertex.y = currVerts[ctx->vertexIndex].y;
		vertex.z = currVerts[ctx->vertexIndex].z;
		nextVertex.x = nextVerts[ctx->vertexIndex].x;
		nextVertex.y = nextVerts[ctx->vertexIndex].y;
		nextVertex.z = nextVerts[ctx->vertexIndex].z;
	}

	result.packed = RenderBucket_CacheInterpolatedPackedVertex(ctx, stackIndex, &vertex, &nextVertex);
	result.color = RenderBucket_GetCommandColor(ctx, command);
	return result;
}

static struct RenderBucketUncompressResult RenderBucket_TransformSplitDecodedVertex(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex,
                                                                                    struct RenderBucketUncompressResult result)
{
	u8 flags = (command >> 24) & 0xff;
	struct RenderBucketPackedVertex *scratchVertex = RenderBucket_PackedVertexScratch(stackIndex);

	if ((flags & 4) != 0)
	{
		return result;
	}

	if (ctx->models)
	{
		result.packed = RenderFace_RotateSplit(&ctx->idpp->m3x3, result.packed);
		*scratchVertex = result.packed;
		return result;
	}

	// The split transform tail at 0x8006bf30-0x8006c124 and
	// 0x8006cdec-0x8006d094 sends packed VXY/VZ through MVMVA.
	MTC2(result.packed.xy, 0);
	MTC2(result.packed.z, 1);
	doCOP2(0x04a6012);
	result.packed.xy = ((u32)MFC2(10) << 16) | ((u32)MFC2(9) & 0xffff);
	result.packed.z = MFC2(11);
	*scratchVertex = result.packed;
	return result;
}

static struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame_Split(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	return RenderBucket_TransformSplitDecodedVertex(ctx, command, stackIndex, RenderBucket_UncompressAnimationFrame(ctx, command, stackIndex));
}

static struct RenderBucketUncompressResult RenderBucket_UncompressAnimationFrame_ReflectNextFrame(struct RenderBucketDrawContext *ctx, u32 command,
                                                                                                  u16 stackIndex)
{
	// Decode through 0x8006b24c semantics, then apply the split transform.
	return RenderBucket_TransformSplitDecodedVertex(ctx, command, stackIndex, RenderBucket_UncompressAnimationFrame_NextFrame(ctx, command, stackIndex));
}

static struct RenderBucketUncompressResult RenderBucket_DispatchUncompressAnimationFrame(struct RenderBucketDrawContext *ctx, u32 command, u16 stackIndex)
{
	struct RenderBucketUncompressResult result;

	switch (ctx->idpp->unkF0)
	{
	case RB_RETAIL_UNCOMPRESS_NEXTFRAME:
		result = RenderBucket_UncompressAnimationFrame_NextFrame(ctx, command, stackIndex);
		break;

	case RB_RETAIL_UNCOMPRESS_SPLIT:
		return RenderBucket_UncompressAnimationFrame_Split(ctx, command, stackIndex);

	case RB_RETAIL_UNCOMPRESS_REFLECT:
		return RenderBucket_UncompressAnimationFrame_ReflectNextFrame(ctx, command, stackIndex);

	default:
		result = RenderBucket_UncompressAnimationFrame(ctx, command, stackIndex);
		break;
	}

	// Inspired by CTR Archipelago's per-vertex title ring recolouring.
	if ((GAME_TRACKER->gameMode1 & MAIN_MENU) != 0 &&
	    (ctx->inst->model->id == STATIC_RINGTOP || ctx->inst->model->id == STATIC_RINGBOTTOM))
	{
		u32 color = (u32)result.color;
		result.color = (color & 0xff00ff00u) | ((color & 0x000000ffu) << 16) | ((color & 0x00ff0000u) >> 16);
	}
	return result;
}

static u32 *RenderBucket_GetNormalOTEntry(int activeRange, int depthMac0)
{
	int depthBin = (int)((u32)depthMac0 >> FACE_OT_SHIFT);

	if (activeRange == 0)
	{
		return 0;
	}

	// NOTE(aalhendi): Source-backs DrawInstPrim_Normal's active-range +
	// (MAC0 >> 17) OT lookup at 0x8006ad88-0x8006ad98. Retail trusts QueueDraw's
	// range producer here; native intentionally does not clamp to depthOffset
	// because that would mask producer/consumer depth mismatches.
	return (u32 *)activeRange + depthBin;
}

static u32 *RenderBucket_GetClampedOTEntry(struct RenderBucketDrawContext *ctx, int activeRange, int *depthMac0)
{
	int depthBin = (int)((u32)*depthMac0 >> FACE_OT_SHIFT);

	if (activeRange == 0)
	{
		return 0;
	}

	// Saturate the fine bits too, so out-of-range faces never wrap within the boundary slot.
	if (depthBin < ctx->idpp->depthOffset[0])
	{
		depthBin = ctx->idpp->depthOffset[0];
		*depthMac0 = 0;
	}
	else if (depthBin > ctx->idpp->depthOffset[1])
	{
		depthBin = ctx->idpp->depthOffset[1];
		*depthMac0 = (1 << FACE_OT_SHIFT) - 1;
	}

	return (u32 *)activeRange + depthBin;
}

static int RenderBucket_TriangleInScreenWindow(struct RenderBucketDrawContext *ctx)
{
	u32 screen = RenderBucket_PackXY(ctx->pb->rect.w, ctx->pb->rect.h);
	u32 sxy0 = MFC2(12);
	u32 sxy1 = MFC2(13);
	u32 sxy2 = MFC2(14);
	u32 allNegative = sxy0 & sxy1 & sxy2;
	u32 allPastScreen = ~(((sxy0 - screen) | (sxy1 - screen) | (sxy2 - screen)));
	u32 reject = allNegative | allPastScreen;

	if ((s32)reject < 0)
	{
		return 0;
	}

	if ((s32)(reject << 16) < 0)
	{
		return 0;
	}

	return 1;
}

static void RenderBucket_LoadPrimRTPT(struct RenderBucketDrawContext *ctx)
{
	// NOTE(aalhendi): Retail UncompressAnimationFrame returns packed GTE-ready
	// coordinates after adding the frame origin and shifting left by 2.
	MTC2(ctx->tempPacked[1].xy, 0);
	MTC2(ctx->tempPacked[1].z, 1);
	MTC2(ctx->tempPacked[2].xy, 2);
	MTC2(ctx->tempPacked[2].z, 3);
	MTC2(ctx->tempPacked[3].xy, 4);
	MTC2(ctx->tempPacked[3].z, 5);

	gte_rtpt();
}

static void RenderBucket_LoadPrimRTPS(struct RenderBucketDrawContext *ctx, int reuseFirstVertex)
{
	if (reuseFirstVertex != 0)
	{
		u32 sxy0 = MFC2(12);
		u32 sz1 = MFC2(17);

		// NOTE(aalhendi): Source-backs DrawFunc_Normal's bit30 continuation
		// sequence at 0x8006a680-0x8006a690: copy SXY0/SZ1 into the RTPS FIFO
		// before projecting the new vertex.
		MTC2(sxy0, 13);
		MTC2(sz1, 18);
	}

	MTC2(ctx->tempPacked[3].xy, 0);
	MTC2(ctx->tempPacked[3].z, 1);

	gte_rtps();
}

static void RenderBucket_StoreProjectedRegs(struct RenderBucketProjectedRegs *regs)
{
	regs->saved = true;
	regs->sxy0 = MFC2(12);
	regs->sz1 = MFC2(17);
	regs->sxy1 = MFC2(13);
	regs->sz2 = MFC2(18);
	regs->sxy2 = MFC2(14);
	regs->sz3 = MFC2(19);
}

static void RenderBucket_LoadProjectedRegs(const struct RenderBucketProjectedRegs *regs)
{
	if (!regs->saved)
	{
		return;
	}
	MTC2(regs->sxy0, 12);
	MTC2(regs->sz1, 17);
	MTC2(regs->sxy1, 13);
	MTC2(regs->sz2, 18);
	MTC2(regs->sxy2, 14);
	MTC2(regs->sz3, 19);
}

static int RenderBucket_RestoreProjectedRegsAndReturn(const struct RenderBucketProjectedRegs *regs, int ret)
{
	RenderBucket_LoadProjectedRegs(regs);
	return ret;
}

static int RenderBucket_CheckProjectedPrim(struct RenderBucketDrawContext *ctx, u32 command, u32 gteFlag, u16 cullXorMask, int *depthMac0Out)
{
	int depthMac0;

	// NOTE(aalhendi): Source-backs the shared retail projection gate:
	// flag reject, optional NCLIP, AVSZ3, screen-window reject, then MAC0.
	if ((s32)(gteFlag << 13) < 0)
	{
		return 0;
	}

	if ((s32)(command << 3) < 0)
	{
		int opZ;
		int cullXor;
		s16 cullFlags = (s16)((u16)ctx->idpp->instFlags ^ cullXorMask);

		gte_nclip();
		gte_stopz(&opZ);
		if (opZ == 0)
		{
			return 0;
		}

		cullXor = (s32)cullFlags ^ (s32)(command << 2);
		if ((s32)((u32)opZ ^ (u32)cullXor) <= 0)
		{
			return 0;
		}
	}

	gte_avsz3();

	if (RenderBucket_TriangleInScreenWindow(ctx) == 0)
	{
		return 0;
	}

	gte_stopz(&depthMac0);
	*depthMac0Out = depthMac0;
	return 1;
}

static int RenderBucket_ProjectPrim_Normal(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, int *depthMac0Out)
{
	if (useRtps != 0)
	{
		RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadPrimRTPT(ctx);
	}

	return RenderBucket_CheckProjectedPrim(ctx, command, CFC2(31), 0, depthMac0Out);
}

static void RenderBucket_InitSplitVertex(struct RenderBucketDrawContext *ctx, int slot, u32 packedXY, u32 packedZ, int color)
{
	struct RenderBucketSplitVertex *split = &ctx->tempSplit[slot];
	int splitDist = (s16)ctx->splitPlane - (s32)packedZ;

	split->xy = packedXY;
	split->z = packedZ;
	split->color = (u32)color;
	split->uv = 0;
	split->splitDist = (s16)splitDist;
	split->sxy = 0;
	split->sz = 0;
}

static void RenderBucket_InitWaterSplitVertex(struct RenderBucketDrawContext *ctx, int slot, u32 packedXY, u32 packedZ, int color)
{
	struct RenderBucketSplitVertex *split = &ctx->tempSplit[slot];
	int splitDist = (s16)ctx->idpp->splitLine - (s16)(packedXY >> 16);

	split->xy = packedXY;
	split->z = packedZ;
	split->color = (u32)color;
	split->uv = 0;
	split->splitDist = (s16)splitDist;
	split->sxy = 0;
	split->sz = 0;
}

static void RenderBucket_StoreSplitProjectedRegs(struct RenderBucketDrawContext *ctx)
{
	ctx->tempSplit[1].sxy = MFC2(12);
	ctx->tempSplit[1].sz = MFC2(17);
	ctx->tempSplit[2].sxy = MFC2(13);
	ctx->tempSplit[2].sz = MFC2(18);
	ctx->tempSplit[3].sxy = MFC2(14);
	ctx->tempSplit[3].sz = MFC2(19);
}

static int RenderBucket_ProjectPrim_Split(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, int *depthMac0Out)
{
	int shouldDraw = RenderBucket_ProjectPrim_Normal(ctx, command, useRtps, reuseFirstVertex, depthMac0Out);

	if (shouldDraw != 0)
	{
		RenderBucket_StoreSplitProjectedRegs(ctx);
	}

	return shouldDraw;
}

static struct TextureLayout *RenderBucket_GetCommandTexture(struct RenderBucketDrawContext *ctx, u32 command, int *isValid)
{
	u16 texIndex = command & 0x1ff;

	*isValid = 1;

	if (texIndex == 0)
	{
		return 0;
	}

	if (ctx->idpp->ptrTexLayout == 0)
	{
		*isValid = 0;
		return 0;
	}

	// NOTE(aalhendi): Retail only uses texture index zero as the explicit G3
	// path, but a null texture-table entry also reaches DrawInstPrim_Normal as
	// `a2 == 0` and emits G3. Do not reject that case here.
	return ctx->idpp->ptrTexLayout[texIndex - 1];
}

static int RenderBucket_OTEntryPassesDpctGate(const u32 *otEntry)
{
	if (sceneOrder.root)
	{
		return 1;
	}
	u32 addr = RenderBucket_OTAddress((void *)otEntry);

	// NOTE(aalhendi): Retail tests the post-depth-bin OT entry register with
	// `sll t0,t3,7` before DPCT. Native models that with the 24-bit OT address
	// domain used by primitive tags, not host pointer high bits.
	return (s32)(addr << 7) >= 0;
}

static bool RenderBucket_ReverseWarmRamp(const struct Instance *inst)
{
	return (inst->flags & SCREENSPACE_INSTANCE) && inst->model->id == STATIC_BIG1 && inst->matrix.m[0][0] < 0;
}

static void RenderBucket_LoadPrimColors(struct RenderBucketDrawContext *ctx, const u32 *otEntry)
{
	s16 alpha = ctx->idpp->alphaScale;

	const bool rotatedRank = RenderBucket_ReverseWarmRamp(ctx->inst);
	for (int i = 1; i <= 3; i++)
	{
		const u32 color = (u32)ctx->tempColor[i];
		MTC2(rotatedRank ? UI_PosSuffix_ReverseWarmRamp(color) : color, 19 + i);
	}
	MTC2(alpha, 8);

	if ((alpha != 0) && (RenderBucket_OTEntryPassesDpctGate(otEntry) != 0))
	{
		gte_dpct();
	}
}

static u8 RenderBucket_SaturateU8(int value)
{
	if (value > 0xff)
	{
		return 0xff;
	}

	if (value < 0)
	{
		return 0;
	}

	return (u8)value;
}

static int RenderBucket_NativeFacing(struct RenderBucketDrawContext *ctx, u32 command, const NativeProjectionVertex points[3])
{
	const int sign = RenderFace_ScreenArea(points) < 0 ? -1 : 0;
	return sign ^ (s16)ctx->idpp->instFlags ^ (int)(command << 2);
}

static int RenderBucket_Facing(struct RenderBucketDrawContext *ctx, u32 command)
{
	if (ctx->models)
	{
		return RenderBucket_NativeFacing(ctx, command, ctx->screen);
	}
	gte_nclip();
	return MFC2_S(24) ^ (s16)ctx->idpp->instFlags ^ (int)(command << 2);
}

struct RenderBucketSpecialFace
{
	const struct RenderBucketSplitVertex *split[3];
	u32 colors[3];
	u32 pageMask;
	bool blend, ghost;
};

static int RenderBucket_EmitSpecial(struct RenderBucketDrawContext *ctx, u32 *otEntry, const struct TextureLayout *tex,
                                    struct RenderBucketSpecialFace face)
{
	struct NativeModelCommand *cmd = ctx->primMem->cursor;
	struct NativeModelTriangle *triangle = NativeModels_Append(ctx->models, cmd);
	if (!triangle)
	{
		return -1;
	}
	cmd->code = NATIVE_MODEL_TRI | (face.blend ? NATIVE_MODEL_BLEND : 0);
	if (tex)
	{
		cmd->code |= NATIVE_MODEL_TEXTURE;
		memcpy(triangle->uv, tex, sizeof(triangle->uv));
		triangle->uv[1] |= face.pageMask;
	}
	for (int i = 0; i < 3; i++)
	{
		triangle->color[i] = face.colors[i];
		const struct RenderBucketSplitVertex *v = face.split[i];
		if (!v)
		{
			triangle->position[i] = ctx->screen[i];
			continue;
		}
		triangle->position[i] = v->point;
		if (tex)
		{
			triangle->uv[i] = (triangle->uv[i] & 0xffff0000u) | v->uv;
		}
	}
	unsigned words = NATIVE_MODEL_WORDS;
	if (face.ghost)
	{
		words = NATIVE_GHOST_WORDS;
		((struct NativeGhostCommand *)cmd)->mask = RenderBucket_Scratch()->split.fadeColor.word;
		if (tex)
		{
			triangle->uv[1] = (triangle->uv[1] & ~0x00600000u) | 0x00200000u;
		}
	}
	RenderBucket_LinkPrimRaw(otEntry, cmd, NativeCommand_Header(words));
	ctx->primMem->cursor = (u32 *)cmd + words + 1;
	return 0;
}

static void RenderBucket_LinkFace(struct RenderBucketDrawContext *ctx, u32 *slot, void *prim, u32 header, int depth)
{
	if (ctx->faceOrder)
	{
		RenderBucket_WritePackedWord(prim, header);
		RenderFaceOrder_Queue(ctx->faceOrder, slot, prim, depth);
	}
	else
	{
		RenderBucket_LinkPrimRaw(slot, prim, header);
	}
}

static bool RenderBucket_EmitModel(struct RenderBucketDrawContext *ctx, struct TextureLayout *tex, u32 *otEntry, int depth)
{
	struct NativeModelCommand *cmd = ctx->primMem->cursor;
	struct NativeModelTriangle *triangle = NativeModels_Append(ctx->models, cmd);
	if (!triangle)
	{
		return false;
	}
	triangle->transform = ctx->transform;
	triangle->projectedDepth = ctx->projectedDepthScale > 0;

	const bool fade = ctx->idpp->alphaScale && RenderBucket_OTEntryPassesDpctGate(otEntry);
	const bool rotatedRank = (!ctx->transform || ctx->idpp->alphaScale) && RenderBucket_ReverseWarmRamp(ctx->inst);
	cmd->code = NATIVE_MODEL_TRI;
	for (int i = 0; i < 3; i++)
	{
		triangle->color[i] = (u32)ctx->tempColor[i + 1];
		if (rotatedRank)
		{
			triangle->color[i] = UI_PosSuffix_ReverseWarmRamp(triangle->color[i]);
		}
		if (fade)
		{
			triangle->color[i] = RenderFace_Fade(triangle->color[i], ctx->fadeTarget, ctx->idpp->alphaScale);
		}
		if (ctx->transform)
		{
			const struct RenderBucketPackedVertex v = ctx->tempPacked[i + 1];
			triangle->position[i] = (NativePgxpVertex){(s16)v.xy, (s16)(v.xy >> 16), (s16)v.z, 0};
			continue;
		}
		triangle->position[i] = ctx->screen[i];
		if (triangle->projectedDepth)
		{
			triangle->position[i].w *= ctx->projectedDepthScale;
		}
	}
	if (tex)
	{
		memcpy(triangle->uv, tex, sizeof(triangle->uv));
		cmd->code |= NATIVE_MODEL_TEXTURE;
		if ((triangle->uv[1] & 0x00600000) != 0x00600000)
		{
			cmd->code |= NATIVE_MODEL_BLEND;
		}
	}
	if (ctx->directOpaque && !(cmd->code & NATIVE_MODEL_BLEND) && NativeModel_UsesDepth(triangle))
	{
		cmd->link = NativeCommand_Header(NATIVE_MODEL_WORDS);
		SceneOrder_PrependOpaque(otEntry, &cmd->link);
	}
	else
	{
		RenderBucket_LinkFace(ctx, otEntry, cmd, NativeCommand_Header(NATIVE_MODEL_WORDS), depth);
	}
	ctx->primMem->cursor = cmd + 1;
	return true;
}

static int RenderBucket_DrawInstPrim_NormalAtOTEntry(struct RenderBucketDrawContext *ctx, int depth, struct TextureLayout *tex, u32 *otEntry)
{
	if ((char *)ctx->primMem->cursor + sizeof(POLY_GT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (otEntry == 0)
	{
		return 0;
	}

	if (ctx->models)
	{
		return RenderBucket_EmitModel(ctx, tex, otEntry, depth) ? 0 : -1;
	}
	RenderBucket_LoadPrimColors(ctx, otEntry);

	if (tex == 0)
	{
		POLY_G3 *p = ctx->primMem->cursor;

		CtrGpu_WriteColorCode(&p->r0, 0x30000000 | (u32)MFC2(20));
		CtrGpu_WriteColorCode(&p->r1, (u32)MFC2(21));
		CtrGpu_WriteColorCode(&p->r2, (u32)MFC2(22));
		CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
		RenderBucket_LinkFace(ctx, otEntry, p, 0x06000000, depth);
		ctx->primMem->cursor = (char *)p + 0x1c;
	}
	else
	{
		POLY_GT3 *p;
		u32 texWord1;
		u32 codeWord;

		p = ctx->primMem->cursor;
		texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
		codeWord = ((texWord1 & 0x00600000) == 0x00600000) ? 0x34000000 : 0x36000000;

		CtrGpu_WriteColorCode(&p->r0, codeWord | (u32)MFC2(20));
		CtrGpu_WriteColorCode(&p->r1, (u32)MFC2(21));
		CtrGpu_WriteColorCode(&p->r2, (u32)MFC2(22));
		CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
		CtrGpu_WritePackedUVWord(&p->u1, texWord1);
		CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));
		CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
		RenderBucket_LinkFace(ctx, otEntry, p, 0x09000000, depth);
		ctx->primMem->cursor = (char *)p + 0x28;
	}

	return 0;
}

static int RenderBucket_DrawInstPrim_NormalAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	// Native passes the retail scratch/register inputs as explicit context and depth state.
	(void)command;
	return RenderBucket_DrawInstPrim_NormalAtOTEntry(ctx, depthMac0, tex, RenderBucket_GetNormalOTEntry(activeRange, depthMac0));
}

static u32 RenderBucket_LightFlatTextureColor(struct RenderBucketDrawContext *ctx, u32 sourceColor, int signedTest)
{
	u32 litColor;
	int add;
	int brightness;
	int distance;
	u32 r;
	u32 g;
	u32 b;

	if (ctx->models)
	{
		// The first and third rows of the instance color matrix determine
		// diffuse intensity and the specular lookup respectively.
		const int x = (s8)sourceColor * 32;
		const int y = (s8)(sourceColor >> 8) * 32;
		const int z = (s8)(sourceColor >> 16) * 32;
		const int light = ctx->inst->specLightX;
		const SVec3 *half = &ctx->idpp->halfVector;
		const int diffuse = (light * x + (light >> 16) * y + (s16)ctx->inst->reflectionRGBA * z) >> 12;
		brightness = FP_ONE + (diffuse < INT16_MIN ? INT16_MIN : diffuse > INT16_MAX ? INT16_MAX : diffuse);
		distance = (half->x * x + half->y * y + half->z * z) >> 15;
	}
	else
	{
		MTC2((s32)(sourceColor << 24) >> 19, 9);
		MTC2((s32)((sourceColor >> 8) << 24) >> 19, 10);
		MTC2((s32)((sourceColor >> 16) << 24) >> 19, 11);
		gte_lcir();
		brightness = MFC2_S(9) + 0x1000;
		distance = MFC2_S(11) >> 3;
	}
	brightness = (((brightness * 7) + 0x2000) >> 4);
	if (signedTest < 0)
	{
		brightness >>= 1;
	}

	if (ctx->models)
	{
		litColor = RenderFace_Fade(0, ctx->fadeTarget, brightness);
	}
	else
	{
		MTC2(brightness, 8);
		gte_dpcs();
		litColor = (u32)MFC2(22);
	}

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

	if (signedTest < 0)
	{
		add >>= 3;
	}

	r = RenderBucket_SaturateU8((litColor & 0xff) + add);
	g = RenderBucket_SaturateU8(((litColor >> 8) & 0xff) + add);
	b = RenderBucket_SaturateU8(((litColor >> 16) & 0xff) + add);
	return (b << 16) | (g << 8) | r;
}

static int RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                          int depthMac0)
{
	u32 *otEntry;
	int signedTest;
	u32 texWord1;
	u32 codeWord;
	u32 tpageMask;

	if ((char *)ctx->primMem->cursor + sizeof(POLY_FT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	// NOTE(aalhendi): Retail only routes textured key/relic/token models here.
	// Native keeps the dispatch host-safe if malformed instance data reaches it.
	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	signedTest = RenderBucket_Facing(ctx, command);
	if (signedTest < 0)
	{
		otEntry++;
	}

	texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
	codeWord = 0x24000000;
	tpageMask = 0x00600000;
	if (((texWord1 & 0x00600000) == 0) && (signedTest >= 0))
	{
		codeWord = 0x26000000;
		tpageMask = 0x00200000;
	}

	const u32 color = RenderBucket_LightFlatTextureColor(ctx, ctx->tempColor[1], signedTest);
	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .colors = {color, color, color},
		    .blend = codeWord == 0x26000000, .pageMask = tpageMask});
	}
	POLY_FT3 *p = ctx->primMem->cursor;
	CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
	CtrGpu_WriteColorCode(&p->r0, codeWord | color);
	CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
	CtrGpu_WritePackedUVWord(&p->u1, texWord1 | tpageMask);
	CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));

	RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
	ctx->primMem->cursor = (char *)p + 0x20;
	return 0;
}

static int RenderBucket_DrawInstPrim_KeyRelicToken(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

int RenderBucket_DrawInstPrim_Normal(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_SelectRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	int activeRange = ((s32)(command << 6) > 0) ? ctx->idpp->otRangeNormal : ctx->idpp->otRangeSecondary;

	return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);
}

static u32 RenderBucket_DepthFadeColor(struct RenderBucketDrawContext *ctx, u32 color, int sz)
{
	int fade;

	sz -= 0xc00;
	if (sz <= 0)
	{
		return 0;
	}

	fade = 0x800 - sz;
	if (fade < 0)
	{
		return color;
	}

	if (ctx->models)
	{
		return RenderFace_Fade(color, ctx->fadeTarget, fade << 1);
	}
	MTC2(color, 22);
	MTC2(color, 6);
	MTC2(fade << 1, 8);
	gte_dpcs();
	return (u32)MFC2(22);
}

static int RenderBucket_DrawInstPrim_DepthFadeAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                      int depthMac0)
{
	(void)command;
	u32 *otEntry;
	u32 color0;
	u32 color1;
	u32 color2;
	POLY_GT3 *p;

	// NOTE(aalhendi): Retail only selects this primitive writer for textured
	// rows. Keep native host-safe if malformed instance data reaches it.
	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	// Fade each rolling vertex color by SZ1/SZ2/SZ3, skip black triangles, then
	// emits a textured GT3 with the normal 0x09 OT tag length.
	color0 = RenderBucket_DepthFadeColor(ctx, (u32)ctx->tempColor[1], ctx->models ? (int)ctx->screen[0].w : MFC2_S(17));
	color1 = RenderBucket_DepthFadeColor(ctx, (u32)ctx->tempColor[2], ctx->models ? (int)ctx->screen[1].w : MFC2_S(18));
	color2 = RenderBucket_DepthFadeColor(ctx, (u32)ctx->tempColor[3], ctx->models ? (int)ctx->screen[2].w : MFC2_S(19));

	if ((color0 | color1 | color2) == 0)
	{
		return 0;
	}

	if ((char *)ctx->primMem->cursor + sizeof(POLY_GT3) >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .colors = {color0, color1, color2},
		    .blend = true});
	}
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, 0x36000000 | (color0 & 0x00ffffff));
	CtrGpu_WriteColorCode(&p->r1, color1);
	CtrGpu_WriteColorCode(&p->r2, color2);
	CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
	CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
	CtrGpu_WritePackedUVWord(&p->u1, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET));
	CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));

	RenderBucket_LinkPrimRaw(otEntry, p, 0x09000000);
	ctx->primMem->cursor = (char *)p + 0x28;
	return 0;
}

static int RenderBucket_DrawInstPrim_DepthFade(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_DepthFadeAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_ClampDepthAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                       int depthMac0)
{
	// Native passes the scratch active range and MAC0-derived depth as explicit arguments.
	(void)command;
	u32 *slot = RenderBucket_GetClampedOTEntry(ctx, activeRange, &depthMac0);
	return RenderBucket_DrawInstPrim_NormalAtOTEntry(ctx, depthMac0, tex, slot);
}

static int RenderBucket_DrawInstPrim_ClampDepth(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_ClampDepthAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_LitTextureAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange,
                                                       int depthMac0)
{
	u32 *otEntry;
	int signedTest;
	u32 texWord1;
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

	// NOTE(aalhendi): Source-backs retail primitive writer 0x8006c778-0x8006c920.
	// It derives side from NCLIP, lights the first rolling RGB word, then emits
	// a textured FT3 with side-dependent code/tpage bits.
	signedTest = RenderBucket_Facing(ctx, command);
	if (signedTest < 0)
	{
		otEntry++;
	}

	texWord1 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET);
	if ((texWord1 & 0x00600000U) != 0)
	{
		u32 otSide = sceneOrder.root ? 0 : RenderBucket_OTAddress(otEntry) << 3;

		// NOTE(aalhendi): Retail tests raw OT pointer bits here. Native uses the
		// 24-bit OT/tag address domain so host pointer high bits cannot affect
		// primitive visibility.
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

	const u32 color = RenderBucket_LightFlatTextureColor(ctx, ctx->tempColor[1], signedTest);
	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .colors = {color, color, color},
		    .blend = codeWord == 0x26000000, .pageMask = tpageMask});
	}
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | color);
	CTR_GteStoreSXY3(&p->x0, &p->x1, &p->x2);
	CtrGpu_WritePackedUVWord(&p->u0, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET));
	CtrGpu_WritePackedUVWord(&p->u1, texWord1 | tpageMask);
	CtrGpu_WritePackedUVWord(&p->u2, RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET));

	RenderBucket_LinkPrimRaw(otEntry, p, 0x07000000);
	ctx->primMem->cursor = (char *)p + 0x20;
	return 0;
}

static int RenderBucket_DrawInstPrim_LitTexture(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_LitTextureAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DrawInstPrim_GhostAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	u32 *otEntry;
	int alpha = ctx->idpp->alphaScale;
	struct RenderBucketGhostMaskPacket *mask;

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	// Alpha-zero ghosts tail-call the normal primitive writer at retail
	// 0x8006adc8, which is represented by the shared native normal writer.
	if (alpha == 0)
	{
		return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);
	}

	if ((char *)ctx->primMem->cursor + 0x40 >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .colors = {RenderFace_Fade(ctx->tempColor[1], ctx->fadeTarget, alpha),
		                RenderFace_Fade(ctx->tempColor[2], ctx->fadeTarget, alpha),
		                RenderFace_Fade(ctx->tempColor[3], ctx->fadeTarget, alpha)},
		    .blend = true, .ghost = true});
	}
	MTC2(ctx->tempColor[1], 20);
	MTC2(ctx->tempColor[2], 21);
	MTC2(ctx->tempColor[3], 22);
	MTC2(alpha, 8);

	gte_dpct();
	mask = (struct RenderBucketGhostMaskPacket *)ctx->primMem->cursor;
	mask->drawMode = 0xe1000a40;
	mask->pad = 0;
	mask->colorAndCode = RenderBucket_Scratch()->split.fadeColor.word;
	mask->xy0 = (u32)MFC2(12);
	mask->xy1 = (u32)MFC2(13);
	mask->xy2 = (u32)MFC2(14);

	if (tex == 0)
	{
		struct RenderBucketGhostFlatPacket *packet = (struct RenderBucketGhostFlatPacket *)mask;

		packet->drawMode = 0xe1000a20;
		packet->pad = 0;
		packet->body.color0AndCode = 0x32000000 | (u32)MFC2(20);
		packet->body.xy0 = (u32)MFC2(12);
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = (u32)MFC2(13);
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = (u32)MFC2(14);

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0e000000);
		ctx->primMem->cursor = packet + 1;
	}
	else
	{
		struct RenderBucketGhostTexturedPacket *packet = (struct RenderBucketGhostTexturedPacket *)mask;
		u32 texWord1 = (RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET) & ~0x00600000U) | 0x00200000U;

		packet->body.color0AndCode = 0x36000000 | (u32)MFC2(20);
		packet->body.xy0 = (u32)MFC2(12);
		packet->body.uv0 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET);
		packet->body.color1 = (u32)MFC2(21);
		packet->body.xy1 = (u32)MFC2(13);
		packet->body.uv1 = texWord1;
		packet->body.color2 = (u32)MFC2(22);
		packet->body.xy2 = (u32)MFC2(14);
		packet->body.uv2 = RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET);

		RenderBucket_LinkPrimRaw(otEntry, packet, 0x0f000000);
		ctx->primMem->cursor = packet + 1;
	}

	return 0;
}

static int RenderBucket_DrawInstPrim_Ghost(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	return RenderBucket_DrawInstPrim_GhostAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0);
}

static int RenderBucket_DispatchDrawInstPrimAtRange(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0)
{
	switch ((u32)(u32)ctx->inst->funcPtr[1])
	{
	case RB_RETAIL_INST_PRIM_SELECT_RANGE:
		return RenderBucket_DrawInstPrim_SelectRange(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_NORMAL:
		return RenderBucket_DrawInstPrim_NormalAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_DEPTH_FADE:
		return RenderBucket_DrawInstPrim_DepthFadeAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_KEY_TOKEN:
		return RenderBucket_DrawInstPrim_KeyRelicTokenAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_CLAMP_DEPTH:
		return RenderBucket_DrawInstPrim_ClampDepthAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_LIT_TEXTURE:
		return RenderBucket_DrawInstPrim_LitTextureAtRange(ctx, command, tex, activeRange, depthMac0);

	case RB_RETAIL_INST_PRIM_GHOST:
		return RenderBucket_DrawInstPrim_GhostAtRange(ctx, command, tex, activeRange, depthMac0);

	default:
		// TODO(aalhendi): Port any newly observed Instance+0x60 primitive writers.
		// Do not draw through the normal writer here; that masks live retail rows.
		return 0;
	}
}

static int RenderBucket_DispatchDrawInstPrim(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	switch ((u32)(u32)ctx->inst->funcPtr[1])
	{
	case RB_RETAIL_INST_PRIM_SELECT_RANGE:
		return RenderBucket_DrawInstPrim_SelectRange(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_NORMAL:
		return RenderBucket_DrawInstPrim_Normal(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_DEPTH_FADE:
		return RenderBucket_DrawInstPrim_DepthFade(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_KEY_TOKEN:
		return RenderBucket_DrawInstPrim_KeyRelicToken(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_CLAMP_DEPTH:
		return RenderBucket_DrawInstPrim_ClampDepth(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_LIT_TEXTURE:
		return RenderBucket_DrawInstPrim_LitTexture(ctx, command, tex, depthMac0);

	case RB_RETAIL_INST_PRIM_GHOST:
		return RenderBucket_DrawInstPrim_Ghost(ctx, command, tex, depthMac0);

	default:
		// TODO(aalhendi): Port any newly observed Instance+0x60 primitive writers.
		// Do not draw through the normal writer here; that masks live retail rows.
		return 0;
	}
}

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

	if (ctx->models)
	{
		const int alpha = ctx->idpp->alphaScale;
		struct RenderBucketSpecialFace face = {
		    .split = {v0, v1, v2}, .colors = {v0->color, v1->color, v2->color},
		    .blend = tex && (tex->tpage & 0x60) != 0x60};
		if (alpha && RenderBucket_OTEntryPassesDpctGate(otEntry))
		{
			for (int i = 0; i < 3; i++)
			{
				face.colors[i] = RenderFace_Fade(face.colors[i], ctx->fadeTarget, alpha);
			}
		}
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, face);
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
		p->u2 = (u8)v2->uv;
		p->v2 = (u8)(v2->uv >> 8);
		RenderBucket_LinkPrimRaw(otEntry, p, 0x09000000);
		ctx->primMem->cursor = (char *)p + 0x28;
	}

	return 0;
}

static u32 RenderBucket_TextureWordWithSplitUv(u32 texWord, u16 uv)
{
	return (texWord & 0xffff0000U) | uv;
}

static int RenderBucket_SplitFacing(struct RenderBucketDrawContext *ctx, u32 command, const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2)
{
	if (ctx->models)
	{
		const NativeProjectionVertex points[] = {v0->point, v1->point, v2->point};
		return RenderBucket_NativeFacing(ctx, command, points);
	}
	MTC2(v0->sxy, 12);
	MTC2(v0->sz, 17);
	MTC2(v1->sxy, 13);
	MTC2(v1->sz, 18);
	MTC2(v2->sxy, 14);
	MTC2(v2->sz, 19);
	return RenderBucket_Facing(ctx, command);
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
	(void)command;
	u32 *otEntry;
	u32 color0;
	u32 color1;
	u32 color2;
	POLY_GT3 *p;

	if (tex == 0)
	{
		return 0;
	}

	otEntry = RenderBucket_GetNormalOTEntry(activeRange, depthMac0);
	if (otEntry == 0)
	{
		return 0;
	}

	color0 = RenderBucket_DepthFadeColor(ctx, v0->color, ctx->models ? (int)v0->point.w : (int)v0->sz);
	color1 = RenderBucket_DepthFadeColor(ctx, v1->color, ctx->models ? (int)v1->point.w : (int)v1->sz);
	color2 = RenderBucket_DepthFadeColor(ctx, v2->color, ctx->models ? (int)v2->point.w : (int)v2->sz);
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
	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .split = {v0, v1, v2}, .colors = {color0, color1, color2},
		    .blend = true});
	}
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
	p->u2 = (u8)v2->uv;
	p->v2 = (u8)(v2->uv >> 8);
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

	if (alpha == 0)
	{
		return RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(ctx, command, tex, otEntry, v0, v1, v2);
	}

	if ((char *)ctx->primMem->cursor + 0x40 >= (char *)ctx->primMem->guardEnd)
	{
		return -1;
	}

	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .split = {v0, v1, v2}, .colors = {RenderFace_Fade(v0->color, ctx->fadeTarget, alpha),
		                RenderFace_Fade(v1->color, ctx->fadeTarget, alpha),
		                RenderFace_Fade(v2->color, ctx->fadeTarget, alpha)},
		    .blend = true, .ghost = true});
	}
	MTC2(v0->color, 20);
	MTC2(v1->color, 21);
	MTC2(v2->color, 22);
	MTC2(alpha, 8);

	gte_dpct();
	mask = (struct RenderBucketGhostMaskPacket *)ctx->primMem->cursor;
	mask->drawMode = 0xe1000a40;
	mask->pad = 0;
	mask->colorAndCode = RenderBucket_Scratch()->split.fadeColor.word;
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

	signedTest = RenderBucket_SplitFacing(ctx, command, v0, v1, v2);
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
	const u32 color = RenderBucket_LightFlatTextureColor(ctx, v0->color, signedTest);
	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .split = {v0, v1, v2}, .colors = {color, color, color},
		    .blend = codeWord == 0x26000000, .pageMask = tpageMask});
	}
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | color);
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

	signedTest = RenderBucket_SplitFacing(ctx, command, v0, v1, v2);
	if (signedTest < 0)
	{
		otEntry++;
	}

	texWord0 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD0_OFFSET), v0->uv);
	texWord1 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD1_OFFSET), v1->uv);
	texWord2 = RenderBucket_TextureWordWithSplitUv(RenderBucket_ReadTextureWord(tex, RENDER_BUCKET_TEX_WORD2_OFFSET), v2->uv);

	if ((texWord1 & 0x00600000U) != 0)
	{
		u32 otSide = sceneOrder.root ? 0 : RenderBucket_OTAddress(otEntry) << 3;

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
	const u32 color = RenderBucket_LightFlatTextureColor(ctx, v0->color, signedTest);
	if (ctx->models)
	{
		return RenderBucket_EmitSpecial(ctx, otEntry, tex, (struct RenderBucketSpecialFace){
		    .split = {v0, v1, v2}, .colors = {color, color, color},
		    .blend = codeWord == 0x26000000, .pageMask = tpageMask});
	}
	p = ctx->primMem->cursor;
	CtrGpu_WriteColorCode(&p->r0, codeWord | color);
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
		u32 *slot = RenderBucket_GetClampedOTEntry(ctx, activeRange, &depthMac0);
		return RenderBucket_DrawSplitPrimitiveNormalAtOTEntry(ctx, command, tex, slot, v0, v1, v2);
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

static void RenderBucket_ProjectSplitVertex(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *v)
{
	(void)ctx;
	// NOTE(aalhendi): Source-backs retail generated-vertex SXY/SZ stores.
	MTC2(v->xy, 0);
	MTC2(v->z, 1);
	gte_rtps();
	v->sxy = MFC2(14);
	v->sz = MFC2(19);
}

static void RenderBucket_ProjectIntersection(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                              const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to)
{
	if (ctx->models)
	{
		dst->point = RenderFace_Intersection(from->point, to->point, from->splitDist, to->splitDist);
	}
	else
	{
		RenderBucket_ProjectSplitVertex(ctx, dst);
	}
}

static void RenderBucket_BuildDepthSplitIntersection(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                                     const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to, int hasTexture)
{
	dst->z = (u32)ctx->splitPlane;
	RenderBucket_SplitInterpolateVertex(dst, from, to, hasTexture);
	RenderBucket_ProjectIntersection(ctx, dst, from, to);
}

static int RenderBucket_SelectSplitHelperRange(struct RenderBucketDrawContext *ctx, u32 command, int helperRange)
{
	if ((u32)ctx->inst->funcPtr[1] == RB_RETAIL_INST_PRIM_SELECT_RANGE)
	{
		return RenderBucket_SelectPrimitiveActiveRange(ctx, command);
	}

	return helperRange;
}

static int RenderBucket_DrawDepthSplitCandidate(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0,
                                                const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2, int guardDist)
{
	if (guardDist >= 0)
	{
		return 0;
	}

	activeRange = RenderBucket_SelectSplitHelperRange(ctx, command, activeRange);
	return RenderBucket_DrawSplitPrimitiveAtRange(ctx, command, tex, activeRange, depthMac0, v0, v1, v2);
}

static int RenderBucket_DrawSplitClipped(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	const struct RenderBucketSplitVertex *a;
	const struct RenderBucketSplitVertex *b;
	const struct RenderBucketSplitVertex *c;
	struct RenderBucketProjectedRegs savedRegs;
	struct RenderBucketSplitVertex ab;
	struct RenderBucketSplitVertex ac;
	struct RenderBucketSplitVertex bc;
	struct RenderBucketSplitVertex cb;
	int hasTexture = tex != 0;
	int primaryRange;
	int secondaryRange;
	int signMask = 0;

	RenderBucket_AssignSplitUvs(ctx, tex);
	savedRegs.saved = false;
	if (!ctx->models)
	{
		RenderBucket_StoreProjectedRegs(&savedRegs);
	}

	a = &ctx->tempSplit[1];
	b = &ctx->tempSplit[2];
	c = &ctx->tempSplit[3];

	if (a->splitDist < 0)
	{
		signMask |= 1;
	}
	if (b->splitDist < 0)
	{
		signMask |= 2;
	}
	if (c->splitDist < 0)
	{
		signMask |= 4;
	}

	// Preserve candidate order and scratch[0x3c]/scratch[0x40] range switching.
	// Native carries the
	// scratch vertices as explicit structs, then dispatches through the current
	// Instance+0x60 primitive writer.
	switch (signMask)
	{
	case 0:
		return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, 0);

	case 7:
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0, a, b, c, a->splitDist));

	case 1:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &ac, a, c, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, &ac, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, c, &ab, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &ac, a, &ab, a->splitDist));

	case 2:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &cb, c, b, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, a, &ab, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, &cb, c, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, b, &cb, &ab, b->splitDist));

	case 4:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ac, a, c, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &bc, b, c, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, &bc, &ac, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, a, b, &ac, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &bc, c, &ac, c->splitDist));

	case 3:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ac, a, c, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &bc, b, c, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, &bc, &ac, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, a, b, &ac, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &bc, c, &ac, c->splitDist));

	case 5:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &cb, c, b, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, a, &ab, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, &cb, c, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, b, &cb, &ab, b->splitDist));

	case 6:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildDepthSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildDepthSplitIntersection(ctx, &ac, a, c, hasTexture);
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, &ac, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, c, &ab, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawDepthSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &ac, a, &ab, a->splitDist));
	}

	return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, 0);
}

static void RenderBucket_BuildWaterSplitIntersection(struct RenderBucketDrawContext *ctx, struct RenderBucketSplitVertex *dst,
                                                     const struct RenderBucketSplitVertex *from, const struct RenderBucketSplitVertex *to, int hasTexture)
{
	RenderBucket_WaterSplitInterpolateVertex(ctx, dst, from, to, hasTexture, ctx->idpp->splitLine);
	RenderBucket_ProjectIntersection(ctx, dst, from, to);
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
			if (ctx->models)
			{
				v0->point.x += 3;
				v1->point.x += 3;
				v2->point.x += 3;
			}
			else
			{
				v0->sxy = RenderBucket_WaterSplitOffsetSxyX(v0->sxy);
				v1->sxy = RenderBucket_WaterSplitOffsetSxyX(v1->sxy);
				v2->sxy = RenderBucket_WaterSplitOffsetSxyX(v2->sxy);
			}
		}
		return 1;
	}

	return guardDist < 0;
}

static int RenderBucket_DrawWaterSplitCandidate(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int activeRange, int depthMac0,
                                                const struct RenderBucketSplitVertex *v0, const struct RenderBucketSplitVertex *v1,
                                                const struct RenderBucketSplitVertex *v2, int guardDist)
{
	struct RenderBucketSplitVertex out0 = *v0;
	struct RenderBucketSplitVertex out1 = *v1;
	struct RenderBucketSplitVertex out2 = *v2;

	if (RenderBucket_ApplyWaterSplitSideSelector(ctx, guardDist, &out0, &out1, &out2) == 0)
	{
		return 0;
	}

	activeRange = RenderBucket_SelectSplitHelperRange(ctx, command, activeRange);
	return RenderBucket_DrawSplitPrimitiveAtRange(ctx, command, tex, activeRange, depthMac0, &out0, &out1, &out2);
}

static int RenderBucket_DrawWaterSplitClipped(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	const struct RenderBucketSplitVertex *a;
	const struct RenderBucketSplitVertex *b;
	const struct RenderBucketSplitVertex *c;
	struct RenderBucketProjectedRegs savedRegs;
	struct RenderBucketSplitVertex ab;
	struct RenderBucketSplitVertex ac;
	struct RenderBucketSplitVertex bc;
	struct RenderBucketSplitVertex cb;
	int hasTexture = tex != 0;
	int primaryRange;
	int secondaryRange;
	int signMask = 0;

	RenderBucket_AssignSplitUvs(ctx, tex);
	savedRegs.saved = false;
	if (!ctx->models)
	{
		RenderBucket_StoreProjectedRegs(&savedRegs);
	}

	a = &ctx->tempSplit[1];
	b = &ctx->tempSplit[2];
	c = &ctx->tempSplit[3];

	if (a->splitDist < 0)
	{
		signMask |= 1;
	}
	if (b->splitDist < 0)
	{
		signMask |= 2;
	}
	if (c->splitDist < 0)
	{
		signMask |= 4;
	}

	// Preserve the retail candidate topology. Native uses explicit split vertices
	// instead of the scratch/GTE tail-call ABI.
	switch (signMask)
	{
	case 0:
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, ctx->idpp->otRangeSecondary, depthMac0, a, b, c, a->splitDist));

	case 7:
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0, a, b, c, a->splitDist));

	case 1:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &ac, a, c, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, &ac, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, c, &ab, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &ac, a, &ab, a->splitDist));

	case 6:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &ac, a, c, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, &ac, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, c, &ab, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &ac, a, &ab, a->splitDist));

	case 2:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &cb, c, b, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, a, &ab, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, &cb, c, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, b, &cb, &ab, b->splitDist));

	case 5:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ab, a, b, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &cb, c, b, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, c, a, &ab, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, &cb, c, &ab, c->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, b, &cb, &ab, b->splitDist));

	case 3:
		primaryRange = ctx->idpp->otRangeNormal;
		secondaryRange = ctx->idpp->otRangeSecondary;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ac, a, c, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &bc, b, c, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, &bc, &ac, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, a, b, &ac, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &bc, c, &ac, c->splitDist));

	case 4:
		primaryRange = ctx->idpp->otRangeSecondary;
		secondaryRange = ctx->idpp->otRangeNormal;
		RenderBucket_BuildWaterSplitIntersection(ctx, &ac, a, c, hasTexture);
		RenderBucket_BuildWaterSplitIntersection(ctx, &bc, b, c, hasTexture);
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, b, &bc, &ac, b->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		if (RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, primaryRange, depthMac0, a, b, &ac, a->splitDist) < 0)
		{
			return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, -1);
		}
		return RenderBucket_RestoreProjectedRegsAndReturn(
		    &savedRegs, RenderBucket_DrawWaterSplitCandidate(ctx, command, tex, secondaryRange, depthMac0, &bc, c, &ac, c->splitDist));
	}

	return RenderBucket_RestoreProjectedRegsAndReturn(&savedRegs, 0);
}

static struct RenderPoseSlot *RenderBucket_ModelPose(const struct RenderBucketDrawContext *ctx)
{
	const struct InstDrawPerPlayer *draw = ctx->idpp;
	if (!ctx->transform || (!renderCapture.recording && !renderCapture.valid) ||
	    (draw->unkF0 != RB_RETAIL_UNCOMPRESS_NORMAL && draw->unkF0 != RB_RETAIL_UNCOMPRESS_NEXTFRAME))
	{
		return NULL;
	}
	const bool blend = draw->unkF0 == RB_RETAIL_UNCOMPRESS_NEXTFRAME && draw->ptrNextFrame;
	return RenderPoseCache_Find(&renderPoseCache, (struct RenderPoseKey){
	    .current = ctx->mf, .next = blend ? draw->ptrNextFrame : NULL, .commands = draw->ptrCommandList,
	    .deltas = draw->ptrDeltaArray, .blend = blend ? draw->vertexBlend : 0,
	});
}

static void RenderBucket_BeginModel(struct RenderBucketDrawContext *ctx)
{
	const u32 prim = (u32)ctx->inst->funcPtr[1];
	ctx->projectScreen = ctx->models != NULL;
	if (prim != RB_RETAIL_INST_PRIM_NORMAL && prim != RB_RETAIL_INST_PRIM_SELECT_RANGE && prim != RB_RETAIL_INST_PRIM_CLAMP_DEPTH)
	{
		return;
	}
	// Menu previews have a private model OT even when projection stays on the CPU.
	if (!(ctx->inst->flags & (SCREENSPACE_INSTANCE | PRESERVE_OT_FACE_ORDER)))
	{
		ctx->faceOrder = &renderFaceOrder;
	}
	if (!ctx->depthModel || !ctx->models || ctx->queueIndex >= ctx->models->transformCount)
	{
		return;
	}
	const struct NativeModelTransform *transform = &ctx->models->transforms[ctx->queueIndex];
	ctx->directOpaque = ctx->faceOrder && sceneOrder.root && !(ctx->inst->flags & RB_INSTANCE_SKIP_OT_RANGE) &&
	                    RenderFaceOrder_CanUseDepth(ctx->idpp->depthOffset[0], transform->lens[3]);
	if (!transform->lens[2])
	{
		ctx->projectedDepthScale = transform->lens[3];
		return;
	}
	ctx->projectScreen = false;
	ctx->transform = ctx->queueIndex + 1;
	ProjectionEye_FromRows(ctx->eye, transform->rows);
}

// The mixed ordering table still uses integer depth. Face orientation in
// model space avoids projecting the three vertices just to run NCLIP.
static bool RenderBucket_ModelFace(struct RenderBucketDrawContext *ctx, u32 command, int *depthMac0,
                                   int depths[3], bool extend, bool reuseFirst, bool mirror)
{
	const MATRIX *m = &ctx->idpp->mvp;
	const struct RenderBucketPackedVertex *vertices = &ctx->tempPacked[1];
	struct RenderBucketPackedVertex reflected[3];
	if (mirror)
	{
		for (int i = 0; i < 3; i++)
		{
			reflected[i] = RenderFace_Reflect(vertices[i], ctx->idpp->splitLine);
		}
		vertices = reflected;
	}
	// Advance even for rejected triangles. The next strip face shares two points.
	if (extend)
	{
		if (!reuseFirst)
		{
			depths[0] = depths[1];
		}
		depths[1] = depths[2];
	}
	else
	{
		depths[0] = RenderFace_Depth(m, vertices[0]);
		depths[1] = RenderFace_Depth(m, vertices[1]);
	}
	depths[2] = RenderFace_Depth(m, vertices[2]);
	if (ctx->projectScreen)
	{
		const struct NativeModelProjection *view = ctx->queueIndex < ctx->models->transformCount
		    ? &ctx->models->projections[ctx->queueIndex] : NULL;
		NativeProjectionVertex *p = ctx->screen;
		if (extend)
		{
			if (!reuseFirst)
			{
				p[0] = p[1];
			}
			p[1] = p[2];
		}
		for (int i = extend ? 2 : 0; i < 3; i++)
		{
			p[i] = RenderFace_Project(m, view, vertices[i], ctx->pb->rect.w, ctx->pb->rect.h, (u16)ctx->pb->distanceToScreen_PREV);
		}
	}
	const int nearDepth = (u16)ctx->pb->distanceToScreen_PREV / 2;
	if (depths[0] <= nearDepth || depths[1] <= nearDepth || depths[2] <= nearDepth)
	{
		return false;
	}
	if (ctx->projectScreen)
	{
		const NativeProjectionVertex *p = ctx->screen;
		if (p[0].w <= 0 || p[1].w <= 0 || p[2].w <= 0 ||
		    (p[0].x < 0 && p[1].x < 0 && p[2].x < 0) || (p[0].y < 0 && p[1].y < 0 && p[2].y < 0) ||
		    (p[0].x >= ctx->pb->rect.w && p[1].x >= ctx->pb->rect.w && p[2].x >= ctx->pb->rect.w) ||
		    (p[0].y >= ctx->pb->rect.h && p[1].y >= ctx->pb->rect.h && p[2].y >= ctx->pb->rect.h))
		{
			return false;
		}
	}
	const int sum = depths[0] + depths[1] + depths[2];
	if (command & (1u << 28))
	{
		const NativeProjectionVertex *p = ctx->screen;
		const double area = ctx->projectScreen
		    ? RenderFace_ScreenArea(p)
		    : RenderFace_Area(ctx->eye, vertices[0], vertices[1], vertices[2]);
		const bool reverse = (s32)((u32)(s32)(s16)ctx->idpp->instFlags ^ (command << 2)) < 0;
		if ((reverse != mirror) ? area >= 0 : area <= 0)
		{
			return false;
		}
	}
	*depthMac0 = RenderFaceOrder_Average(sum);
	return true;
}

static bool RenderBucket_ProjectSpecial(struct RenderBucketDrawContext *ctx, u32 command, bool mirror, int *depth)
{
	int depths[3];
	ctx->projectScreen = true;
	// The strip already contains the reused model-space corners. Project
	// each side independently so a rejected mirror cannot disturb the original.
	if (!RenderBucket_ModelFace(ctx, command, depth, depths, false, false, mirror))
	{
		return false;
	}
	for (int i = 0; i < 3; i++)
	{
		ctx->tempSplit[i + 1].point = ctx->screen[i];
	}
	return true;
}

void RenderBucket_DrawFunc_Normal(struct RenderBucketDrawContext *ctx)
{
	RenderBucket_BeginModel(ctx);
	struct RenderPoseSlot *pose = RenderBucket_ModelPose(ctx);
	int depths[3] = {0};
	u32 *pCmd;

	// Native uses the explicit RenderBucketDrawContext command/FIFO ABI.
	pCmd = (u32 *)ctx->idpp->ptrCommandList;
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		if (pose && pose->ready && !(flags & 4))
		{
			decoded.packed = pose->vertices[ctx->vertexIndex];
			*RenderBucket_PackedVertexScratch(stackIndex) = decoded.packed;
			decoded.color = RenderBucket_GetCommandColor(ctx, command);
		}
		else
		{
			decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
			if (pose && !(flags & 4) && !RenderPoseCache_Store(pose, ctx->vertexIndex, decoded.packed))
			{
				pose = NULL;
			}
		}
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		// NOTE(aalhendi): Retail stores the restart command at scratchpad
		// `0x10c` and restores it after the initial RTPT, so the first
		// primitive in a strip is keyed by the first command, not the third.
		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int depthMac0;
			int isValidTexture;
			int shouldDraw;

			shouldDraw = ctx->transform || ctx->projectScreen
			    ? RenderBucket_ModelFace(ctx, drawCommand, &depthMac0, depths, useRtps, reuseFirstVertex, false)
			    : RenderBucket_ProjectPrim_Normal(ctx, drawCommand, useRtps, reuseFirstVertex, &depthMac0);
			if (shouldDraw == 0)
			{
				ctx->stripLength++;
				continue;
			}

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			if (RenderBucket_DispatchDrawInstPrim(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
	// Only a complete command stream can be replayed by another instance.
	if (pose)
	{
		if (pose->ready)
		{
			renderPoseCache.reused += ctx->vertexIndex;
		}
		else
		{
			renderPoseCache.decoded += ctx->vertexIndex;
			pose->ready = true;
		}
	}
}

static u32 RenderBucket_MirrorSpecialPackedXY(struct RenderBucketDrawContext *ctx, u32 packedXY)
{
	u32 mirrorBase = (u32)(s32)(s16)ctx->idpp->splitLine;

	mirrorBase <<= 17;
	return (mirrorBase - (packedXY & 0xffff0000)) | (packedXY & 0xffff);
}

static void RenderBucket_LoadSpecialMirroredRTPT(struct RenderBucketDrawContext *ctx)
{
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[1].xy), 0);
	MTC2(ctx->tempPacked[1].z, 1);
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[2].xy), 2);
	MTC2(ctx->tempPacked[2].z, 3);
	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[3].xy), 4);
	MTC2(ctx->tempPacked[3].z, 5);
	gte_rtpt();
}

static void RenderBucket_LoadSpecialMirroredRTPS(struct RenderBucketDrawContext *ctx, int reuseFirstVertex)
{
	if (reuseFirstVertex != 0)
	{
		// NOTE(aalhendi): Source-backs 0x8006bea8-0x8006beb4: when retail
		// reuses the first original FIFO vertex, it also copies the previous
		// mirrored SXY0/SZ1 scratch pair into the mirrored SXY1/SZ2 slot.
		// Reflection repeats this at 0x8006ccf4-0x8006cd00.
		ctx->specialMirrorRegs.sxy1 = ctx->specialMirrorRegs.sxy0;
		ctx->specialMirrorRegs.sz2 = ctx->specialMirrorRegs.sz1;
	}

	MTC2(RenderBucket_MirrorSpecialPackedXY(ctx, ctx->tempPacked[3].xy), 0);
	MTC2(ctx->tempPacked[3].z, 1);
	MTC2(ctx->specialMirrorRegs.sxy1, 13);
	MTC2(ctx->specialMirrorRegs.sz2, 18);
	MTC2(ctx->specialMirrorRegs.sxy2, 14);
	MTC2(ctx->specialMirrorRegs.sz3, 19);
	gte_rtps();
}

static int RenderBucket_DrawSpecialMirroredPass(struct RenderBucketDrawContext *ctx, u32 command, struct TextureLayout *tex, int depthMac0)
{
	int savedColor1 = ctx->tempColor[1];
	int savedColor2 = ctx->tempColor[2];
	int savedColor3 = ctx->tempColor[3];
	u32 mask = ctx->inst->reflectionRGBA;
	int shift = ctx->inst->specLightX & 31;
	int ret;

	// NOTE(aalhendi): Source-backs the 0x8006bbc0 mirrored-side color path:
	// retail shifts each rolling RGB word by Instance+0x53 and masks by
	// Instance+0x58 before calling the primitive writer on the secondary range.
	ctx->tempColor[1] = (int)(((u32)savedColor1 >> shift) & mask);
	ctx->tempColor[2] = (int)(((u32)savedColor2 >> shift) & mask);
	ctx->tempColor[3] = (int)(((u32)savedColor3 >> shift) & mask);
	ret = RenderBucket_DispatchDrawInstPrimAtRange(ctx, command, tex, ctx->idpp->otRangeSecondary, depthMac0);
	ctx->tempColor[1] = savedColor1;
	ctx->tempColor[2] = savedColor2;
	ctx->tempColor[3] = savedColor3;
	return ret;
}

static int RenderBucket_DrawSpecialPrimitive(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, struct TextureLayout *tex)
{
	if (ctx->models)
	{
		int depth;
		if (RenderBucket_ProjectSpecial(ctx, command, true, &depth) &&
		    RenderBucket_DrawSpecialMirroredPass(ctx, command, tex, depth) < 0)
		{
			return -1;
		}
		if (RenderBucket_ProjectSpecial(ctx, command, false, &depth))
		{
			return RenderBucket_DispatchDrawInstPrimAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depth);
		}
		return 0;
	}

	struct RenderBucketProjectedRegs originalRegs;
	u32 mirrorFlag;
	u32 originalFlag;
	int depthMac0;

	if (useRtps != 0)
	{
		RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadPrimRTPT(ctx);
	}

	RenderBucket_StoreProjectedRegs(&originalRegs);
	if (useRtps != 0)
	{
		RenderBucket_LoadSpecialMirroredRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadSpecialMirroredRTPT(ctx);
	}
	mirrorFlag = CFC2(31);
	RenderBucket_StoreProjectedRegs(&ctx->specialMirrorRegs);

	if (RenderBucket_CheckProjectedPrim(ctx, command, mirrorFlag, 0x8000, &depthMac0) != 0)
	{
		if (RenderBucket_DrawSpecialMirroredPass(ctx, command, tex, depthMac0) < 0)
		{
			return -1;
		}
	}

	RenderBucket_LoadProjectedRegs(&originalRegs);
	// NOTE(aalhendi): Retail reads CFC2(31) again after restoring the
	// original FIFO at 0x8006bda8.
	originalFlag = CFC2(31);
	if (RenderBucket_CheckProjectedPrim(ctx, command, originalFlag, 0, &depthMac0) != 0)
	{
		if (RenderBucket_DispatchDrawInstPrimAtRange(ctx, command, tex, ctx->idpp->otRangeNormal, depthMac0) < 0)
		{
			return -1;
		}
	}

	return 0;
}

static void RenderBucket_SwapActiveRanges(struct RenderBucketDrawContext *ctx)
{
	int range = ctx->idpp->otRangeNormal;

	ctx->idpp->otRangeNormal = ctx->idpp->otRangeSecondary;
	ctx->idpp->otRangeSecondary = range;
}

static int RenderBucket_DrawReflectionPrimitive(struct RenderBucketDrawContext *ctx, u32 command, int useRtps, int reuseFirstVertex, struct TextureLayout *tex)
{
	struct RenderBucketProjectedRegs originalRegs;
	u32 mirrorFlag;
	u32 originalFlag;
	int depthMac0;
	int savedWaterSplitSide = ctx->waterSplitSide;
	if (ctx->models)
	{
		int result = 0;
		if (RenderBucket_ProjectSpecial(ctx, command, true, &depthMac0))
		{
			ctx->waterSplitSide = 0;
			RenderBucket_SwapActiveRanges(ctx);
			result = RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0);
			RenderBucket_SwapActiveRanges(ctx);
		}
		if (result >= 0 && RenderBucket_ProjectSpecial(ctx, command, false, &depthMac0))
		{
			ctx->waterSplitSide = -1;
			result = RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0);
		}
		ctx->waterSplitSide = savedWaterSplitSide;
		return result;
	}

	if (useRtps != 0)
	{
		RenderBucket_LoadPrimRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadPrimRTPT(ctx);
	}

	RenderBucket_StoreProjectedRegs(&originalRegs);
	if (useRtps != 0)
	{
		RenderBucket_LoadSpecialMirroredRTPS(ctx, reuseFirstVertex);
	}
	else
	{
		RenderBucket_LoadSpecialMirroredRTPT(ctx);
	}

	mirrorFlag = CFC2(31);
	RenderBucket_StoreProjectedRegs(&ctx->specialMirrorRegs);
	RenderBucket_StoreSplitProjectedRegs(ctx);
	RenderBucket_SwapActiveRanges(ctx);
	ctx->waterSplitSide = 0;
	if (RenderBucket_CheckProjectedPrim(ctx, command, mirrorFlag, 0x8000, &depthMac0) != 0)
	{
		if (RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0) < 0)
		{
			RenderBucket_SwapActiveRanges(ctx);
			ctx->waterSplitSide = savedWaterSplitSide;
			return -1;
		}
	}
	RenderBucket_SwapActiveRanges(ctx);

	RenderBucket_LoadProjectedRegs(&originalRegs);
	RenderBucket_StoreSplitProjectedRegs(ctx);
	ctx->waterSplitSide = -1;
	originalFlag = CFC2(31);
	if (RenderBucket_CheckProjectedPrim(ctx, command, originalFlag, 0, &depthMac0) != 0)
	{
		if (RenderBucket_DrawWaterSplitClipped(ctx, command, tex, depthMac0) < 0)
		{
			ctx->waterSplitSide = savedWaterSplitSide;
			return -1;
		}
	}

	ctx->waterSplitSide = savedWaterSplitSide;
	return 0;
}

static void RenderBucket_DrawFunc_Special(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// Native uses the explicit RenderBucketDrawContext mirrored FIFO ABI.
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int isValidTexture;

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			if (RenderBucket_DrawSpecialPrimitive(ctx, drawCommand, useRtps, reuseFirstVertex, tex) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}

static void RenderBucket_DrawFunc_Reflection(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// Native uses the explicit RenderBucketDrawContext split/FIFO ABI.
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;
		ctx->tempSplit[0] = ctx->tempSplit[1];
		ctx->tempSplit[1] = ctx->tempSplit[2];
		ctx->tempSplit[2] = ctx->tempSplit[3];
		RenderBucket_InitWaterSplitVertex(ctx, 3, ctx->tempPacked[3].xy, ctx->tempPacked[3].z, color);

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempSplit[1] = ctx->tempSplit[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int isValidTexture;

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			if (RenderBucket_DrawReflectionPrimitive(ctx, drawCommand, useRtps, reuseFirstVertex, tex) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}

static void RenderBucket_DrawFunc_Split(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// The called water split helper begins at 0x8006d094.
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;
		ctx->tempSplit[0] = ctx->tempSplit[1];
		ctx->tempSplit[1] = ctx->tempSplit[2];
		ctx->tempSplit[2] = ctx->tempSplit[3];
		RenderBucket_InitWaterSplitVertex(ctx, 3, ctx->tempPacked[3].xy, ctx->tempPacked[3].z, color);

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempSplit[1] = ctx->tempSplit[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int depthMac0;
			int isValidTexture;
			int shouldDraw;

			shouldDraw = ctx->models
			    ? RenderBucket_ProjectSpecial(ctx, drawCommand, false, &depthMac0)
			    : RenderBucket_ProjectPrim_Split(ctx, drawCommand, useRtps, reuseFirstVertex, &depthMac0);
			if (shouldDraw == 0)
			{
				ctx->stripLength++;
				continue;
			}

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			if (RenderBucket_DrawWaterSplitClipped(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}

static void RenderBucket_DrawFunc_NormalAlt(struct RenderBucketDrawContext *ctx)
{
	u32 *pCmd = (u32 *)ctx->idpp->ptrCommandList;

	// This is the alternate 0x8006a6b8-0x8006a8e0 entry inside
	// RenderBucket_DrawFunc_Normal; native uses the explicit split-vertex ABI.
	pCmd++;

	while (*pCmd != 0xffffffff)
	{
		u32 command = *pCmd++;
		u16 flags = (command >> 24) & 0xff;
		u16 stackIndex = (command >> 16) & 0xff;
		int startsNewStrip;
		int useRtps;
		int reuseFirstVertex;
		u32 drawCommand;
		int color;
		struct RenderBucketUncompressResult decoded;

		if ((command >> 16) == 0)
		{
			RenderBucket_ApplyColorOnlyCommand(ctx, command);
			continue;
		}

		decoded = RenderBucket_DispatchUncompressAnimationFrame(ctx, command, stackIndex);
		color = decoded.color;
		if ((flags & 4) == 0)
		{
			ctx->vertexIndex++;
		}

		ctx->tempPacked[0] = ctx->tempPacked[1];
		ctx->tempPacked[1] = ctx->tempPacked[2];
		ctx->tempPacked[2] = ctx->tempPacked[3];
		ctx->tempPacked[3] = decoded.packed;
		ctx->tempSplit[0] = ctx->tempSplit[1];
		ctx->tempSplit[1] = ctx->tempSplit[2];
		ctx->tempSplit[2] = ctx->tempSplit[3];
		RenderBucket_InitSplitVertex(ctx, 3, ctx->tempPacked[3].xy, ctx->tempPacked[3].z, color);

		ctx->tempColor[0] = ctx->tempColor[1];
		ctx->tempColor[1] = ctx->tempColor[2];
		ctx->tempColor[2] = ctx->tempColor[3];
		ctx->tempColor[3] = color;

		startsNewStrip = (flags & 0x80) != 0;
		if ((startsNewStrip != 0) || (ctx->stripLength == 0))
		{
			ctx->primCommand = command;
		}

		if (startsNewStrip != 0)
		{
			ctx->stripLength = 0;
		}

		useRtps = ctx->stripLength > 2;
		reuseFirstVertex = (useRtps != 0) && ((flags & 0x40) != 0);

		if (reuseFirstVertex != 0)
		{
			ctx->tempPacked[1] = ctx->tempPacked[0];
			ctx->tempSplit[1] = ctx->tempSplit[0];
			ctx->tempColor[1] = ctx->tempColor[0];
		}

		if (ctx->stripLength < 2)
		{
			ctx->stripLength++;
			continue;
		}

		drawCommand = (ctx->stripLength == 2) ? ctx->primCommand : command;

		{
			struct TextureLayout *tex;
			int depthMac0;
			int isValidTexture;
			int shouldDraw;

			shouldDraw = ctx->models
			    ? RenderBucket_ProjectSpecial(ctx, drawCommand, false, &depthMac0)
			    : RenderBucket_ProjectPrim_Split(ctx, drawCommand, useRtps, reuseFirstVertex, &depthMac0);
			if (shouldDraw == 0)
			{
				ctx->stripLength++;
				continue;
			}

			tex = RenderBucket_GetCommandTexture(ctx, drawCommand, &isValidTexture);
			if (isValidTexture == 0)
			{
				ctx->stripLength++;
				continue;
			}

			if (RenderBucket_DrawSplitClipped(ctx, drawCommand, tex, depthMac0) < 0)
			{
				return;
			}
		}

		ctx->stripLength++;
	}
}

static void RenderBucket_SetFarColorFromInstance(struct RenderBucketDrawContext *ctx)
{
	u32 color = ctx->inst->colorRGBA;
	if (ctx->models)
	{
		ctx->fadeTarget = color;
		return;
	}

	MTC2(0, 6);
	CTC2((color >> 16) & 0xff0, 21);
	CTC2((color >> 8) & 0xff0, 22);
	CTC2(color & 0xff0, 23);
}

static int RenderBucket_RunInstanceSetupCallback(struct RenderBucketDrawContext *ctx)
{
	switch ((u32)(u32)ctx->inst->funcPtr[0])
	{
	case RB_RETAIL_INST_SETUP_LIGHT_COLOR:
		if (ctx->models)
		{
			ctx->fadeTarget = ctx->inst->colorRGBA;
			return 1;
		}
		CTC2(ctx->inst->specLightX, 16);
		CTC2((u16)ctx->inst->reflectionRGBA, 17);
		CTC2(RenderBucket_ReadPackedWord(&ctx->idpp->halfVector.x), 19);
		CTC2((u16)ctx->idpp->halfVector.z, 20);
		RenderBucket_SetFarColorFromInstance(ctx);
		return 1;

	case RB_RETAIL_INST_SETUP_COLOR:
		RenderBucket_SetFarColorFromInstance(ctx);
		return 1;

	case RB_RETAIL_INST_SETUP_ZERO_COLOR:
		if (ctx->models)
		{
			ctx->fadeTarget = 0;
			return 1;
		}
		CTC2(0, 21);
		CTC2(0, 22);
		CTC2(0, 23);
		return 1;

	case RB_RETAIL_INST_SETUP_FADE_COLOR:
		// The syms label calls this Draw_KartGhost, but this is the
		// Instance+0x5c setup/fade callback.
		if (ctx->inst->colorRGBA != 0)
		{
			RenderBucket_SetFarColorFromInstance(ctx);
			return 1;
		}

		{
			union RenderBucketScratchColor *scratchFade = &RenderBucket_Scratch()->split.fadeColor;
			int fade = (int)((u32)(0x1000 - (s32)ctx->inst->alphaScale) >> 5);

			scratchFade->r = (u8)fade;
			scratchFade->g = (u8)fade;
			scratchFade->b = (u8)fade;
			scratchFade->code = 0x22;
			if (ctx->inst->alphaScale == 0x1000)
			{
				return 0;
			}
		}

		RenderBucket_SetFarColorFromInstance(ctx);
		return 1;

	default:
		// TODO(aalhendi): Port the remaining Instance+0x5c setup callbacks when
		// their selector rows become live. Do not substitute the common-color path;
		// that hides missing retail setup callbacks.
		return 0;
	}
}

static void RenderBucket_DispatchDrawFunc(struct RenderBucketDrawContext *ctx)
{
	// NOTE(aalhendi): Retail RenderBucket_Execute copies the per-model color
	// cache to scratchpad 0x140 before Instance+0x5c setup callback dispatch.
	const u64 setup = NativePerf_DetailStart();
	RenderBucket_CopyScratchColorCache(ctx);

	const int ready = RenderBucket_RunInstanceSetupCallback(ctx);
	NativePerf_DetailEnd(NATIVE_DETAIL_INSTANCE_SETUP, setup);
	if (!ready)
	{
		return;
	}

	const u64 draw = NativePerf_DetailStart();
	enum NativePerfDetail path = NATIVE_DETAIL_INSTANCE_SPECIAL;
	switch ((u32)ctx->idpp->unkEC)
	{
	case RB_RETAIL_DRAWFUNC_NORMAL:
		RenderBucket_DrawFunc_Normal(ctx);
		if (ctx->faceOrder && ctx->faceOrder->count)
		{
			RenderFaceOrder_Flush(ctx->faceOrder);
		}
		path = ctx->transform ? NATIVE_DETAIL_INSTANCE_NATIVE : NATIVE_DETAIL_INSTANCE_NORMAL;
		break;

	case RB_RETAIL_DRAWFUNC_NORMAL_ALT:
		RenderBucket_DrawFunc_NormalAlt(ctx);
		break;

	case RB_RETAIL_DRAWFUNC_SPLIT:
		RenderBucket_DrawFunc_Split(ctx);
		break;

	case RB_RETAIL_DRAWFUNC_SPECIAL:
		RenderBucket_DrawFunc_Special(ctx);
		break;

	case RB_RETAIL_DRAWFUNC_REFLECTION:
		RenderBucket_DrawFunc_Reflection(ctx);
		break;

	default:
		// TODO(aalhendi): Port any newly observed draw handlers.
		// Do not fall through to normal draw; that masks live retail handler rows.
		return;
	}
	NativePerf_DetailEnd(path, draw);
}

static int RenderBucket_PrepareDrawContext(struct RenderBucketDrawContext *ctx, struct Instance *inst, struct Instance *instPlayerBase, struct PrimMem *primMem)
{
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();
	struct InstDrawPerPlayer *idpp;
	struct PushBuffer *pb;
	struct ModelHeader *mh;
	struct ModelFrame *mf;
	struct ModelFrame *nextFrame;

	if (inst == 0)
	{
		return 0;
	}

	if (inst->model == 0)
	{
		return 0;
	}

	idpp = RenderBucket_InstancePlayerIdpp(instPlayerBase);
	pb = idpp->pushBuffer;
	if (pb == 0)
	{
		return 0;
	}

	if ((idpp->instFlags & 0x40) == 0)
	{
		return 0;
	}

	if ((idpp->instFlags & 0x80) != 0)
	{
		return 0;
	}

	mh = idpp->mh;
	if (mh == 0)
	{
		return 0;
	}

	if ((mh->ptrCommandList == 0) || (mh->ptrColors == 0))
	{
		return 0;
	}

	mf = idpp->ptrCurrFrame;
	if (mf == 0)
	{
		return 0;
	}
	nextFrame = idpp->ptrNextFrame;

	scratch->instPtr32 = (u32)(u32)inst;
	if (scratch->pushBufferPtr32 != (u32)(u32)pb)
	{
		scratch->pushBufferPtr32 = (u32)(u32)pb;
		scratch->geomW = pb->rect.w;
		scratch->geomH = pb->rect.h;
		if (!ctx->models)
		{
			gte_SetGeomOffset(pb->rect.w >> 1, pb->rect.h >> 1);
			gte_SetGeomScreen(pb->distanceToScreen_PREV);
		}
	}
	if (nextFrame != 0)
	{
		scratch->frameOrigin.xy.x = mf->pos.x + nextFrame->pos.x;
		scratch->frameOrigin.xy.y = mf->pos.y + nextFrame->pos.y;
		scratch->frameOrigin.z = RenderBucket_MipsSll(mf->pos.z + nextFrame->pos.z, 1);
	}
	else
	{
		scratch->frameOrigin.xy.x = mf->pos.x & 0x7fff;
		scratch->frameOrigin.xy.y = mf->pos.y;
		scratch->frameOrigin.z = mf->pos.z;
	}

	if (!ctx->models)
	{
		gte_SetRotMatrix(&idpp->mvp);
		gte_SetTransMatrix(&idpp->mvp);
	}
	scratch->instFlags = idpp->instFlags;
	scratch->split.alphaScale = idpp->alphaScale;
	if ((idpp->instFlags & SPLIT_STATE_MASK) != 0)
	{
		if (!ctx->models)
		{
			RenderBucket_GteLoadLightMatrixWords(&idpp->m3x3);
		}
		// NOTE(aalhendi): Retail Execute owns these split scratch words before
		// callback dispatch.
		scratch->splitLinePrimary = idpp->splitLine;
		scratch->split.splitLineSecondary = idpp->splitLine;
		scratch->split.splitLineTertiary = idpp->splitLine;
		scratch->splitInstanceSpecLightX = (u8)inst->specLightX;
		scratch->splitReflectionRGBA = inst->reflectionRGBA;
		scratch->split.splitFixedLine = ((u32)(s32)idpp->splitLine) << 17;
		scratch->split.splitCounterPrimary = 0;
		scratch->split.splitCounterSecondary = 0;
		ctx->splitPlane = ctx->models ? 2 * (u16)pb->distanceToScreen_PREV - idpp->mvp.t[2]
		                              : ((s32)CFC2(26) << 1) - (s32)CFC2(7);
	}

	// NOTE(aalhendi): Retail 0x8006ac94 clears scratch 0x58 before setup/draw.
	scratch->setupDrawClear = 0;

	ctx->inst = inst;
	ctx->idpp = idpp;
	ctx->pb = pb;
	ctx->primMem = primMem;
	ctx->mh = mh;
	ctx->mf = mf;
	ctx->vertData = MODELFRAME_GETVERT(mf);
	ctx->waterSplitSide = -1;
	if (nextFrame != 0)
	{
		ctx->nextVertData = (char *)nextFrame + mf->vertexOffset;
	}
	return 1;
}

static void RenderBucket_Execute(struct GameTracker *game, struct RenderBucketEntry *entry, bool sample, bool measureGrid)
{
	struct PrimMem *memory = &game->backBuffer->primMem;
	const struct SceneRenderer *renderer = &renderCapture.renderer;
	struct NativeModelStream *models = renderer->nativeModels ? &nativeModels[sample] : NULL;
	const struct RenderBucketEntry *first = entry;
	// Count a kart once even if multiple entries emit primitives for it.
	bool submitted[RACE_FIELD_CONFIG_MAX_RACERS] = {false};
	struct RenderBucketExecuteScratch *scratch = RenderBucket_Scratch();

	// Native uses the explicit RenderBucketDrawContext scratch/register ABI.
	scratch->primMemPtr32 = (u32)(u32)memory;
	scratch->pushBufferPtr32 = 0;
	for (; entry->inst != 0; entry++)
	{
		struct RenderBucketDrawContext ctx = {.models = models, .queueIndex = entry - first};

		scratch->nextEntryPtr32 = (u32)(u32)(entry + 1);

		const u64 prepare = NativePerf_DetailStart();
		const int ready = RenderBucket_PrepareDrawContext(&ctx, entry->inst, entry->instPlayerBase, memory);
		NativePerf_DetailEnd(NATIVE_DETAIL_INSTANCE_PREPARE, prepare);
		if (!ready)
		{
			continue;
		}

		ctx.depthModel = SceneRenderer_DepthModel(renderer, game, ctx.pb, ctx.inst->flags);
		void *start = memory->cursor;
		int kart = -1;
		if (measureGrid || (prepare && !sample))
		{
			for (int i = 0; i < RACE_FIELD_CONFIG_MAX_RACERS; i++)
			{
				const struct Driver *driver = game->drivers[i];
				if (driver && driver->instSelf == ctx.inst)
				{
					kart = i;
					break;
				}
			}
		}
		const u64 dispatch = NativePerf_DetailStart();
		RenderBucket_DispatchDrawFunc(&ctx);
		NativePerf_DetailEnd(sample ? NATIVE_DETAIL_INSTANCE_SAMPLE :
		                     kart >= 0 ? NATIVE_DETAIL_INSTANCE_KART : NATIVE_DETAIL_INSTANCE_OTHER, dispatch);
		if (measureGrid && kart >= 0 && start != memory->cursor)
		{
			submitted[kart] = true;
		}
		if (renderCapture.recording)
		{
			RenderCapture_MarkModel(ctx.inst, ctx.idpp, start, memory->cursor);
		}
	}
	if (measureGrid)
	{
		int spawned = 0, drawn = 0, moving = 0;
		for (int i = 0; i < RACE_FIELD_CONFIG_MAX_RACERS; i++)
		{
			const struct Driver *driver = game->drivers[i];
			spawned += driver != NULL;
			moving += driver && driver->speedApprox != 0 && game->trafficLightsTimer <= 0;
			drawn += submitted[i];
		}
		NativePerf_RecordGrid(spawned, drawn, moving);
	}
}
