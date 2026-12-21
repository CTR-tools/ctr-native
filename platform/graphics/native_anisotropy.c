// Included by native_renderer.c. Cache decoded UV rectangles independently so
// mip generation and edge filtering cannot reach neighbouring atlas entries.
#include <platform/native_renderer.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/native_perf.h>
#include <emmintrin.h>
#include <string.h>
enum
{
	// Core 4.6 and ARB/EXT share these tokens. The GL loader targets 3.x.
	GL_TEXTURE_MAX_ANISOTROPY = 0x84fe,
	GL_MAX_TEXTURE_MAX_ANISOTROPY = 0x84ff,
	FILTER_MAX_LEVEL = 16,
	FILTER_WAYS = 8,
	FILTER_PAGE_SIZE = 256,
	FILTER_FIRST_UNIT = 2,
	FILTER_DECODED = -1,
	FILTER_BASE_ONLY = -2,
};

typedef struct NativeLevelTexture FilterRegion;

typedef struct
{
	FilterRegion region;
	enum NativeClutBlend blend;
	RECT16 source, palette;
	u64 used;
} FilterEntry;

typedef struct
{
	int size, capacity;
	GLuint texture;
	FilterEntry *entries;
} FilterAtlas;

// One pair of layers per cache entry. Keep the common small rectangles
// separate from full pages so they do not pay for 256x256 storage.
global_variable FilterAtlas s_atlases[] = {
	{16, 1024, 0, NULL},
	{32, 1024, 0, NULL},
	{64, 1024, 0, NULL},
	{128, 128, 0, NULL},
	{FILTER_PAGE_SIZE, 32, 0, NULL},
};
global_variable u64 s_filterClock, s_filterBatchStart;
#if defined(CTR_DIAGNOSTICS)
global_variable u32 s_filterUploads;
#endif
global_variable GLfloat s_filterLevel;
global_variable GLint s_filterLayers;

enum NativeFilterMode
{
	FILTER_NEAREST,
	FILTER_LINEAR,
	FILTER_ANISOTROPIC
};

global_variable enum NativeFilterMode s_filterMode;
global_variable int s_filterUnit;

internal enum NativeFilterMode NativeFilter_Mode(void)
{
	if (g_config.anisotropicFiltering && s_filterLevel > 1)
	{
		return FILTER_ANISOTROPIC;
	}
	return g_cfg_bilinearFiltering ? FILTER_LINEAR : FILTER_NEAREST;
}

internal void NativeFilter_Init(void)
{
	GLint major, minor;
	glGetIntegerv(GL_MAJOR_VERSION, &major);
	glGetIntegerv(GL_MINOR_VERSION, &minor);
	s_filterLevel = 1;
	if (major > 4 || (major == 4 && minor >= 6) || SDL_GL_ExtensionSupported("GL_ARB_texture_filter_anisotropic") ||
	    SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic"))
	{
		glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &s_filterLevel);
		s_filterLevel = SDL_min(s_filterLevel, FILTER_MAX_LEVEL);
	}
	s_filterMode = NativeFilter_Mode();
	glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &s_filterLayers);
	GLint units[SDL_arraysize(s_atlases)];
	for (size_t i = 0; i < SDL_arraysize(units); i++)
	{
		units[i] = FILTER_FIRST_UNIT + (int)i;
	}
	glUseProgram(s_gteShaderPsx.shader);
	glUniform1iv(glGetUniformLocation(s_gteShaderPsx.shader, "filtered[0]"), SDL_arraysize(units), units);
	glUseProgram(0);
}

internal void NativeFilter_EndBatch(void)
{
	if (s_filterUnit)
	{
		glActiveTexture(GL_TEXTURE0);
		s_filterUnit = 0;
	}
	s_filterBatchStart = s_filterClock;
}

internal void NativeFilter_Shutdown(void)
{
	NativeFilter_EndBatch();
#if defined(CTR_DIAGNOSTICS)
	if (s_filterClock)
	{
		NATIVE_RENDERER_LOG("Texture cache (AF %.1fx): %u uploads for %llu texture lookups\n",
		                    s_filterMode == FILTER_ANISOTROPIC ? (double)s_filterLevel : 1.0, s_filterUploads, (unsigned long long)s_filterClock);
	}
#endif
	for (size_t i = 0; i < SDL_arraysize(s_atlases); i++)
	{
		FilterAtlas *atlas = &s_atlases[i];
		glDeleteTextures(1, &atlas->texture);
		atlas->texture = 0;
		SDL_free(atlas->entries);
		atlas->entries = NULL;
	}
	s_filterClock = s_filterBatchStart = 0;
#if defined(CTR_DIAGNOSTICS)
	s_filterUploads = 0;
#endif
}

