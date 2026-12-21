#include <shared/ctr_test.h>
#include <SDL3/SDL.h>
#include <common.h>
#include <platform/native_renderer_types.h>
#include <platform/config/native_config.h>
#include <platform/native_glad.h>

// Exercise the renderer's private cache with a tiny GL recording stub.
enum { NATIVE_VRAM_TILE_SIZE = 8, NATIVE_VRAM_TILE_COLS = VRAM_WIDTH / NATIVE_VRAM_TILE_SIZE };
static struct
{
	u16 cpuPixels[VRAM_WIDTH * VRAM_HEIGHT];
	u32 gpuNewerTiles[NATIVE_VRAM_TILE_COLS * (VRAM_HEIGHT / NATIVE_VRAM_TILE_SIZE) / 32];
} s_vram;
static u8 rgLUT[LUT_WIDTH * LUT_HEIGHT * 4];
static u8 base[8][4], mip[2][4];
static GLfloat requested;
static int uploads, mipUploads;
static GLint minFilter, magFilter;
static int g_cfg_bilinearFiltering;
static bool checkEdges;
NativeConfig g_config;
static int g_dbg_texturelessMode;

#undef glGetIntegerv
#undef glGetFloatv
#undef glGenTextures
#undef glBindTexture
#undef glTexParameteri
#undef glTexParameterf
#undef glTexImage3D
#undef glDeleteTextures
#undef glActiveTexture
#undef glTexSubImage3D
#undef glUseProgram
#undef glUniform1iv
#define glUseProgram(...) ((void)0)
#define glUniform1iv(...) ((void)0)
#define glGetIntegerv(key, dst) (*(dst) = (key) == GL_MAX_ARRAY_TEXTURE_LAYERS ? 256 : 6)
#define glGetFloatv(key, dst) (*(dst) = 32)
#define glGenTextures(n, dst) (*(dst) = 1)
#define glBindTexture(...) ((void)0)
#define glTexParameteri(target, key, value) RecordFilter(key, value)
static void RecordFilter(GLenum key, GLint value)
{
	if (key == GL_TEXTURE_MIN_FILTER)
	{
		minFilter = value;
	}
	if (key == GL_TEXTURE_MAG_FILTER)
	{
		magFilter = value;
	}
}
#define glTexParameterf(target, key, value) (requested = (value))
#define glTexImage3D(target, level, ...) ((void)(level))
#define glTexSubImage3D(target, level, x, y, z, w, h, depth, type, size, data) ((void)(z), RecordLevel(level, w, data))
#define glDeleteTextures(...) ((void)0)
static GLenum activeTexture;
static int activations;
#define glActiveTexture(unit) (activations++, activeTexture = (unit))
#define NATIVE_RENDERER_LOG(...) ((void)0)

static void RecordLevel(int level, int w, const u8 data[][4])
{
	if (level > 0)
	{
		mipUploads++;
	}
	if (checkEdges)
	{
		// Top-left RGB, coverage and STP after clamping a 2x2 source to 16x16.
		static const u8 expected[][4] = {
		    {248, 0, 255, 0}, {62, 62, 191, 64}, {16, 140, 207, 144}, {4, 190, 227, 196}, {1, 218, 240, 225},
		};
		const u8 sample[] = {data[0][0], data[0][2], data[0][3], data[w * w][0]};
		CTR_TEST_CHECK(!memcmp(sample, expected[level], sizeof(sample)), "clamped color, coverage and STP survive each mip level");
	}
	if (!level)
	{
		uploads++;
		memcpy(base, data, sizeof(base) / 2);
		memcpy(base + 4, data + w * w, sizeof(base) / 2);
	}
	else if (level == 2)
	{
		memcpy(mip, data, 4);
		memcpy(mip + 1, data + w * w, 4);
	}
}

#include <platform/graphics/native_anisotropy.c>

