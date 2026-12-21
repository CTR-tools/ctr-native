#pragma once

#include <common.h>
#include <platform/graphics/native_projected_quad.h>

static inline size_t ProjectedQuad_Size(void)
{
	return g_config.renderer == RENDERER_NATIVE ? sizeof(struct NativeProjectedQuad) : sizeof(POLY_FT4);
}

static inline u32 ProjectedQuad_Tag(void)
{
	return g_config.renderer == RENDERER_NATIVE ? NativeCommand_Header(NATIVE_QUAD_WORDS) : (sizeof(POLY_FT4) / sizeof(u32) - 1) << 24;
}

static inline struct NativeQuadPoint ProjectedQuad_Point(int slot, u32 xy)
{
	const NativeProjectionVertex v = NativeProjection_Read(slot);
	return v.value == xy ? (struct NativeQuadPoint){v.x, v.y, v.w}
	                     : (struct NativeQuadPoint){(s16)xy, (s16)(xy >> 16), 0};
}

// Capture the projection before the next GTE instruction advances the FIFO.
static inline void ProjectedQuad_Capture(void *packed, struct NativeQuadPoint *point, int slot)
{
	if (g_config.renderer != RENDERER_NATIVE)
	{
		CTR_GteStoreSXYReg(packed, 12 + slot);
		return;
	}
	const u32 xy = MFC2(12 + slot);
	CTR_GteStoreU32(packed, xy);
	*point = ProjectedQuad_Point(slot, xy);
}

static inline void ProjectedQuad_WriteNative(POLY_FT4 *quad, const struct NativeQuadPoint *precise, const u8 order[4])
{
	struct NativeProjectedQuad cmd = {
	    .rgb = {quad->r0, quad->g0, quad->b0},
	    .code = NATIVE_PROJECTED_QUAD | (quad->code & (NATIVE_QUAD_RAW | NATIVE_QUAD_BLEND)),
	    .page = quad->tpage, .clut = quad->clut,
	    .uv = {{quad->u0, quad->v0}, {quad->u1, quad->v1}, {quad->u3, quad->v3}, {quad->u2, quad->v2}},
	    .points = {precise[order[0]], precise[order[1]], precise[order[3]], precise[order[2]]},
	};
	memcpy(quad, &cmd, sizeof(cmd));
}

// Distinct corners can project to the same packed XY at different depths.
// Keep the original GTE store address through the winding permutation.
static inline void ProjectedQuad_Write(POLY_FT4 *quad, const void *positions, const struct NativeQuadPoint *precise, const u8 order[4])
{
	if (g_config.renderer == RENDERER_NATIVE)
	{
		ProjectedQuad_WriteNative(quad, precise, order);
		return;
	}

	VERTTYPE *corners[] = {&quad->x0, &quad->x1, &quad->x2, &quad->x3};
	for (unsigned i = 0; i < len(corners); i++)
	{
		const u8 *src = (const u8 *)positions + order[i] * sizeof(u32);
		const u32 xy = CTR_ReadU32LE(src);
		if (NATIVE_PGXP_ACTIVE())
		{
			CtrGpu_CopyPackedXY(corners[i], src, xy);
		}
		else
		{
			CtrGpu_StorePackedXY(corners[i], xy);
		}
	}
}
