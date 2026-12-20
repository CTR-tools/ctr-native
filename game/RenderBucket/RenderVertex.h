#pragma once

#include "RenderPose.h"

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

// Keep the retail midpoint as an anchor. Its packed rounding can differ
// from averaging the two individually packed endpoints.
static inline int RenderVertex_Interpolate(int mid, int end, int distance)
{
	return mid + (end - mid) * distance / (FP_ONE / 2);
}

static inline SVec3 RenderVertex_Origin(const struct RenderPoseFrames *frames)
{
	SVec3 a = frames->current->pos;
	if (!frames->next)
	{
		return a;
	}
	SVec3 b = frames->next->pos;
	// Retail QueueDraw 0x80070db4 rounds the midpoint Y down to an even value.
	SVec3 mid = {.x = (a.x + b.x) >> 1, .y = ((a.y + b.y) >> 2) * 2, .z = (a.z + b.z) >> 1};
	int offset = frames->vertexBlend - FP_ONE / 2;
	if (!offset)
	{
		return mid;
	}
	SVec3 end = offset < 0 ? a : b;
	int distance = offset < 0 ? -offset : offset;
	return (SVec3){
		.x = RenderVertex_Interpolate(mid.x, end.x, distance),
		.y = RenderVertex_Interpolate(mid.y, end.y, distance),
		.z = RenderVertex_Interpolate(mid.z, end.z, distance),
	};
}

static inline struct RenderBucketPackedVertex RenderVertex_Pack(const struct ModelFrame *frame, const RenderBucketVertex *v)
{
	u32 origin = CTR_PackS16Pair(frame->pos.x & 0x7fff, frame->pos.y);
	u32 xz = CTR_PackS16Pair(v->x, v->z);
	// Preserve the carry from X into the upper half of the packed sum.
	return (struct RenderBucketPackedVertex){((origin + xz) << 2) & 0xfff8ffff, (u32)(frame->pos.z + v->y) << 2};
}

static inline struct RenderBucketPackedVertex RenderVertex_Blend(const struct ModelFrame *a, const struct ModelFrame *b,
                                                                 const RenderBucketVertex *v, const RenderBucketVertex *w, int blend)
{
	// Retail decoder 0x8006b464 sums both origins before scaling.
	u32 origin = CTR_PackS16Pair(a->pos.x + b->pos.x, a->pos.y + b->pos.y);
	u32 xz = CTR_PackS16Pair(v->x + w->x, v->z + w->z);
	u32 xy = ((origin + xz) << 1) & 0xfff8ffff;
	int z = (a->pos.z + b->pos.z + v->y + w->y) * 2;
	int offset = blend - FP_ONE / 2;
	if (!offset)
	{
		return (struct RenderBucketPackedVertex){xy, (u32)z};
	}
	struct RenderBucketPackedVertex end = offset < 0 ? RenderVertex_Pack(a, v) : RenderVertex_Pack(b, w);
	int distance = offset < 0 ? -offset : offset;
	int x = RenderVertex_Interpolate((s16)xy, (s16)end.xy, distance);
	int y = RenderVertex_Interpolate((s16)(xy >> 16), (s16)(end.xy >> 16), distance);
	return (struct RenderBucketPackedVertex){CTR_PackS16Pair(x, y), (u32)RenderVertex_Interpolate(z, (s32)end.z, distance)};
}