static void TestMipChain(void)
{
	static u8 actual[2 * FILTER_PAGE_SIZE * FILTER_PAGE_SIZE][4];
	static u8 expected[2 * FILTER_PAGE_SIZE * FILTER_PAGE_SIZE][4];
	u32 seed = 1;
	for (size_t i = 0; i < sizeof(actual); i++)
	{
		seed = seed * 1664525u + 1013904223u;
		((u8 *)actual)[i] = (u8)(seed >> 24);
	}
	memcpy(expected, actual, sizeof(actual));
	for (int size = FILTER_PAGE_SIZE; size > 1; size /= 2)
	{
		NativeFilter_ReduceLevel(actual, size);
		int dst = 0;
		for (int y = 0; y < 2 * size; y += 2)
		{
			for (int x = 0; x < size; x += 2, dst++)
			{
				const int src = y * size + x;
				for (int c = 0; c < 4; c++)
				{
					const int sum = expected[src][c] + expected[src + 1][c] +
					                expected[src + size][c] + expected[src + size + 1][c];
					expected[dst][c] = (u8)((sum + 2) / 4);
				}
			}
		}
		CTR_TEST_CHECK(!memcmp(actual, expected, dst * sizeof(*actual)), "both mip layers match the scalar average at every pixel");
	}
}

static void TestClampedEdges(void)
{
	// Cross a 4-bit word boundary. The adjacent nibbles must never enter the padding.
	const FilterRegion region = {.format = TF_4_BIT, .clut = 1, .left = 3, .right = 4, .top = 2, .bottom = 3};
	s_vram.cpuPixels[2 * VRAM_WIDTH] = 0x1333;
	s_vram.cpuPixels[2 * VRAM_WIDTH + 1] = 0x3330;
	s_vram.cpuPixels[3 * VRAM_WIDTH] = 0x2111;
	s_vram.cpuPixels[3 * VRAM_WIDTH + 1] = 0x1113;
	s_vram.cpuPixels[16] = 0;
	s_vram.cpuPixels[17] = 1;
	s_vram.cpuPixels[18] = 2;
	s_vram.cpuPixels[19] = 0x8003;
	rgLUT[4] = 248;
	rgLUT[0x8003 * 4 + 2] = 248;
	checkEdges = true;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, region) >= 0, "upload a small unaligned palette region");
	checkEdges = false;
}