internal FilterRegion NativeFilter_Triangle(u16 page, u16 clut, s8 format, u8 x, u8 y, u8 x1, u8 y1, u8 x2, u8 y2)
{
	return (FilterRegion){page, format == TF_16_BIT ? 0 : clut, format,
	                      SDL_min(x, SDL_min(x1, x2)), SDL_min(y, SDL_min(y1, y2)),
	                      SDL_max(x, SDL_max(x1, x2)), SDL_max(y, SDL_max(y1, y2))};
}

internal FilterRegion NativeFilter_Region(const GrVertex *v)
{
	return NativeFilter_Triangle(v->page, v->clut, v->format, v->u, v->v, v[1].u, v[1].v, v[2].u, v[2].v);
}

internal FilterRegion NativeFilter_CommandRegion(const struct NativeLevelTriangle *t)
{
	// Each packed UV pair occupies one lane. Reduce both byte coordinates together.
	CTR_STATIC_ASSERT(offsetof(struct NativeLevelTriangle, uv) + sizeof(u64) <= sizeof(struct NativeLevelTriangle));
	const __m128i uv = _mm_loadl_epi64((const __m128i *)((const u8 *)t + offsetof(struct NativeLevelTriangle, uv)));
	const __m128i b = _mm_srli_si128(uv, 2);
	const __m128i c = _mm_srli_si128(uv, 4);
	const __m128i lo = _mm_min_epu8(_mm_min_epu8(uv, b), c);
	const __m128i hi = _mm_max_epu8(_mm_max_epu8(uv, b), c);
	const u32 bounds = _mm_cvtsi128_si32(_mm_unpacklo_epi16(lo, hi));
	const FilterRegion r = {t->page, t->format == TF_16_BIT ? 0 : t->clut, t->format,
	                        (u8)bounds, (u8)(bounds >> 8), (u8)(bounds >> 16), (u8)(bounds >> 24)};
	// Animated UVs move inside one reflection map. Share its mip chain and
	// keep each triangle's UVs relative to the same texture origin.
	const FilterRegion water = nativeLevelFaces.water;
	if (water.right && r.page == water.page && r.clut == water.clut && r.format == water.format &&
	    r.left >= water.left && r.top >= water.top && r.right <= water.right && r.bottom <= water.bottom)
	{
		return water;
	}
	return r;
}

internal bool NativeFilter_Same(FilterRegion a, FilterRegion b)
{
	return a.page == b.page && a.clut == b.clut && a.format == b.format &&
	       a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

internal bool NativeFilter_Overlaps(RECT16 a, RECT16 b)
{
	return b.w && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

internal void NativeFilter_Invalidate(RECT16 rect)
{
	if (!s_filterClock)
	{
		return;
	}
	for (size_t i = 0; i < SDL_arraysize(s_atlases); i++)
	{
		FilterAtlas *atlas = &s_atlases[i];
		for (int j = 0; atlas->entries && j < atlas->capacity; j++)
		{
			FilterEntry *entry = &atlas->entries[j];
			if (entry->used && (NativeFilter_Overlaps(rect, entry->source) || NativeFilter_Overlaps(rect, entry->palette)))
			{
				entry->used = 0;
			}
		}
	}
}

// GPU-authored pixels must use the live VRAM shader. Never stall for readback.
internal bool NativeFilter_Readable(RECT16 rect)
{
	if (rect.x + rect.w > VRAM_WIDTH || rect.y + rect.h > VRAM_HEIGHT)
	{
		return false;
	}
	for (int y = rect.y / NATIVE_VRAM_TILE_SIZE; y * NATIVE_VRAM_TILE_SIZE < rect.y + rect.h; y++)
	{
		for (int x = rect.x / NATIVE_VRAM_TILE_SIZE; x * NATIVE_VRAM_TILE_SIZE < rect.x + rect.w; x++)
		{
			int tile = y * NATIVE_VRAM_TILE_COLS + x;
			if (s_vram.gpuNewerTiles[tile / 32] & (1u << (tile % 32)))
			{
				return false;
			}
		}
	}
	return true;
}

internal bool NativeFilter_Allocate(FilterAtlas *atlas)
{
	atlas->capacity = SDL_min(atlas->capacity, s_filterLayers / 2 / FILTER_WAYS * FILTER_WAYS);
	if (!atlas->capacity)
	{
		return false;
	}
	atlas->entries = SDL_calloc(atlas->capacity, sizeof(FilterEntry));
	if (!atlas->entries)
	{
		return false;
	}
	glGenTextures(1, &atlas->texture);
	glBindTexture(GL_TEXTURE_2D_ARRAY, atlas->texture);
	const GLint filter = s_filterMode == FILTER_NEAREST ? GL_NEAREST : GL_LINEAR;
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, s_filterMode == FILTER_ANISOTROPIC ? GL_LINEAR_MIPMAP_LINEAR : filter);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, filter);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	if (s_filterMode == FILTER_ANISOTROPIC)
	{
		glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY, s_filterLevel);
	}
	int level = 0;
	for (int size = atlas->size; size; size /= 2)
	{
		glTexImage3D(GL_TEXTURE_2D_ARRAY, level++, GL_RGBA8, size, size, 2 * atlas->capacity, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
		if (s_filterMode != FILTER_ANISOTROPIC)
		{
			break;
		}
	}
	return true;
}

