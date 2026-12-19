#pragma once

#include "../CameraView.h"
#include <platform/graphics/native_effects.h>
#include <platform/native_projection.h>

static inline struct NativeEffectPoint ProjectedEffects_Point(int slot, u32 packed)
{
	const NativeProjectionVertex v = NativeProjection_Read(slot);
	return v.value == packed ? (struct NativeEffectPoint){v.x, v.y} : (struct NativeEffectPoint){(s16)packed, (s16)(packed >> 16)};
}

static inline void ProjectedEffects_Line(struct NativeEffectLine *line, u32 first, u32 second, u32 mode, u32 a, u32 b)
{
	*line = (struct NativeEffectLine){
	    .rgb = {(u8)first, (u8)(first >> 8), (u8)(first >> 16)},
	    .code = NATIVE_EFFECT_LINE | ((first >> 24) & NATIVE_EFFECT_BLEND),
	    .endColor = second, .drawMode = mode,
	    .points = {ProjectedEffects_Point(0, a), ProjectedEffects_Point(1, b)},
	};
}

static inline void ProjectedEffects_Rain(u32 **cursor, u32 *ot, u32 first, u32 second, u32 a, u32 b)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeEffectLine *line = (void *)*cursor;
		ProjectedEffects_Line(line, first, second, 0, a, b);
		CtrGpu_LinkPacket24(ot, &line->link, line, NATIVE_EFFECT_LINE_WORDS << 24);
		*cursor = (u32 *)(line + 1);
		return;
	}
	LINE_G2 *line = (void *)*cursor;
	CtrGpu_WriteColorCode(&line->r0, first);
	CtrGpu_WritePackedXY(&line->x0, a);
	CtrGpu_WriteColorCode(&line->r1, second);
	CtrGpu_WritePackedXY(&line->x1, b);
	CtrGpu_LinkPacket24(ot, &line->tag, line, 0x04000000);
	*cursor = (u32 *)(line + 1);
}

static inline bool ProjectedEffects_HasRoom(const u32 *cursor, const void *end, size_t bytes)
{
	return (uintptr_t)cursor <= (uintptr_t)end && bytes <= (uintptr_t)end - (uintptr_t)cursor;
}

// The last rotation register write invalidates the bank. Bind the precise
// camera only after all five words are in place.
static inline void ProjectedEffects_LoadRotation(const struct PushBuffer *pb)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		const struct CameraProjection *camera = CameraView_Projection(pb);
		if (camera)
		{
			NativeProjection_LoadBank(0, camera->rotation, NULL);
		}
	}
}