int main(void)
{
	TestMipChain();
	g_config.anisotropicFiltering = true;
	NativeFilter_Init();
	GrVertex triangle[3] = {{.page = 0, .clut = 1}, {.u = 3}, {.u = 1}};
	FilterRegion r = NativeFilter_Region(triangle);
	for (int i = 0; i < 256; i++)
	{
		const struct NativeLevelTriangle t = {
			.page = 32, .clut = 257, .format = i % 3, .dither = 1, .source = 3,
			.uv = {i | ((255 - i) << 8), 0x7f80, (255 - i) | (i << 8)},
		};
		const FilterRegion expected = NativeFilter_Triangle(t.page, t.clut, t.format, i, 255 - i, 128, 127, 255 - i, i);
		CTR_TEST_CHECK(NativeFilter_Same(NativeFilter_CommandRegion(&t), expected), "packed UV bounds match scalar bounds");
	}
	s_vram.cpuPixels[0] = 0x3210;
	s_vram.cpuPixels[17] = 1;
	s_vram.cpuPixels[18] = 0x8000;
	s_vram.cpuPixels[19] = 0x8001;
	rgLUT[4] = 248;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && requested == 16, "hardware filtering respects the 16x cap");
	CTR_TEST_CHECK(!base[0][3] && base[1][0] == 248 && base[2][3] && base[6][0], "4-bit nibbles preserve transparent and STP black");
	CTR_TEST_CHECK(mip[0][3] == 192 && mip[1][0] == 128, "mips average coverage and STP independently");
	NativeFilter_Invalidate((RECT16){32, 0, 1, 1});
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && uploads == 1, "an unrelated write preserves a cache hit");
	NativeFilter_Invalidate((RECT16){17, 0, 1, 1});
	s_vram.cpuPixels[17] = 0;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && uploads == 2 && !base[1][3], "palette edits refresh decoded colors");
	NativeFilter_Invalidate((RECT16){0, 0, 1, 1});
	s_vram.gpuNewerTiles[0] = 1;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) < 0, "a GPU write invalidates the region and forces live sampling");
	s_vram.gpuNewerTiles[0] = 1u << (16 / NATIVE_VRAM_TILE_SIZE);
	CTR_TEST_CHECK(!NativeFilter_Readable((RECT16){0, 0, 256, 1}), "a single GPU tile excludes the full 8-bit palette");
	CTR_TEST_CHECK(NativeFilter_Readable((RECT16){0, 0, 16, 1}), "a neighboring 4-bit palette remains readable");
	s_vram.gpuNewerTiles[0] = 0;
	r.format = TF_8_BIT;
	r.left = 1;
	s_vram.cpuPixels[0] = 0x0300;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && base[0][3] && base[4][0], "an odd 8-bit origin starts with the high byte");
	r.format = TF_16_BIT;
	r.page = 32;
	s_vram.cpuPixels[VRAM_EXTENSION_Y * VRAM_WIDTH + 1] = 1;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && base[0][0] == 248, "direct colors can use the extended VRAM page");
	NativeFilter_Shutdown();
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0 && uploads == 5, "shutdown retires cached textures");
	s_filterLevel = 1;
	CTR_TEST_CHECK(NativeRenderer_PrepareTextures(triangle, 3, false) == NATIVE_CLUT_MIXED, "packed VRAM retains both passes");
	CTR_TEST_CHECK(triangle[0].format == TF_4_BIT && triangle[0].clut == 1, "unsupported hardware keeps packed VRAM coordinates");
	NativeFilter_Init();
	CTR_TEST_CHECK(NativeRenderer_PrepareTextures(triangle, 3, false) == NATIVE_CLUT_BLENDED, "transparent black does not require the opaque pass");
	CTR_TEST_CHECK(triangle[0].format == FILTER_DECODED && triangle[2].page == triangle[0].page,
	               "prepared triangles carry a single decoded layer");
	NativeFilter_EndBatch();
	GrVertex shared[9] = {
	    {.clut = 1, .u = 1}, {.u = 3}, {.u = 2},
	    {.clut = 1, .u = 3}, {.u = 2}, {.u = 1},
	    {.clut = 1, .u = 1}, {.u = 4}, {.u = 2},
	};
	const u64 before = s_filterClock;
	NativeRenderer_PrepareTextures(shared, 9, false);
	CTR_TEST_CHECK(s_filterClock == before + 2, "shared rectangle uses one lookup, changed bounds start another");
	GrVertex mixed[9] = {
	    {.clut = 1, .u = 1}, {.u = 3}, {.u = 2},
	    {.format = NATIVE_SOLID_FORMAT}, {.format = NATIVE_SOLID_FORMAT}, {.format = NATIVE_SOLID_FORMAT},
	    {.clut = 1, .u = 1}, {.u = 4}, {.u = 2},
	};
	NativeRenderer_PrepareTextures(mixed, 9, false);
	CTR_TEST_CHECK(s_filterClock == before + 4 && mixed[0].format == FILTER_DECODED &&
	               mixed[3].format == NATIVE_SOLID_FORMAT && mixed[8].format == FILTER_DECODED,
	               "solid faces skip atlas lookups and retain their format between decoded runs");
	CTR_TEST_CHECK(shared[0].page == shared[5].page && shared[3].u == 2 && shared[5].u == 0 &&
	               shared[8].format == FILTER_DECODED, "all corners retain their own UVs across runs");
	NativeFilter_EndBatch();
	struct NativeLevelTriangle compact[] = {
	    {.clut = 1, .uv = {1, 3, 2}}, {.clut = 1, .uv = {3, 2, 1}}, {.clut = 1, .uv = {1, 4, 2}},
	};
	NativeRenderer_PrepareLevelAnisotropy(compact, 3);
	for (int i = 0; i < 9; i++)
	{
		const struct NativeLevelTriangle *t = &compact[i / 3];
		CTR_TEST_CHECK(t->format == shared[i].format && t->page == shared[i].page && t->clut == shared[i].clut &&
		               t->uv[i % 3] == shared[i].u + (shared[i].v << 8), "compact UVs match expanded triangles");
	}
	NativeFilter_EndBatch();
	const GrVertex pair[6] = {{.clut = 1}, {.u = 3}, {.u = 1}, {.clut = 1, .u = 4}, {.u = 7}, {.u = 5}};
	GrVertex batch[6];
	s_vram.cpuPixels[1] = 0x1111;
	s_vram.cpuPixels[17] = 1;
	NativeFilter_Invalidate((RECT16){17, 0, 1, 1});
	memcpy(batch, pair, sizeof(batch));
	CTR_TEST_CHECK(NativeRenderer_PrepareTextures(batch, 6, false) == NATIVE_CLUT_MIXED, "different triangle classes retain both passes");
	NativeFilter_EndBatch();
	s_vram.cpuPixels[19] = 1;
	NativeFilter_Invalidate((RECT16){19, 0, 1, 1});
	memcpy(batch, pair, sizeof(batch));
	CTR_TEST_CHECK(NativeRenderer_PrepareTextures(batch, 6, false) == NATIVE_CLUT_OPAQUE, "palette edits refresh cached pass eligibility");
	NativeFilter_EndBatch();
	s_vram.cpuPixels[0] = 0x3210;
	NativeFilter_Invalidate((RECT16){0, 0, 1, 1});
	memcpy(batch, pair, sizeof(batch));
	CTR_TEST_CHECK(NativeRenderer_PrepareTextures(batch, 3, false) == NATIVE_CLUT_MIXED, "one rectangle containing both classes needs both passes");
	NativeFilter_EndBatch();
	NativeFilter_Shutdown();
	// Fill both sets without retiring any layer. The second set absorbs collisions.
	s_filterLayers = 4 * FILTER_WAYS;
	// Changing only the bottom leaves the primary set unchanged for two sets.
	r.top = 0;
	int spill = -1;
	activations = 0;
	for (int i = 0; i < 2 * FILTER_WAYS; i++)
	{
		r.bottom = (u8)i;
		spill = NativeFilter_Lookup(0, r);
		CTR_TEST_CHECK(spill >= 0 && NativeFilter_Lookup(0, r) == spill, "all available layers remain addressable");
	}
	CTR_TEST_CHECK_EQ(activations, 1, "allocating and filling the same bank activates it once");
	FilterRegion extra = r;
	extra.top = extra.bottom = 2 * FILTER_WAYS;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, extra) < 0, "secondary set cannot evict pending triangles");
	NativeFilter_EndBatch();
	const int beforeSpillHit = uploads;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) == spill && uploads == beforeSpillHit, "a spill survives a change in batch order");
	NativeFilter_Shutdown();
	// Force every region into one set and exhaust all available layers.
	s_filterLayers = 2 * FILTER_WAYS;
	for (int i = 0; i < FILTER_WAYS; i++)
	{
		r.top = r.bottom = (u8)i;
		CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0, "an unused layer can be prepared");
	}
	r.top = r.bottom = FILTER_WAYS;
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) < 0, "a full set cannot evict a pending triangle");
	NativeFilter_EndBatch();
	CTR_TEST_CHECK(NativeFilter_Lookup(0, r) >= 0, "the next batch can reuse the oldest layer");
	NativeFilter_Shutdown();
	TestClampedEdges();
	NativeFilter_Shutdown();

	CTR_TEST_SECTION("Native resident textures without anisotropy");
	g_config.renderer = RENDERER_NATIVE;
	g_config.anisotropicFiltering = false;
	requested = 0;
	uploads = mipUploads = 0;
	struct NativeLevelTriangle source = {.clut = 1, .uv = {1, 3, 2}};
	struct NativeLevelTriangle draw = source;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	CTR_TEST_CHECK(draw.format == FILTER_DECODED && draw.uv[0] == 0 && draw.uv[1] == 2, "resident base layer uses local UVs");
	CTR_TEST_CHECK(minFilter == GL_NEAREST && magFilter == GL_NEAREST && !requested && !mipUploads, "nearest needs only level zero");
	NativeFilter_EndBatch();
	draw = source;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	CTR_TEST_CHECK(uploads == 1 && draw.format == FILTER_DECODED, "the next batch reuses the resident layer");
	NativeFilter_EndBatch();
	g_cfg_bilinearFiltering = 1;
	draw = source;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	CTR_TEST_CHECK(uploads == 2 && minFilter == GL_LINEAR && magFilter == GL_LINEAR && !mipUploads, "bilinear replaces nearest without mipmaps");
	NativeFilter_EndBatch();
	g_config.anisotropicFiltering = true;
	draw = source;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	CTR_TEST_CHECK(uploads == 3 && minFilter == GL_LINEAR_MIPMAP_LINEAR && mipUploads == 4, "enabling AF creates the complete chain");
	NativeFilter_EndBatch();
	GrVertex hud[3] = {{.clut = 1, .u = 1}, {.u = 3}, {.u = 2}};
	NativeRenderer_PrepareTextures(hud, 3, true);
	CTR_TEST_CHECK(hud[0].format == FILTER_BASE_ONLY && uploads == 3, "HUD reuses world layers at base resolution");
	NativeFilter_EndBatch();
	NativeFilter_Shutdown();
	CTR_TEST_SECTION("Animated level UVs");
	nativeLevelFaces.water = (FilterRegion){0, 1, TF_4_BIT, 16, 32, 31, 47};
	struct NativeLevelTriangle wave = {.clut = 1, .uv = {0x2112, 0x2213, 0x2614}};
	const int beforeWater = uploads;
	draw = wave;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	NativeFilter_EndBatch();
	CTR_TEST_CHECK(draw.format == FILTER_DECODED && draw.uv[0] == 0x0102, "water retains the offset within its map");
	wave.uv[0] = 0x2011;
	draw = wave;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	NativeFilter_EndBatch();
	CTR_TEST_CHECK(uploads == beforeWater + 1 && draw.uv[0] == 1, "moving UVs reuse the same mip chain");
	wave.clut++;
	CTR_TEST_CHECK(NativeFilter_CommandRegion(&wave).left == 17, "another palette keeps its own bounds");
	wave.clut--;
	wave.uv[2] = 0x3014;
	CTR_TEST_CHECK(NativeFilter_CommandRegion(&wave).bottom == 48, "a triangle crossing the map edge keeps its bounds");
	NativeLevelFaces_Begin(&nativeLevelFaces);
	wave.uv[2] = 0x2614;
	CTR_TEST_CHECK(NativeFilter_CommandRegion(&wave).left == 17, "a new frame drops the map");
	NativeFilter_Shutdown();
	s_vram.gpuNewerTiles[0] = 1;
	draw = source;
	NativeRenderer_PrepareLevelAnisotropy(&draw, 1);
	NativeFilter_EndBatch();
	CTR_TEST_CHECK(activeTexture == GL_TEXTURE0 && draw.format == TF_4_BIT, "failed upload restores the default unit and keeps GPU feedback live");
	NativeFilter_Shutdown();
	return CtrTest_Summary();
}
