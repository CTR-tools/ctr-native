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
		CtrGpu_SubmitPacket(ot, line, NATIVE_EFFECT_LINE_WORDS << 24);
		*cursor = (u32 *)(line + 1);
		return;
	}
	LINE_G2 *line = (void *)*cursor;
	CtrGpu_WriteColorCode(&line->r0, first);
	CtrGpu_WritePackedXY(&line->x0, a);
	CtrGpu_WriteColorCode(&line->r1, second);
	CtrGpu_WritePackedXY(&line->x1, b);
	CtrGpu_SubmitPacket(ot, line, 0x04000000);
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

static inline void *ProjectedEffects_Sky(void *cursor, const void *end, u32 *ot, const u32 *xy, const u32 *colors, unsigned flags, bool projected)
{
	struct NativeSkyFace *face = cursor;
	const bool quad = flags & NATIVE_SKY_QUAD;
	const unsigned words = quad ? NATIVE_SKY_QUAD_WORDS : NATIVE_SKY_TRI_WORDS;
	if (!ProjectedEffects_HasRoom(cursor, end, (words + 1) * sizeof(u32)))
	{
		return cursor;
	}
	memcpy(face->rgb, colors, sizeof(face->rgb));
	face->code = NATIVE_SKY_FACE | flags;
	for (unsigned i = 0; i < (quad ? 4u : 3u); i++)
	{
		face->points[i] = projected ? ProjectedEffects_Point(i, xy[i]) :
		                  (struct NativeEffectPoint){(s16)xy[i], (s16)(xy[i] >> 16)};
		if (i)
		{
			face->colors[i - 1] = colors[flags & NATIVE_SKY_GRADIENT ? i : 0];
		}
	}
	CtrGpu_SubmitPacket(ot, face, words << 24);
	return (u32 *)cursor + words + 1;
}

// Spider webs and cutscene trails share the same additive line and depth fade.
struct ProjectedLegacyLine
{
	u32 tag, drawMode, pad, colorAndCode, xy0, xy1;
};

static inline size_t ProjectedEffects_LineBytes(void)
{
	return g_config.renderer == RENDERER_NATIVE ? sizeof(struct NativeEffectLine) : sizeof(struct ProjectedLegacyLine);
}

static inline void *ProjectedEffects_FadeLine(void *cursor, u32 *base, s32 depth)
{
	enum { FADE_START = 0xa00, FADE_END = 0x1200, MAX_COLOR = 0x3f, DEPTH_SHIFT = 6 };
	if (depth < 1 || depth >= FADE_END)
	{
		return cursor;
	}
	const u32 mode = 0xe1000a20u;
	const u32 intensity = depth <= FADE_START ? MAX_COLOR : (FADE_END - depth) * MAX_COLOR / (FADE_END - FADE_START);
	const u32 color = 0x42000000u | intensity * 0x010101u;
	u32 *ot = base + (depth >> DEPTH_SHIFT);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeEffectLine *line = cursor;
		ProjectedEffects_Line(line, color, color, mode, MFC2(12), MFC2(13));
		CtrGpu_SubmitPacket(ot, line, NATIVE_EFFECT_LINE_WORDS << 24);
		return line + 1;
	}
	struct ProjectedLegacyLine *line = cursor;
	*line = (struct ProjectedLegacyLine){.drawMode = mode, .colorAndCode = color, .xy0 = MFC2(12), .xy1 = MFC2(13)};
	CtrGpu_SubmitPacket(ot, line, 0x05000000);
	return line + 1;
}

static inline void ProjectedEffects_Mode(u32 **cursor, u32 *ot, u32 mode)
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		struct NativeEffectMode *state = (void *)*cursor;
		*state = (struct NativeEffectMode){.page = mode & 0x1ff, .dither = (mode >> 9) & 1, .code = NATIVE_EFFECT_MODE};
		CtrGpu_SubmitPacket(ot, state, NATIVE_EFFECT_MODE_WORDS << 24);
		*cursor = (u32 *)(state + 1);
		return;
	}
	struct CtrGpuDrawModePacket *packet = (void *)*cursor;
	packet->drawMode = mode;
	packet->terminator = 0;
	CtrGpu_SubmitPacket(ot, packet, 0x02000000);
	*cursor = (u32 *)(packet + 1);
}