// Average two adjacent 2x2 RGBA blocks. Widen before summing so each
// channel rounds only once, exactly as (a + b + c + d + 2) / 4.
internal inline void NativeFilter_AveragePair(u8 dst[][4], __m128i top, __m128i bottom)
{
	const __m128i zero = _mm_setzero_si128();
	const __m128i left = _mm_add_epi16(_mm_unpacklo_epi8(top, zero), _mm_unpacklo_epi8(bottom, zero));
	const __m128i right = _mm_add_epi16(_mm_unpackhi_epi8(top, zero), _mm_unpackhi_epi8(bottom, zero));
	const __m128i sum = _mm_add_epi16(_mm_unpacklo_epi64(left, right), _mm_unpackhi_epi64(left, right));
	const __m128i average = _mm_srli_epi16(_mm_add_epi16(sum, _mm_set1_epi16(2)), 2);
	const __m128i packed = _mm_packus_epi16(average, zero);
	memcpy(dst, &packed, 8);
}

// GCC 12 on i386 drops the larger mip levels when it partially inlines
// this function around the final 2x2 case. Keep the two paths together.
SDL_FORCE_INLINE void NativeFilter_ReduceLevel(u8 pixels[][4], int size)
{
	if (size == 2)
	{
		// The last pair consists of one pixel from each layer.
		__m128i color, stp;
		memcpy(&color, pixels, sizeof(color));
		memcpy(&stp, pixels + 4, sizeof(stp));
		NativeFilter_AveragePair(pixels, _mm_unpacklo_epi64(color, stp), _mm_unpackhi_epi64(color, stp));
		return;
	}

	int dst = 0;
	for (int y = 0; y < 2 * size; y += 2)
	{
		for (int x = 0; x < size; x += 4, dst += 2)
		{
			const int src = y * size + x;
			__m128i top, bottom;
			memcpy(&top, pixels + src, sizeof(top));
			memcpy(&bottom, pixels + src + size, sizeof(bottom));
			NativeFilter_AveragePair(pixels + dst, top, bottom);
		}
	}
}

