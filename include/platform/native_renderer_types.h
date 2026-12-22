/*
 * Derived from REDRIVER2/PsyCross MIT source:
 * externals/PsyCross/include/PsyX/PsyX_render.h
 * See THIRD_PARTY_NOTICES.md for copyright and license details.
 */

#ifndef NATIVE_RENDERER_TYPES_H
#define NATIVE_RENDERER_TYPES_H

#include <macros.h>
#include <psx/libgte.h>
#include <psx/libgpu.h>

#define LUT_WIDTH              (256)
#define LUT_HEIGHT             (256)

#define VRAM_WIDTH             (1024)
// The PS1 VRAM is 1024x512. Rows below VRAM_EXTENSION_Y are an extension the retail
// game never addresses; `native_vram_extension.h` places textures there, selected by
// TPAGE_EXTENSION_BIT in a texture page.
#define VRAM_EXTENSION_Y       (512)
#define VRAM_HEIGHT            (1024)
#define TPAGE_EXTENSION_BIT    (0x800)


// Max detail subdivides all level geometry, and one 1P frame can pass 64K
// vertices; split screen multiplies that. Exceeding this truncates the frame's
// vertex list (see NativeRenderer_UpdateVertexBuffer), which drops geometry
// rather than misplacing it.
#define MAX_VERTEX_BUFFER_SIZE (1u << 19)

enum NativeGeometry
{
	NATIVE_GEOMETRY_FLAT,
	NATIVE_GEOMETRY_MODEL,
	NATIVE_GEOMETRY_LEVEL
};

typedef struct
{
	// Sub-pixel when PGXP recovered the GTE vertex, otherwise retail integers.
	float x, y;
	// Perspective divisor for PGXP polygons; 0 keeps retail affine mapping.
	float w;
	// Texture page and CLUT are per-polygon constants. Moving them out of the
	// position attribute keeps them out of the interpolated varyings, so scaling
	// clip w cannot perturb the texture lookup.
	u16 page, clut;

	u8 u, v, bright, dither;
	u8 r, g, b, a;

	// format: the texture's TexFormat, chosen per vertex so one split can mix them.
	s8 tcx, tcy, format, _p1;
	s16 levelOffset[2];
} GrVertex;

CTR_STATIC_ASSERT(sizeof(GrVertex) == 32);

// Three pairs of 32-bit words per triangle, in shader fetch order.
struct NativeLevelTriangle
{
	u32 base;
	u8 corners[3];
	s8 format;
	u16 page, clut;
	s16 offsetX, offsetY;
	u16 uv[3];
	u8 dither, source; // bit 0 selects generated points, bits 1-2 select the view, bits 3-5 hold depth bias, bit 6 pushes back
};
CTR_STATIC_ASSERT(sizeof(struct NativeLevelTriangle) == 24);

typedef enum
{
	a_position,
	a_texcoord,
	a_color,
	a_extra,
	a_page_clut,
	a_levelOffset,
} ShaderAttrib;

typedef enum
{
	BM_NONE,
	BM_AVERAGE,
	BM_ADD,
	BM_SUBTRACT,
	BM_ADD_QUATER_SOURCE,
	BM_AVERAGE_STP
} BlendMode;

// Shift formats (including decoded -1 and base-only -2) into a separate range for mixed STP draws.
#define NATIVE_STP_FORMAT_OFFSET 8
// Vertex-only format for opaque model faces sharing the PSX shader with indexed textures.
#define NATIVE_SOLID_FORMAT 4

// Values shared with discardForSemiTransPass in the PSX fragment shader.
enum NativeStpPass
{
	NATIVE_STP_ALL,
	NATIVE_STP_OPAQUE,
	NATIVE_STP_BLENDED,
	NATIVE_STP_COMBINED,
	NATIVE_STP_LEVEL_OPAQUE,
	NATIVE_STP_LEVEL_BLENDED
};

typedef enum
{
	TF_4_BIT,
	TF_8_BIT,
	TF_16_BIT,

	TF_32_BIT_RGBA
} TexFormat;

typedef u32 TextureID;
typedef u32 ShaderID;

static inline TexFormat GetTPageFormat(int tpage)
{
	const int mode = (tpage >> 7) & 0x3;

	// NOTE(aalhendi): ctr-native local divergence from upstream PsyCross. PS1
	// mode 3 is reserved; TF_32_BIT_RGBA is only for explicit native override
	// textures, not raw retail TPAGE mode bits.
	return mode == 3 ? TF_16_BIT : (TexFormat)mode;
}

static inline short GetTPageBase(int tpage)
{
	const u16 page = (u16)tpage;

	// NOTE(aalhendi): ctr-native local divergence for CTR retail emitters. The
	// shader wants xPage + yPage * 16, not raw draw-mode bits.
	return (s16)((page & 0xf) | ((page & 0x10) ? 0x10 : 0) | ((page & TPAGE_EXTENSION_BIT) ? 0x20 : 0));
}

#endif