// Reduce both layers in place. Only update the changed pair of mip chains.
internal void NativeFilter_UploadLevels(u8 pixels[][4], int size, int layer)
{
	for (int level = 0; ; level++)
	{
		const u64 detailStart = NativePerf_DetailStart();
		glTexSubImage3D(GL_TEXTURE_2D_ARRAY, level, 0, 0, layer, size, size, 2, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		NativePerf_DetailEnd(NATIVE_DETAIL_GL_MIP, detailStart);
		if (size == 1 || s_filterMode != FILTER_ANISOTROPIC)
		{
			return;
		}
		NativeFilter_ReduceLevel(pixels, size);
		size /= 2;
	}
}

internal bool NativeFilter_Upload(FilterAtlas *atlas, int slot, FilterRegion r)
{
	FilterEntry *entry = &atlas->entries[slot];
	const int size = atlas->size;
	const int width = r.right - r.left + 1;
	const int height = r.bottom - r.top + 1;
	if (r.format > TF_16_BIT)
	{
		return false;
	}
	const int bits = 4 << r.format;
	const int wordShift = TF_16_BIT - r.format;
	const int pixelMask = (1 << wordShift) - 1;
	const int pageX = (r.page % 16) * 64;
	const int pageY = (r.page / 16) * FILTER_PAGE_SIZE;
	const RECT16 source = {pageX + (r.left >> wordShift), pageY + r.top, (r.right >> wordShift) - (r.left >> wordShift) + 1, height};
	const RECT16 palette = {(r.clut % 64) * 16, r.clut / 64, bits == 16 ? 0 : 1 << bits, 1};
	if (!NativeFilter_Readable(source) || (palette.w && !NativeFilter_Readable(palette)))
	{
		return false;
	}

	// Layer zero carries RGB and coverage. Layer one filters the PSX STP
	// bit over exactly the same footprint, including transparent black.
	static u8 pixels[2 * FILTER_PAGE_SIZE * FILTER_PAGE_SIZE][4];
	const u16 *colors = s_vram.cpuPixels + palette.y * VRAM_WIDTH + palette.x;
	bool opaque = false, blended = false;
	u8 (*stp)[4] = pixels + size * size;
	for (int v = 0; v < height; v++)
	{
		const u16 *row = s_vram.cpuPixels + (source.y + v) * VRAM_WIDTH + pageX;
		int index = v * size;
		for (int x = r.left; x <= r.right; x++, index++)
		{
			u16 c = row[x >> wordShift];
			if (palette.w)
			{
				c = colors[(c >> ((x & pixelMask) * bits)) & (palette.w - 1)];
			}
			opaque |= c != 0 && c < 0x8000;
			blended |= c >= 0x8000;
			memcpy(pixels[index], &rgLUT[c * 4], 3);
			pixels[index][3] = c ? 255 : 0;
			stp[index][0] = c & 0x8000 ? 255 : 0;
		}

		// Clamp both layers to the decoded edges before averaging the mip chain.
		const int last = index - 1;
		for (int u = width; u < size; u++, index++)
		{
			memcpy(pixels[index], pixels[last], sizeof(pixels[index]));
			stp[index][0] = stp[last][0];
		}
	}
	const int lastRow = (height - 1) * size;
	for (int v = height; v < size; v++)
	{
		memcpy(pixels + v * size, pixels + lastRow, size * sizeof(*pixels));
		memcpy(stp + v * size, stp + lastRow, size * sizeof(*stp));
	}

	NativeFilter_UploadLevels(pixels, size, slot * 2);
#if defined(CTR_DIAGNOSTICS)
	s_filterUploads++;
#endif
	entry->region = r;
	entry->blend = !blended ? NATIVE_CLUT_OPAQUE : opaque ? NATIVE_CLUT_MIXED : NATIVE_CLUT_BLENDED;
	entry->source = source;
	entry->palette = palette;
	return true;
}

internal void NativeFilter_Activate(int bank)
{
	const int unit = FILTER_FIRST_UNIT + bank;
	if (s_filterUnit != unit)
	{
		glActiveTexture(GL_TEXTURE0 + unit);
		s_filterUnit = unit;
	}
}

internal int NativeFilter_Lookup(int bank, FilterRegion r)
{
	FilterAtlas *atlas = &s_atlases[bank];
	if (!atlas->entries)
	{
		NativeFilter_Activate(bank);
		if (!NativeFilter_Allocate(atlas))
		{
			return -1;
		}
	}
	const u32 uv = r.left | (r.top << 8) | (r.right << 16) | ((u32)r.bottom << 24);
	const u32 hash = (uv ^ (r.clut << 6) ^ r.page ^ (r.format << 22)) * 2654435761u;
	const int start = ((hash >> 16) % (atlas->capacity / FILTER_WAYS)) * FILTER_WAYS;
	// A previous batch may have spilled into the next set. Prefer a primary
	// victim on misses, but check both sets for hits before uploading.
	const int probes = atlas->capacity > FILTER_WAYS ? 2 : 1;
	int victim = -1;
	for (int probe = 0; probe < probes; probe++)
	{
		const int first = probe ? (start + FILTER_WAYS) % atlas->capacity : start;
		int oldest = first;
		for (int i = first; i < first + FILTER_WAYS; i++)
		{
			FilterEntry *entry = &atlas->entries[i];
			if (entry->used && NativeFilter_Same(entry->region, r))
			{
				entry->used = ++s_filterClock;
				return i;
			}
			if (entry->used < atlas->entries[oldest].used)
			{
				oldest = i;
			}
		}
		if (victim < 0 && atlas->entries[oldest].used <= s_filterBatchStart)
		{
			victim = oldest;
		}
	}
	if (victim < 0)
	{
		return -1;
	}
	NativeFilter_Activate(bank);
	if (!NativeFilter_Upload(atlas, victim, r))
	{
		return -1;
	}
	atlas->entries[victim].used = ++s_filterClock;
	return victim;
}

internal enum NativeClutBlend NativeFilter_Prepare(GrVertex *vertices, struct NativeLevelTriangle *commands, int count, bool baseOnly)
{
	const enum NativeFilterMode mode = NativeFilter_Mode();
	if (g_dbg_texturelessMode || (mode != FILTER_ANISOTROPIC && g_config.renderer != RENDERER_NATIVE))
	{
		return NATIVE_CLUT_MIXED;
	}
	enum NativeClutBlend blend = NATIVE_CLUT_MIXED;
	const int stride = commands ? 1 : 3;
	if (count < stride)
	{
		return blend;
	}
	// A sampler change also changes which mip levels exist. Retire the
	// previous arrays before mapping the first triangle of the new batch.
	if (s_filterMode != mode)
	{
		NativeFilter_Shutdown();
		s_filterMode = mode;
	}
	// Adjacent triangles often cover the same UV rectangle. Resolve the
	// layer once per run, before remapping any of its texture coordinates.
	FilterRegion next = commands ? NativeFilter_CommandRegion(commands) : NativeFilter_Region(vertices);
	int end;
	for (int i = 0; i + stride <= count; i = end)
	{
		const FilterRegion r = next;
		for (end = i + stride; end + stride <= count; end += stride)
		{
			next = commands ? NativeFilter_CommandRegion(commands + end) : NativeFilter_Region(vertices + end);
			if (!NativeFilter_Same(r, next))
			{
				break;
			}
		}
		if (r.format == NATIVE_SOLID_FORMAT)
		{
			continue;
		}
		const int extent = SDL_max(r.right - r.left, r.bottom - r.top) + 1;
		int bank = 0;
		while (extent > s_atlases[bank].size)
		{
			bank++;
		}
		const int slot = NativeFilter_Lookup(bank, r);
		if (slot < 0)
		{
			blend = NATIVE_CLUT_MIXED;
			continue;
		}
		// Filtered samples cannot cross the decoded rectangle. Only omit a
		// pass when every triangle in this split proves it empty.
		const enum NativeClutBlend current = s_atlases[bank].entries[slot].blend;
		if (i == 0)
		{
			blend = current;
		}
		else if (current != blend)
		{
			blend = NATIVE_CLUT_MIXED;
		}
		// Once decoded, page/CLUT carry the layer and array instead. No
		// extra vertex attributes or draw calls for mixed texture formats.
		for (int j = i; j < end; j++)
		{
			if (commands)
			{
				struct NativeLevelTriangle *t = &commands[j];
				t->format = FILTER_DECODED;
				t->page = (u16)(slot * 2);
				t->clut = (u16)bank;
				for (int k = 0; k < 3; k++)
				{
					t->uv[k] -= r.left + (r.top << 8);
				}
				continue;
			}
			vertices[j].format = baseOnly ? FILTER_BASE_ONLY : FILTER_DECODED;
			vertices[j].page = (u16)(slot * 2);
			vertices[j].clut = (u16)bank;
			vertices[j].u -= r.left;
			vertices[j].v -= r.top;
		}
	}
	return blend;
}

enum NativeClutBlend NativeRenderer_PrepareTextures(GrVertex *vertices, int count, bool baseOnly)
{
	return NativeFilter_Prepare(vertices, NULL, count, baseOnly);
}

enum NativeClutBlend NativeRenderer_PrepareLevelAnisotropy(struct NativeLevelTriangle *commands, int count)
{
	return NativeFilter_Prepare(NULL, commands, count, false);
}
