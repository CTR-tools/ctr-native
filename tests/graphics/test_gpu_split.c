#include <shared/ctr_test.h>
#include <SDL3/SDL.h>
#include <common.h>
#include <platform/native_memtrack.h>

// Compile the dispatcher in its owning source, without extracting production code.
#include <platform/native_gpu.c>
#include <platform/graphics/native_vram_mirror.h>

bool NativeRenderer_BeginSample(void) { return false; }
void NativeRenderer_EndSample(void) {}

struct sData sdata_static;
NativeConfig g_config;
int g_cfg_bilinearFiltering;

static VERTTYPE s_points[4][2] = {{-3, 5}, {6, 8}, {4, -2}, {7, 9}};
static const void *s_missing;
static float s_lastDepth;
static unsigned s_lookups;
static const POLY_GT4 *s_textGlyph;
int NativePgxp_Lookup(const void *addr, u32 value, NativePgxpVertex *out)
{
	s_lookups++;
	if (s_textGlyph && (addr == &s_textGlyph->x0 || addr == &s_textGlyph->x1 ||
	                    addr == &s_textGlyph->x2 || addr == &s_textGlyph->x3))
	{
		return 0;
	}
	for (int i = 0; i < 4; i++)
	{
		if (addr == s_points[i])
		{
			CTR_TEST_CHECK(value == ((u16)s_points[i][0] | ((u32)(u16)s_points[i][1] << 16)), "lookup preserves packed signed coordinates");
			*out = (NativePgxpVertex){s_points[i][0] + 0.25f, s_points[i][1] - 0.5f, i == 3 ? s_lastDepth : 10.0f + i, value};
			return addr != s_missing;
		}
	}
	CtrTest_Bail("unexpected vertex lookup");
	return 0;
}
const struct PlatformMempackArena *Platform_GetMempackArena(void)
{
	CtrTest_Bail("unexpected memory lookup"); return NULL;
}
int NativeGpuLinks_IsRegisteredHostRange(const void *pointer, size_t size)
{
	(void)pointer; (void)size; CtrTest_Bail("unexpected OT lookup"); return 0;
}
int NativeGpuLinks_IsRegisteredHostPointer(const void *pointer)
{
	(void)pointer; CtrTest_Bail("unexpected OT lookup"); return 0;
}
int NativeGpuLinks_IsTerminator(u32 token) { (void)token; CtrTest_Bail("unexpected OT traversal"); return 0; }
void *NativeGpuLinks_ToHostPointer(u32 token) { (void)token; CtrTest_Bail("unexpected OT traversal"); return NULL; }
int NativeRenderer_GetVRAMStateSize(void) { return sizeof(((struct NativeGpuSnapshot *)0)->vram); }
int NativeRenderer_CaptureVRAMState(void *dst, int size)
{
	(void)dst; (void)size; CtrTest_Bail("unexpected VRAM snapshot"); return 0;
}
int NativeRenderer_RestoreVRAMState(const void *src, int size)
{
	return src && size == NativeRenderer_GetVRAMStateSize();
}
#include <platform/graphics/native_text_vertices.c>
static bool s_testingUi;
static int s_updates;
void NativeRenderer_UpdateVRAM(void) { s_updates++; }
void NativeRenderer_UpdateVertexBuffer(const GrVertex *vertices, int count, const u16 *indices, int elements,
                                       const struct NativeLevelTriangle *commands, int commandCount)
{
	CTR_TEST_CHECK(commands && !commandCount, "UI batch has no level commands");
	CTR_TEST_CHECK(indices && !elements && s_testingUi && vertices == s_gpu.vertexBuffer && count == 12, "all world vertices upload before UI");
}
static bool s_allowPrimitiveParsing;
static enum NativeClutBlend s_clutBlend;
TextureID NativeRenderer_GetVRAMTexture(void)
{
	if (!s_allowPrimitiveParsing)
	{
		CtrTest_Bail("unexpected primitive parsing");
	}
	return 2;
}
enum NativeClutBlend NativeRenderer_ClutBlend(u16 clut, bool eightBit)
{
	(void)clut; (void)eightBit;
	return s_clutBlend;
}
void NativeRenderer_StoreFrameBuffer(int x, int y, int w, int h)
{
	(void)x; (void)y; (void)w; (void)h; CtrTest_Bail("unexpected framebuffer copy");
}
int LoadImage(RECT16 *rect, void *src) { (void)rect; (void)src; CtrTest_Bail("unexpected VRAM upload"); return 0; }
int ClearImage(RECT16 *rect, u8 r, u8 g, u8 b)
{
	(void)rect; (void)r; (void)g; (void)b; CtrTest_Bail("unexpected VRAM clear"); return 0;
}
int MoveImage(RECT16 *rect, int x, int y)
{
	(void)rect; (void)x; (void)y; CtrTest_Bail("unexpected VRAM move"); return 0;
}
static int expectedErrors;
void Platform_LogError(const char *format, ...)
{
	(void)format;
	if (!expectedErrors)
	{
		CtrTest_Bail("unexpected GPU error");
	}
	expectedErrors--;
}
static int s_effectPasses;
static bool s_fxaa, s_timeStop;
void NativeRenderer_ApplyWorldEffects(bool timeStop, bool fxaa)
{
	CTR_TEST_CHECK(s_testingUi && !NativeGpu_HasPendingSplits(), "effects run after the last world draw");
	s_effectPasses++;
	s_fxaa = fxaa;
	s_timeStop = timeStop;
}

enum { WHITE_TEXTURE = 1, VRAM_TEXTURE = 2 };
static TextureID s_boundTexture;
static TextureID s_expectedTexture;
static int s_targetW;
static int s_targetH;
static int s_draws;
static int s_levelPasses;
static int s_resizes;
static int s_semiTransPass;
static int s_debugDepth;
static int s_offscreen;

TextureID NativeRenderer_GetWhiteTexture(void) { return WHITE_TEXTURE; }
void NativeRenderer_SetStencilMode(int mode) { (void)mode; }
static int s_wireframeDraws;
static int s_wireframeClears;
static bool s_wireframe;
void NativeRenderer_SetViewWireframe(bool wireframe) { s_wireframe = wireframe; }
static const u16 *s_viewTone;
void NativeRenderer_SetViewTone(const u16 *palette) { s_viewTone = palette; }
void NativeRenderer_ClearWireframeBackground(void) { s_wireframeClears++; }
void NativeRenderer_SetupClipMode(const RECT16 *clip, const DISPENV *display, int enable)
{
	(void)clip; (void)display; (void)enable;
}
void NativeRenderer_SetOffscreenState(const RECT16 *rect, int enable)
{
	s_offscreen = enable;
	if (enable && (s_targetW != rect->w || s_targetH != rect->h))
	{
		// Model EnsureRenderTarget's glBindTexture/glTexImage2D/unbind and
		// binding-cache invalidation, followed by LoadRenderTargetFromVRAM.
		s_boundTexture = 0;
		s_targetW = rect->w;
		s_targetH = rect->h;
		s_resizes++;
	}
}
void NativeRenderer_SetTexture(TextureID texture, TexFormat format)
{
	(void)format;
	s_boundTexture = texture;
}
void NativeRenderer_SetOverrideTextureSize(int width, int height)
{
	CTR_TEST_CHECK(width == 128 && height == 64 && s_boundTexture == s_expectedTexture,
	               "native override uniforms follow target selection and texture binding");
}
void NativeRenderer_SetPSXDrawMaskSet(int enabled) { (void)enabled; }
void NativeRenderer_SetPSXTextureOutputSTP(int enabled) { (void)enabled; }
void NativeRenderer_SetProjection(const RECT16 *rect, const DISPENV *display, int offscreen)
{
	(void)rect; (void)display;
	CTR_TEST_CHECK_EQ(offscreen, s_offscreen, "projection uses the selected render target");
}
static BlendMode s_blend;
static bool s_dualSource;
bool NativeRenderer_SupportsStpAverage(void) { return s_dualSource; }
void NativeRenderer_SetBlendMode(BlendMode blend) { s_blend = blend; }
void NativeRenderer_SetPSXTextureSemiTransPass(int pass) { s_semiTransPass = pass; }
enum NativeClutBlend NativeRenderer_PrepareTextures(GrVertex *vertices, int count, bool baseOnly)
{
	(void)baseOnly;
	(void)vertices;
	(void)count;
	return s_clutBlend;
}
enum NativeClutBlend NativeRenderer_PrepareLevelAnisotropy(struct NativeLevelTriangle *commands, int count)
{
	(void)commands;
	(void)count;
	return s_clutBlend;
}
void NativeRenderer_EndSubmission(void) {}
void NativeRenderer_DrawTriangles(int first, int triangles, enum NativeGeometry geometry)
{
	if (geometry != NATIVE_GEOMETRY_FLAT)
	{
		CTR_TEST_CHECK_EQ(s_semiTransPass, s_levelPasses ? NATIVE_STP_LEVEL_BLENDED : NATIVE_STP_LEVEL_OPAQUE,
		                  "mixed level batches draw opaque texels before blending");
		CTR_TEST_CHECK_EQ(s_blend, s_levelPasses ? BM_AVERAGE : BM_NONE, "only the opaque pass writes depth");
		s_levelPasses++;
	}
	CTR_TEST_CHECK(first == 6 && triangles == 2, "the split retains its vertex range");
	CTR_TEST_CHECK_EQ(s_boundTexture, s_expectedTexture,
	                  "target resizing cannot discard the sampler needed by the clear or model");
	s_draws++;
	if (s_wireframe)
	{
		s_wireframeDraws++;
	}
}
void NativeRenderer_PushDebugLabel(const char *label) { (void)label; s_debugDepth++; }
void NativeRenderer_PopDebugLabel(void) { s_debugDepth--; }

static GPUDrawSplit MakeSplit(int width, int height, TextureID texture)
{
	GPUDrawSplit split = {0};
	split.clip = (RECT16){512, 256, width, height};
	split.display = (RECT16){0, 0, 512, 216};
	split.textureId = texture;
	split.texFormat = TF_16_BIT;
	split.blendMode = BM_NONE;
	split.startVertex = 6;
	split.numVerts = 6;
	return split;
}

static void TestSplitCompatibility(void)
{
	CTR_TEST_SECTION("Ordered split compatibility");
	CTR_TEST_CHECK(sizeof(GPUDrawSplit) <= 64, "a draw split fits in one 64-byte cache line when aligned");
	GPUDrawSplit first = MakeSplit(512, 216, VRAM_TEXTURE);
	GPUDrawSplit next = first;
	next.texFormat = TF_4_BIT;
	CTR_TEST_CHECK(NativeGpu_CanAppend(&first, &next), "per-vertex indexed formats share the PSX shader");
	first.psxTexturedSemiTrans = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "the previous blended pass cannot move past another polygon");
	first.psxTexturedSemiTrans = false;
	next.psxTexturedSemiTrans = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "the next two-pass polygon stays separate");
	next = first;
	next.clearBeforeDraw = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "a view clear is a barrier");
	next = first;
	next.display.x++;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "display-relative clip origins stay separate");
	next = first;
	next.interlaced = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "interlaced clipping stays separate");
	next = first;
	next.drawOnScreen = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "offscreen and screen draws stay separate");
	next = first;
	next.clip.w--;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "distinct scissor rectangles stay separate");
	next = first;
	next.psxDrawMaskSet = true;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "VRAM mask changes stay separate");
	next = first;
	next.blendMode = BM_ADD;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "different blend equations stay separate");
	next = first;
	first.texFormat = next.texFormat = TF_32_BIT_RGBA;
	next.overrideWidth++;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&first, &next), "override texture dimensions affect sampling");
}

static void DrawOffscreen(int width, int height)
{
	GPUDrawSplit clear = MakeSplit(width, height, WHITE_TEXTURE);
	s_expectedTexture = WHITE_TEXTURE;
	DrawSplit(&clear);
	GPUDrawSplit model = MakeSplit(width, height, VRAM_TEXTURE);
	s_expectedTexture = VRAM_TEXTURE;
	DrawSplit(&model);
}

static void TestScreenElements(void)
{
	struct NativeScreenElement elements[] = {{10, 7}, {20, 9}};
	struct NativeScreenLayers layers = {.elements = elements, .elementCount = 2, .context = 1};
	GrVertex start[] = {{.x = 2, .y = 4, .r = 20}, {.x = 8}, {.y = 8}};
	GrVertex end[] = {{.x = 10, .y = 8, .r = 100}, {.x = 12}, {.x = 4, .y = 16}};
	GrVertex sample[3];
	NativeGpu_PrepareScreenMotion(&layers);
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(10, start, 3);
	NativeGpu_ScreenPacket(20, end, 3);
	NativeGpu_EndScreenMotion();
	elements[0] = (struct NativeScreenElement){30, 9};
	elements[1] = (struct NativeScreenElement){40, 7};
	NativeGpu_PrepareScreenMotion(&layers);
	for (int i = 1; i <= 3; i++)
	{
		NativeGpu_BeginScreenMotion(&layers, i * FP_ONE / 4);
		memcpy(sample, end, sizeof(sample));
		NativeGpu_ScreenPacket(40, sample, 3);
		CTR_TEST_CHECK(sample[0].x == 2 + i * 2 && sample[0].y == 4 + i && sample[0].r == 20 + i * 20 &&
		               sample[1].x == 8 + i && sample[2].x == i && sample[2].y == 8 + 2 * i,
		               "vertex motion and tint follow identity across packet reordering and repeated samples");
		memcpy(sample, end, sizeof(sample));
		sample[2].u++;
		NativeGpu_ScreenPacket(40, sample, 3);
		CTR_TEST_CHECK(sample[0].x == 10, "a texture change rejects the full primitive");
		NativeGpu_EndScreenMotion();
	}
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(40, start, 3);
	NativeGpu_EndScreenMotion();
	elements[0].key = 7;
	NativeGpu_PrepareScreenMotion(&layers);
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	memcpy(sample, end, sizeof(sample));
	NativeGpu_ScreenPacket(40, sample, 3);
	NativeGpu_ScreenPacket(30, sample, 3);
	CTR_TEST_CHECK(!memcmp(sample, end, sizeof(sample)), "ambiguous owners never borrow coordinates");
	NativeGpu_EndScreenMotion();
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(40, start, 3);
	NativeGpu_EndScreenMotion();
	elements[0].key = 9;
	NativeGpu_PrepareScreenMotion(&layers);
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	NativeGpu_ScreenPacket(40, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 10, "removing a duplicate cannot revive ambiguous history");
	NativeGpu_EndScreenMotion();
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(40, start, 3);
	NativeGpu_EndScreenMotion();
	static const struct NativeGpuSnapshot snapshot = {
		.magic = NATIVE_GPU_STATE_MAGIC, .version = NATIVE_GPU_STATE_VERSION, .size = sizeof(snapshot),
	};
	CTR_TEST_CHECK(NativeGpu_RestoreState(&snapshot, sizeof(snapshot)), "restore a valid GPU snapshot");
	NativeGpu_PrepareScreenMotion(&layers);
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	NativeGpu_ScreenPacket(40, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 10, "restoring the same menu cuts motion history");
	NativeGpu_EndScreenMotion();
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(40, start, 3);
	NativeGpu_EndScreenMotion();
	layers.context++;
	NativeGpu_PrepareScreenMotion(&layers);
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	NativeGpu_ScreenPacket(40, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 10, "entering a different menu cuts motion history");
	NativeGpu_EndScreenMotion();
	NativeGpu_ReleaseScreenMotion();
}

static void TestScreenMotion(void)
{
	struct NativeScreenLayers layers = {.fades = {10, 20}};
	GrVertex previous[3] = {{.x = 4, .r = 8}, {.x = 10}, {.x = 18}};
	GrVertex current[3] = {{.x = 12, .r = 64}, {.x = 18}, {.x = 26}};
	GrVertex sample[3];
	NativeGpu_BeginScreenMotion(&layers, FP_ONE);
	NativeGpu_ScreenPacket(1, previous, 3);
	NativeGpu_ScreenPacket(10, previous, 3);
	NativeGpu_EndScreenMotion();
	for (int i = 1; i < 4; i++)
	{
		NativeGpu_BeginScreenMotion(&layers, i * FP_ONE / 4);
		memcpy(sample, current, sizeof(sample));
		NativeGpu_ScreenPacket(1, sample, 3);
		CTR_TEST_CHECK(!memcmp(sample, current, sizeof(sample)), "identical glyphs at a different position retain their own coordinates");
		memcpy(sample, previous, sizeof(sample));
		sample[0].r = 64;
		NativeGpu_ScreenPacket(10, sample, 3);
		CTR_TEST_CHECK(sample[0].r == 8 + 14 * i, "fade samples the same confirmed endpoints");
		NativeGpu_EndScreenMotion();
	}
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	memcpy(sample, current, sizeof(sample));
	sample[2].u++;
	NativeGpu_ScreenPacket(1, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 12, "glyph changes keep the entire packet discrete");
	NativeGpu_EndScreenMotion();
	struct NativeScreenGroup group = {.packets = {30, 48}, .dx = 6, .dy = -12};
	layers.groups = &group;
	layers.groupCount = 1;
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	memcpy(sample, current, sizeof(sample));
	sample[2].u++;
	NativeGpu_ScreenPacket(30, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 9 && sample[2].x == 23 && sample[1].y == 6, "a row moves as one group across label changes");
	memcpy(sample, current, sizeof(sample));
	NativeGpu_ScreenPacket(48, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 12, "packets outside the row stay at their confirmed coordinates");
	NativeGpu_EndScreenMotion();
	struct NativeScreenGroup panel = {.packets = {50, 60}, .dy = 8};
	layers.panels = &panel;
	layers.panelCount = 1;
	for (int step = 3; step > 0; step--)
	{
		NativeGpu_BeginScreenMotion(&layers, step * FP_ONE / 4);
		memcpy(sample, current, sizeof(sample));
		NativeGpu_ScreenPacket(50, sample, 3);
		CTR_TEST_CHECK_EQ(sample[0].y, 2 * step - 8, "HUD panels replay the last tick displacement without drift");
		NativeGpu_EndScreenMotion();
	}
	NativeGpu_BeginScreenMotion(&layers, FP_ONE / 2);
	memcpy(sample, current, sizeof(sample));
	NativeGpu_ScreenPacket(50, sample, 3);
	CTR_TEST_CHECK(sample[0].x == 12 && sample[0].y == -4, "lamp motion is independent of preceding UI packets");
	memcpy(sample, current, sizeof(sample));
	NativeGpu_ScreenPacket(10, sample, 3);
	CTR_TEST_CHECK(!memcmp(sample, current, sizeof(sample)), "a different fade window never inherits coordinates or color");
	NativeGpu_EndScreenMotion();
	NativeGpu_ReleaseScreenMotion();
}

static void TestVramMirror(void)
{
	static u16 live[VRAM_WIDTH * VRAM_HEIGHT], sample[VRAM_WIDTH * VRAM_HEIGHT];
	RECT16 writes = {0};
	NativeVram_IncludeWrite(&writes, (RECT16){50, 20, 20, 40});
	NativeVram_IncludeWrite(&writes, (RECT16){30, 40, 30, 30});
	CTR_TEST_CHECK(writes.x == 30 && writes.y == 20 && writes.w == 40 && writes.h == 50,
	               "sample synchronization includes CPU uploads and GPU feedback");
	struct NativeVramMirror mirror = {0};
	live[0] = 9;
	live[len(live) - 1] = 13;
	NativeVramMirror_Mark(&mirror, 0, VRAM_HEIGHT);
	NativeVramMirror_Sync(&mirror, sample, live);
	CTR_TEST_CHECK(!memcmp(live, sample, sizeof(live)), "the first sample includes extended VRAM");
	sample[0] = 99;
	live[len(live) - 1] = 42;
	NativeVramMirror_Mark(&mirror, 0, 1);
	NativeVramMirror_Mark(&mirror, VRAM_HEIGHT - 2, 2);
	NativeVramMirror_Sync(&mirror, sample, live);
	CTR_TEST_CHECK(!memcmp(live, sample, sizeof(live)), "discard sample writes and inherit canonical readbacks");
	sample[VRAM_WIDTH] = 7;
	NativeVramMirror_Sync(&mirror, sample, live);
	CTR_TEST_CHECK_EQ(sample[VRAM_WIDTH], 7, "an unchanged mirror does not copy untouched rows");
}

static void TestPolygonPositions(void)
{
	CTR_TEST_SECTION("Polygon precision and perspective");
	GrVertex v[4];
	memset(v, 0xff, sizeof(v));
	activeDrawEnv.ofs[0] = 2;
	activeDrawEnv.ofs[1] = -1;
	g_config.renderer = RENDERER_PGXP;
	s_missing = s_points[1];
	MakeVertexTriangle(v, s_points[0], s_points[1], s_points[2]);
	CTR_TEST_CHECK(v[0].x == -0.75f && v[1].x == 8 && v[1].y == 7 && v[2].y == -3.5f, "a missing corner keeps its neighbors precise");
	CTR_TEST_CHECK(!v[0].w && !v[1].w && !v[2].w, "a partial triangle is affine");
	s_missing = NULL;
	MakeVertexQuad(v, s_points[0], s_points[1], s_points[2], s_points[3]);
	CTR_TEST_CHECK(!v[0].w && !v[3].w && v[3].x == 9.25f, "zero depth disables perspective without losing precision");
	s_lastDepth = 13;
	MakeVertexQuad(v, s_points[0], s_points[1], s_points[2], s_points[3]);
	CTR_TEST_CHECK(v[0].w == 10 && v[1].w == 11 && v[2].w == 12 && v[3].w == 13, "all four valid depths reach the shader");
	g_config.renderer = RENDERER_NATIVE;
	s_gpu.uiPhase = true;
	s_lookups = 0;
	MakeVertexQuad(v, s_points[0], s_points[1], s_points[2], s_points[3]);
	CTR_TEST_CHECK(!s_lookups && v[0].x == -1 && v[3].y == 8 && !v[3].w, "native HUD ignores coincident world corners");
	MakeVertexTriangle(v, s_points[0], s_points[1], s_points[2]);
	CTR_TEST_CHECK(!s_lookups && v[2].y == -3 && !v[0].w, "native UI triangles stay affine");
	s_gpu.uiPhase = false;
	MakeVertexTriangle(v, s_points[0], s_points[1], s_points[2]);
	CTR_TEST_CHECK(!s_lookups && !v[0].w, "native packet coordinates never consult PGXP outside the HUD");
	g_config.renderer = RENDERER_PGXP;
	MakeVertexTriangle(v, s_points[0], s_points[1], s_points[2]);
	CTR_TEST_CHECK(s_lookups == 3 && v[0].w == 10, "switching back restores perspective packet lookups");
	g_config.renderer = RENDERER_CLASSIC;
	MakeVertexTriangle(v, s_points[0], s_points[1], s_points[2]);
	CTR_TEST_CHECK(v[0].x == -1 && v[2].y == -3 && !v[2].w, "classic uses offset integer coordinates");
	activeDrawEnv.ofs[0] = activeDrawEnv.ofs[1] = 0;
}

static void TestModelIndexEquality(void)
{
	CTR_TEST_SECTION("Model indexing compares every byte of both vertex halves");
	const GrVertex base = {.a = 1};
	for (size_t byte = 0; byte < sizeof(base); byte++)
	{
		GrVertex changed = base;
		((u8 *)&changed)[byte] ^= 2;
		GrVertex input[] = {base, changed, changed};
		u16 indices[len(input)];
		const int used = NativeGpu_IndexModels(input, len(input), indices);
		CTR_TEST_CHECK(used == 2 && indices[0] == 0 && indices[1] == 1 && indices[2] == 1,
		               "a one-byte difference survives compaction and an exact duplicate reuses it");
	}
}

static void TestPolygonShadowPrefetch(void)
{
	CTR_TEST_SECTION("Only legacy polygons prefetch PGXP coordinates");
	u32 link = 0;
	CTR_TEST_CHECK(!NativeGpu_HasPolygonShadow((const u8 *)&link, 0), "empty link has no opcode");
	P_TAG tag = {0};
	const u8 *packet = (const u8 *)&tag;
	tag.code = NATIVE_MODEL_TRI | NATIVE_MODEL_TEXTURE;
	CTR_TEST_CHECK(!NativeGpu_HasPolygonShadow(packet, NATIVE_MODEL_WORDS), "native model owns its vertices");
	for (unsigned i = 0; i < 4; i++)
	{
		tag.code = NATIVE_LEVEL_QUAD | NativeLevel_ViewBits(i) | NATIVE_LEVEL_BLEND;
		CTR_TEST_CHECK(!NativeGpu_HasPolygonShadow(packet, NATIVE_LEVEL_WORDS), "native view uses the resident mesh");
	}
	setSprt(&tag);
	CTR_TEST_CHECK(!NativeGpu_HasPolygonShadow(packet, tag.len), "sprites use rectangle coordinates");
	setPolyF3(&tag);
	CTR_TEST_CHECK(NativeGpu_HasPolygonShadow(packet, tag.len), "smallest flat triangle");
	setPolyF4(&tag);
	CTR_TEST_CHECK(NativeGpu_HasPolygonShadow(packet, tag.len), "flat quad shares the native command length");
	setPolyGT4(&tag);
	setSemiTrans(&tag, 1);
	CTR_TEST_CHECK(NativeGpu_HasPolygonShadow(packet, tag.len), "blended textured Gouraud quad");
}

int main(void)
{
	TestPolygonShadowPrefetch();
	TestModelIndexEquality();
	TestPolygonPositions();
	TestSplitCompatibility();
	TestVramMirror();
	TestScreenMotion();
	TestScreenElements();
	CTR_TEST_SECTION("Wumpa-to-kart resizing rebinds the sampler before clearing");
	for (int frame = 0; frame < 3; frame++)
	{
		DrawOffscreen(32, 24);
		DrawOffscreen(96, 64); // first refreshed kart in P1
		DrawOffscreen(96, 64); // later karts/viewports reuse the target size
	}
	CTR_TEST_CHECK_EQ(s_resizes, 6, "each Wumpa-to-kart frame exercises both target resizes");
	CTR_TEST_CHECK_EQ(s_draws, 18, "every clear and model is still drawn");

	CTR_TEST_SECTION("paused frames with no Wumpa resize preserve the same draw contract");
	DrawOffscreen(96, 64);
	CTR_TEST_CHECK_EQ(s_resizes, 6, "drawing more karts does not resize the target");

	CTR_TEST_SECTION("RGBA overrides and two-pass transparency keep their state");
	GPUDrawSplit override = MakeSplit(128, 64, 3);
	override.texFormat = TF_32_BIT_RGBA;
	override.overrideWidth = 128;
	override.overrideHeight = 64;
	override.debugText = "override";
	s_expectedTexture = 3;
	DrawSplit(&override);
	GPUDrawSplit transparent = MakeSplit(96, 64, VRAM_TEXTURE);
	transparent.psxTexturedSemiTrans = true;
	transparent.blendMode = BM_AVERAGE;
	s_expectedTexture = VRAM_TEXTURE;
	int before = s_draws;
	DrawSplit(&transparent);
	CTR_TEST_CHECK_EQ(s_draws - before, 2, "STP textures still draw both transparency passes");
	CTR_TEST_CHECK_EQ(s_semiTransPass, 0, "the transparency pass is reset after drawing");
	CTR_TEST_CHECK_EQ(s_debugDepth, 0, "debug labels stay balanced");

	CTR_TEST_SECTION("a wireframe split draws as lines, clears once and restores filling");
	GPUDrawSplit lines = MakeSplit(96, 64, VRAM_TEXTURE);
	lines.style.wireframe = true;
	lines.clearBeforeDraw = true;
	s_expectedTexture = VRAM_TEXTURE;
	DrawSplit(&lines);
	CTR_TEST_CHECK_EQ(s_wireframeDraws, 1, "the batch is drawn as lines");
	CTR_TEST_CHECK_EQ(s_wireframeClears, 1, "its background is cleared first");
	CTR_TEST_CHECK(!s_wireframe, "later passes draw filled triangles");

	CTR_TEST_SECTION("a textureless split samples the white texture");
	GPUDrawSplit plain = MakeSplit(96, 64, VRAM_TEXTURE);
	plain.style.textureless = true;
	s_expectedTexture = WHITE_TEXTURE;
	DrawSplit(&plain);

	CTR_TEST_SECTION("a toned split hands its palette to the renderer");
	static const u16 palette[16];
	GPUDrawSplit toned = MakeSplit(96, 64, VRAM_TEXTURE);
	toned.style.tonePalette = palette;
	s_expectedTexture = VRAM_TEXTURE;
	DrawSplit(&toned);
	CTR_TEST_CHECK(s_viewTone == palette, "the split's palette is applied");

	CTR_TEST_SECTION("empty clips leave offscreen mode without drawing");
	transparent.clip.w = 0;
	transparent.debugText = "empty";
	before = s_draws;
	DrawSplit(&transparent);
	CTR_TEST_CHECK_EQ(s_draws, before, "empty clips emit no geometry");
	CTR_TEST_CHECK_EQ(s_offscreen, 0, "empty clips drop stale offscreen mode");
	CTR_TEST_CHECK_EQ(s_debugDepth, 0, "empty-clip labels stay balanced");

	s_allowPrimitiveParsing = true;
	CTR_TEST_SECTION("Native screen commands carry fractional glyphs, colors and line endpoints");
	ClearSplits();
	g_config.renderer = RENDERER_NATIVE;
	union { P_TAG tag; struct NativeScreenTinted cmd; } glyph = {.cmd = {
	    .image = {.code = NATIVE_SCREEN_GLYPH, .glyph = {1.25f, 9.5f, 4, 12}, .clut = 0x4000},
	    .colors = {{1}, {2}, {3}, {4}},
	}};
	float screenX, screenY;
	DrawEnvOffset(&screenX, &screenY);
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&glyph.tag, NATIVE_SCREEN_TINTED_WORDS - 1), "short glyph rejected");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&glyph.tag, NATIVE_SCREEN_TINTED_WORDS), "glyph accepted");
	const GrVertex *screen = s_gpu.vertexBuffer;
	CTR_TEST_CHECK(s_gpu.vertexIndex == 6 && screen[0].x == screenX + 1.25f && screen[5].x == screenX + 9.5f &&
	               screen[2].y == screenY + 12 && screen[2].r == 3 && screen[5].r == 4, "glyph keeps both edges and corner order");
	union { P_TAG tag; struct NativeScreenBox box; } outline = {.box = {
	    .code = NATIVE_SCREEN_CORNER, .from = {3, 5}, .corner = {10, 5}, .to = {10, 20}, .rgb = {7, 8, 9}
	}};
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&outline.tag, NATIVE_SCREEN_LINE_WORDS), "corner needs a third point");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&outline.tag, NATIVE_SCREEN_BOX_WORDS) && s_gpu.vertexIndex == 18 &&
	               screen[6].x == screenX + 3 && screen[12].x == screenX + 10 && screen[12].g == 8,
	               "a corner emits both connected segments");
	CTR_TEST_SECTION("Projected quads carry their own coordinates across redraws");
	ClearSplits();
	g_config.renderer = RENDERER_NATIVE;
	union { P_TAG tag; struct NativeProjectedQuad cmd; } projected = {.cmd = {
	    .link = NativeCommand_Header(NATIVE_QUAD_WORDS), .code = NATIVE_PROJECTED_QUAD | NATIVE_QUAD_BLEND,
	    .rgb = {50, 60, 70}, .clut = 0x4000, .uv = {{1, 2}, {3, 4}, {7, 8}, {5, 6}},
	    .points = {{1.25f, 2, 100}, {3, 4, 101}, {7, 8, 103}, {5, 6, 102}},
	}};
	float x, y;
	DrawEnvOffset(&x, &y);
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&projected.tag, NATIVE_QUAD_WORDS - 1), "reject incomplete projected command");
	u32 *commands[] = {&projected.cmd.link};
	DR_PSYX_TEX bind = {.code = {((u32)NATIVE_SCREEN_TEXTURE << 24) | 42, (32u << 16) | 64}};
	CTR_GPU_WriteTagWord(&bind, NativeCommand_Header(NATIVE_SCREEN_TEXTURE_WORDS));
	u32 *binding[] = {&bind.tag};
	CTR_TEST_CHECK(NativeGpu_DecodeList(binding, 1) && s_gpu.overrideTexture == 42 &&
	               s_gpu.overrideTextureWidth == 64 && s_gpu.overrideTextureHeight == 32, "native icon selects its host texture");
	bind.code[0] = (u32)NATIVE_SCREEN_TEXTURE << 24;
	bind.code[1] = 0;
	CTR_TEST_CHECK(NativeGpu_DecodeList(binding, 1) && !s_gpu.overrideTexture, "native icon restores page sampling");
	expectedErrors = 3;
	projected.cmd.link = NATIVE_QUAD_WORDS << 24;
	CTR_TEST_CHECK(!NativeGpu_DecodeList(commands, 1), "native lists reject even recognizable legacy payloads");
	ParsePrimitivesLinkedList(commands[0], 1);
	projected.cmd.link = NativeCommand_Header(0);
	CTR_TEST_CHECK(!NativeGpu_DecodeList(commands, 1), "empty commands cannot impersonate view markers");
	CTR_TEST_CHECK(!expectedErrors && !s_gpu.vertexIndex, "rejected commands emit no vertices");
	projected.cmd.link = NativeCommand_Header(NATIVE_QUAD_WORDS);
	NativeGpu_DecodeList(commands, len(commands));
	CTR_TEST_CHECK(s_gpu.vertexIndex == 6, "native array decodes the quad without a legacy length");
	const GrVertex *quad = s_gpu.vertexBuffer;
	CTR_TEST_CHECK(quad[0].x == x + 1.25f && quad[2].y == y + 6 && quad[2].w == 102 && quad[5].w == 103 &&
	               quad[5].u == 7 && quad[5].g == 60, "strip preserves fractional positions, depth and material");
	CTR_TEST_CHECK(s_gpu.splits[1].geometry == NATIVE_GEOMETRY_FLAT, "projected shadows retain their ordering table");
	projected.cmd.code |= NATIVE_QUAD_DEPTH;
	NativeGpu_DecodeList(commands, len(commands));
	CTR_TEST_CHECK(s_gpu.splits[2].geometry == NATIVE_GEOMETRY_MODEL, "wheel sprites share the kart depth buffer");
	projected.cmd.points[1].w = 0;
	NativeGpu_DecodeList(commands, len(commands));
	CTR_TEST_CHECK(!quad[12].w && !quad[17].w && s_gpu.splits[3].geometry == NATIVE_GEOMETRY_FLAT,
	               "invalid depth keeps the full quad affine and disables depth writes");
	CTR_TEST_SECTION("Clipped native faces preserve per-corner attributes");
	ClearSplits();
	union { P_TAG tag; struct NativeClippedFace cmd; } clipped = {.cmd = {
	    .geometry = projected.cmd, .colors = {{11}, {22}, {33}},
	}};
	clipped.cmd.geometry.code = NATIVE_CLIPPED_FACE | NATIVE_CLIPPED_TRIANGLE;
	clipped.cmd.geometry.points[1].w = 101;
	clipped.cmd.geometry.points[3].w = 0;
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&clipped.tag, NATIVE_CLIPPED_WORDS - 1), "reject incomplete clipped face");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&clipped.tag, NATIVE_CLIPPED_WORDS) && s_gpu.vertexIndex == 3 &&
	               quad[0].x == x + 1.25f && quad[1].r == 11 && quad[2].r == 22 && quad[2].w == 103, "triangle ignores unused depth");
	clipped.cmd.geometry.code = NATIVE_CLIPPED_FACE | NATIVE_QUAD_BLEND;
	clipped.cmd.geometry.points[3].w = 102;
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&clipped.tag, NATIVE_CLIPPED_WORDS) && s_gpu.vertexIndex == 9 &&
	               quad[5].r == 33 && quad[5].w == 102 && quad[8].r == 22 && quad[8].u == 7, "quad respects strip winding");
	CTR_TEST_SECTION("Subpixel effect commands");
	ClearSplits();
	union { P_TAG tag; struct NativeEffectLine cmd; } streak = {.cmd = {
	    .code = NATIVE_EFFECT_LINE | NATIVE_EFFECT_BLEND, .rgb = {42}, .endColor = 75,
	    .drawMode = 0xe1000a20, .points = {{7.5f, 4}, {1.25f, 5}},
	}};
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&streak.tag, NATIVE_EFFECT_LINE_WORDS - 1), "short line rejected");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&streak.tag, NATIVE_EFFECT_LINE_WORDS) && s_gpu.vertexIndex == 6 &&
	               quad[0].x == x + 1.25f && quad[0].r == 75 && quad[1].r == 42 && activeDrawEnv.tpage == 0x20,
	               "reversed endpoints keep their colours and blend mode");
	union { P_TAG tag; struct NativeEffectQuad cmd; } paper = {.cmd = {
	    .code = NATIVE_EFFECT_QUAD, .rgb = {12, 34, 56}, .points = {{1, 2}, {3, 4}, {5, 6}, {7, 8.25f}},
	}};
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&paper.tag, NATIVE_EFFECT_QUAD_WORDS) && s_gpu.vertexIndex == 12 &&
	               quad[8].y == y + 8.25f && quad[11].b == 56, "confetti preserves winding and solid colour");
	CTR_TEST_SECTION("Precise UI text remains distinct from native sky commands");
	for (int mode = RENDERER_CLASSIC; mode <= RENDERER_PGXP; mode++)
	{
		g_config.renderer = mode;
		ClearSplits();
		union { P_TAG tag; POLY_GT4 poly; } text = {0};
		setPolyGT4(&text.poly);
		text.poly.clut = 0x4000;
		text.poly.u1 = text.poly.u3 = 8;
		text.poly.y2 = text.poly.y3 = 12;
		s_textGlyph = &text.poly;
		NativeGpu_SetTextX(&text.poly, 1.25f, 9.5f);
		CTR_TEST_CHECK(text.poly.code == NATIVE_GPU_TEXT_COMMAND &&
		               !NativeGpu_TryNativePacket(&text.tag, text.tag.len), "precise glyph reaches the text decoder");
		CTR_TEST_CHECK(ProcessPsyXPrims(&text.tag) == text.tag.len && s_gpu.vertexIndex == 6 &&
		               quad[0].x == x + 1.25f && quad[5].x == x + 9.5f && quad[5].y == y + 12 && quad[5].u == 8,
		               "text retains fractional bounds and texture coordinates");
		s_textGlyph = NULL;
		NativeTextVertices_EndFrame();
	}
	g_config.renderer = RENDERER_NATIVE;
	CTR_TEST_SECTION("Sky, heat distortion and warp effects");
	ClearSplits();
	union { P_TAG tag; struct NativeSkyFace cmd; } sky = {.cmd = {
	    .code = NATIVE_SKY_FACE | NATIVE_SKY_GRADIENT, .rgb = {11}, .colors = {22, 33, 44},
	    .points = {{1.25f, 2}, {3, 4}, {5, 6}, {7, 8}},
	}};
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&sky.tag, NATIVE_SKY_TRI_WORDS - 1), "short sky face rejected");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&sky.tag, NATIVE_SKY_TRI_WORDS) && s_gpu.vertexIndex == 3 &&
	               quad[0].x == x + 1.25f && quad[2].r == 33, "sky triangle retains projection and gradient");
	sky.cmd.code |= NATIVE_SKY_QUAD;
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(&sky.tag, NATIVE_SKY_TRI_WORDS), "quad requires fourth corner");
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&sky.tag, NATIVE_SKY_QUAD_WORDS) && s_gpu.vertexIndex == 9 &&
	               quad[5].r == 33 && quad[8].r == 44, "glow follows the source strip");
	union { P_TAG tag; struct NativeScreenFlat cmd; } heat = {.cmd = {
	    .image = {.code = NATIVE_SCREEN_FLAT_TRIANGLE, .clut = 0x4000, .points = {{1,2},{3,4},{5,6}},
	              .uv = {{3,4},{5,6},{7,8}}}, .color = 42,
	}};
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&heat.tag, NATIVE_SCREEN_FLAT_WORDS) && s_gpu.vertexIndex == 12 &&
	               quad[11].u == 7 && quad[11].x == x + 5 && quad[11].r == 42, "torch triangles keep UV and tint");
	union { P_TAG tag; struct NativeEffectMode cmd; } mode = {.cmd = {.code = NATIVE_EFFECT_MODE, .page = 0x40}};
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&mode.tag, NATIVE_EFFECT_MODE_WORDS) &&
	               activeDrawEnv.tpage == 0x40 && !activeDrawEnv.dtd && s_gpu.vertexIndex == 12, "weather state emits no vertices");
	union { P_TAG tag; struct NativeScreenPanel cmd; } dust = {.cmd = {
	    .code = NATIVE_SCREEN_ADDITIVE_PANEL, .colors = {63, 0, 63},
	}};
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&dust.tag, NATIVE_SCREEN_PANEL_WORDS) && s_gpu.vertexIndex == 18 &&
	               activeDrawEnv.tpage == 0x20 && activeDrawEnv.dtd && quad[17].r == 63, "additive warp strip");
	CTR_TEST_SECTION("Resident level commands bypass PGXP");
	ClearSplits();
	g_config.renderer = RENDERER_NATIVE;
	union
	{
		P_TAG tag;
		struct NativeLevelCommand command;
	} level = {.command = {
		.link = NATIVE_LEVEL_WORDS << 24, .code = NATIVE_LEVEL_QUAD, .base = {255, 1, 0}, .corners = {1, 2, 4, 3},
		.uv = {0x40000201, 0x00000403, 0x08070605},
	}};
	const P_TAG *tag = &level.tag;
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(tag, NATIVE_LEVEL_WORDS + 1), "a longer packet is not a standalone native command");
	nativeLevelFaces.viewCount = 0;
	CTR_TEST_CHECK(!NativeGpu_TryNativePacket(tag, tag->len), "level decoding requires the direct mesh path");
	nativeLevelFaces.viewCount = 1;
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(tag, tag->len), "a complete native quad bypasses legacy parsing");
	const GrVertex *v = s_gpu.vertexBuffer;
	const struct NativeLevelTriangle *t = s_gpu.levelTriangles;
	CTR_TEST_CHECK(!s_gpu.vertexIndex && s_gpu.levelCount == 2 && t->base + t->corners[0] == 512, "quad addresses resident slots across byte carry");
	CTR_TEST_CHECK(t->clut == 0x4000 && t[1].uv[2] == 0x0807 && t[1].uv[1] == 0x0605, "UVs follow strip triangulation");
	CTR_TEST_CHECK(!memcmp(t->corners, (u8[]){1,2,3}, 3) && !memcmp(t[1].corners, (u8[]){2,3,4}, 3), "resident triangle order");
	GPUDrawSplit regular = s_gpu.splits[s_gpu.splitIndex];
	regular.geometry = NATIVE_GEOMETRY_FLAT;
	CTR_TEST_CHECK(!NativeGpu_CanAppend(&regular, &s_gpu.splits[s_gpu.splitIndex]), "streams cannot merge");
	level.command.code = NATIVE_LEVEL_TRI;
	level.command.uv[1] |= (u32)TF_8_BIT << 23;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(t[1].format == TF_4_BIT && t[2].format == TF_8_BIT, "level triangles carry their own page format");
	CTR_TEST_CHECK(s_gpu.levelCount == 3 && t[2].uv[2] == 0x0605, "triangle keeps the third UV");
	level.command.code |= NATIVE_LEVEL_BLEND;
	s_clutBlend = NATIVE_CLUT_MIXED;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(s_gpu.splits[s_gpu.splitIndex].psxTexturedSemiTrans, "mixed palettes retain both passes");
	s_clutBlend = NATIVE_CLUT_OPAQUE;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(s_gpu.splits[s_gpu.splitIndex].blendMode == BM_NONE, "opaque palettes still batch as opaque");
	struct NativeLevelPoint *points = NativeLevelFaces_AppendPoints(&nativeLevelFaces, 4);
	for (int i = 0; i < 4; i++)
	{
		points[i] = (struct NativeLevelPoint){{i + 0.5f, -2.0f, -13.25f}, {12, 34, 56}};
	}
	level.command.code = NATIVE_LEVEL_QUAD | NativeLevel_ViewBits(3);
	memset(level.command.base, 0, sizeof(level.command.base));
	level.command.corners[0] = NATIVE_LEVEL_GENERATED | 2;
	level.command.corners[1] = 4 << NATIVE_LEVEL_PRIORITY_SHIFT;
	level.command.corners[2] = 3;
	level.command.corners[3] = 1;
	int start = s_gpu.levelCount;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(t[start].source == (7 | (4 << 3)) && t[start + 1].source == t[start].source && t[start + 1].format == TF_8_BIT,
	               "both sign triangles retain priority, camera, generated source and format");
	CTR_TEST_CHECK(!memcmp(t[start].corners, (u8[]){2,0,1}, 3) && !memcmp(t[start+1].corners, (u8[]){0,1,3}, 3),
	               "generated triangles retain point indices and winding");
	level.command.corners[0] |= NATIVE_LEVEL_BACKGROUND;
	start = s_gpu.levelCount;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(t[start].source == (7 | (4 << 3) | NATIVE_LEVEL_BACKGROUND) && t[start + 1].source == t[start].source &&
	               t[start].corners[0] == 2, "both backdrop triangles carry the bias direction separately from the point index");
	level.command.corners[3] = 4;
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(s_gpu.levelCount == start + 2, "a missing last point rejects the whole quad");
	level.command.corners[3] = 1;
	NativeLevelFaces_Begin(&nativeLevelFaces);
	NativeGpu_TryNativePacket(tag, tag->len);
	CTR_TEST_CHECK(s_gpu.levelCount == start + 2, "expired strips cannot read the previous view");
	NativeLevelFaces_Release(&nativeLevelFaces);
	CTR_TEST_SECTION("Native models retain distinct confirmed and sampled triangles");
	ClearSplits();
	union ModelPacket
	{
		P_TAG tag;
		struct NativeModelCommand command;
	};
	union ModelPacket model = {.command = {.link = NATIVE_MODEL_WORDS << 24, .code = NATIVE_MODEL_TRI | NATIVE_MODEL_TEXTURE}};
	struct NativeModelStream *confirmed = NativeModels_Begin(false);
	struct NativeModelTriangle *triangle = NativeModels_Append(confirmed, &model.command);
	*triangle = (struct NativeModelTriangle){
	    .position = {{1.25f, 4, 500, 0}, {8, 4, 600, 0}, {5, 12, 700, 0}},
	    .color = {0x112233, 0x445566, 0x778899}, .uv = {0x40000201, 0x00000403, 0x0605},
	};
	union ModelPacket sampleModel = {.command = {.link = NATIVE_MODEL_WORDS << 24, .code = NATIVE_MODEL_TRI}};
	struct NativeModelTriangle *sampleTriangle = NativeModels_Append(NativeModels_Begin(true), &sampleModel.command);
	*sampleTriangle = *triangle;
	sampleTriangle->position[0].x += 10;
	sampleTriangle->position[2].w = 0;
	struct NativeModelCommand extra;
	const size_t initialCapacity = confirmed->capacity;
	for (size_t i = 0; i < initialCapacity; i++)
	{
		NativeModels_Append(confirmed, &extra);
	}
	float offsetX, offsetY;
	DrawEnvOffset(&offsetX, &offsetY);
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&model.tag, model.tag.len) && s_gpu.vertexIndex == 3 &&
	               v[0].x == offsetX + 1.25f && v[1].y == offsetY + 4 && v[2].w == 700,
	               "confirmed triangle survives buffer growth and preserves subpixel projection");
	CTR_TEST_CHECK(v[0].clut == 0x4000 && v[2].u == 5 && v[2].v == 6 && v[0].r == 0x33 && v[2].b == 0x77,
	               "model triangles preserve palette, UVs and vertex colors");
	NativeGpu_TryNativePacket(&sampleModel.tag, sampleModel.tag.len);
	CTR_TEST_CHECK(s_gpu.vertexIndex == 6 && v[3].x == offsetX + 11.25f && !v[3].w && !v[4].w && !v[5].w &&
	               !v[3].u && !v[3].v, "one missing depth keeps an untextured sample affine");
	CTR_TEST_SECTION("Opaque model faces share sampler state without reordering");
	const int modelDfe = activeDrawEnv.dfe;
	activeDrawEnv.dfe = 1;
	ClearSplits();
	bool append = NativeGpu_DrawModelCommand(&model.command, false, false);
	CTR_TEST_CHECK(append, "an opaque indexed face starts a model run");
	append = NativeGpu_DrawModelCommand(&sampleModel.command, false, append);
	CTR_TEST_CHECK(append, "solid faces can extend the same model run");
	NativeGpu_DrawModelCommand(&model.command, false, append);
	CTR_TEST_CHECK(s_gpu.splitIndex == 1 && s_gpu.vertexIndex == 9 && s_gpu.splits[1].textureId == VRAM_TEXTURE,
	               "a solid face between two indexed faces does not break the draw");
	CTR_TEST_CHECK(v[0].format == TF_4_BIT && v[3].format == NATIVE_SOLID_FORMAT && v[5].format == NATIVE_SOLID_FORMAT &&
	               v[6].format == TF_4_BIT && v[3].x == offsetX + 11.25f, "the middle triangle retains its position and solid format");
	sampleModel.command.code |= NATIVE_MODEL_BLEND;
	CTR_TEST_CHECK(!NativeGpu_DrawModelCommand(&sampleModel.command, false, true), "blending ends an opaque run");
	CTR_TEST_CHECK(s_gpu.splitIndex == 2 && s_gpu.splits[2].textureId == WHITE_TEXTURE, "blended faces retain their own draw");
	sampleModel.command.code &= ~NATIVE_MODEL_BLEND;
	CTR_TEST_SECTION("Opaque runs preserve stream boundaries");
	ClearSplits();
	NativeModels_Get(&model.command)->projectedDepth = true;
	append = NativeGpu_DrawModelCommand(&model.command, false, false);
	NativeGpu_DrawModelCommand(&sampleModel.command, false, append);
	CTR_TEST_CHECK(s_gpu.splitIndex == 2 && s_gpu.splits[1].geometry == NATIVE_GEOMETRY_MODEL &&
	               s_gpu.splits[2].geometry == NATIVE_GEOMETRY_FLAT, "projected models cannot share depth state with overlays");
	NativeModels_Get(&model.command)->projectedDepth = false;
	ClearSplits();
	nativeLevelFaces.viewCount = 1;
	struct NativeLevelCommand face = {.code = NATIVE_LEVEL_TRI};
	bool run = false;
	NativeGpu_TryPacket(&model.command, NATIVE_MODEL_WORDS, &run);
	NativeGpu_TryPacket(&face, NATIVE_LEVEL_WORDS, &run);
	face.uv[1] = (u32)TF_8_BIT << 23;
	NativeGpu_TryPacket(&face, NATIVE_LEVEL_WORDS, &run);
	NativeGpu_TryPacket(&sampleModel.command, NATIVE_MODEL_WORDS, &run);
	CTR_TEST_CHECK(run && s_gpu.splitIndex == 3 && s_gpu.splits[2].geometry == NATIVE_GEOMETRY_LEVEL && s_gpu.splits[3].geometry == NATIVE_GEOMETRY_FLAT,
	               "returning to model vertices after two level faces opens a new split");
	CTR_TEST_CHECK(t[0].format == TF_4_BIT && t[1].format == TF_8_BIT, "the second level face keeps its own texture depth");
	nativeLevelFaces.viewCount = 0;
	activeDrawEnv.dfe = modelDfe;
	struct NativeModelStream *sampleStream = NativeModels_Begin(true);
	CTR_TEST_CHECK(!NativeModels_Get(&sampleModel.command) && NativeModels_Get(&model.command), "new sample retains confirmed models");
	CTR_TEST_SECTION("Native ghosts subtract their mask before drawing the body");
	union
	{
		P_TAG tag;
		struct NativeGhostCommand command;
	} ghost = {.command = {.model = model.command, .mask = 0x22123456}};
	ghost.command.model.link = NATIVE_GHOST_WORDS << 24;
	ghost.command.model.code = NATIVE_MODEL_TRI | NATIVE_MODEL_BLEND;
	ClearSplits();
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&ghost.tag, ghost.tag.len) && s_gpu.vertexIndex == 6 &&
	               s_gpu.splitIndex == 2 && s_gpu.splits[1].blendMode == BM_SUBTRACT && s_gpu.splits[2].blendMode == BM_ADD &&
	               v[0].x == v[3].x && v[2].y == v[5].y && v[0].r == 0x56 && v[2].b == 0x12 &&
	               v[3].r == 0x33 && v[5].b == 0x77 && activeDrawEnv.tpage == 0x20 && activeDrawEnv.dtd,
	               "flat ghost retains mask color, projected position and additive body");
	ghost.command.model.code |= NATIVE_MODEL_TEXTURE;
	NativeModels_Get(&model.command)->uv[1] |= 0x00200000;
	ClearSplits();
	CTR_TEST_CHECK(NativeGpu_TryNativePacket(&ghost.tag, ghost.tag.len) && s_gpu.vertexIndex == 6 &&
	               !v[2].u && v[5].u == 5 && v[5].v == 6 && v[3].clut == 0x4000 && v[5].w == 700,
	               "only the textured ghost body samples the palette and UVs");
	CTR_TEST_SECTION("Sampled model matrices follow the confirmed range");
	struct NativeModelTransform matrix = {.lens = {160, 120, 256}};
	for (unsigned i = 0; i < 256; i++)
	{
		NativeModels_AddTransform(confirmed, &matrix);
	}
	sampleTriangle = NativeModels_Append(sampleStream, &sampleModel.command);
	*sampleTriangle = *NativeModels_Get(&model.command);
	sampleTriangle->transform = NativeModels_AddTransform(sampleStream, &matrix);
	ClearSplits();
	NativeGpu_TryNativePacket(&sampleModel.tag, sampleModel.tag.len);
	CTR_TEST_CHECK(s_gpu.splits[1].geometry == NATIVE_GEOMETRY_MODEL, "sampled world transforms use depth testing");
	CTR_TEST_CHECK(s_gpu.vertexIndex == 3 && v[0].x == 1.25f && v[0].y == 4 && v[0].w == 500 &&
	               v[0].a == 2 && v[0]._p1 == 0 && v[0].levelOffset[0] == offsetX && v[0].levelOffset[1] == offsetY,
	               "local coordinates retain the draw offset and carry the matrix index across bytes");
	sampleStream->projections[0].active = true;
	NativeModels_Begin(true);
	CTR_TEST_CHECK(!sampleStream->transformCount && confirmed->transformCount == 256, "resampling preserves confirmed matrices");
	NativeModels_AddTransform(sampleStream, &matrix);
	CTR_TEST_CHECK(!sampleStream->projections[0].active, "reused slots discard the previous sample projection");
	NativeModels_Begin(false);
	CTR_TEST_CHECK(!sampleStream->transformCount && !confirmed->transformCount, "a confirmed frame retires both matrix ranges");
	CTR_TEST_SECTION("Model indexing preserves all corner attributes and draw order");
	GrVertex corners[] = {v[0], v[1], v[2], v[0], v[2], v[1], v[0], v[0], v[0], v[0]};
	corners[5].u++;
	corners[6].format++;
	corners[7].r++;
	corners[8].a = corners[9].a = 255;
	GrVertex original[len(corners)];
	memcpy(original, corners, sizeof(corners));
	u16 order[len(corners)];
	int unique = NativeGpu_IndexModels(corners, len(corners), order);
	CTR_TEST_CHECK(unique == 8 && order[3] == 0 && order[4] == 2, "only identical model corners share indices");
	for (size_t i = 0; i < len(corners); i++)
	{
		CTR_TEST_CHECK(order[i] < unique && !memcmp(&corners[order[i]], &original[i], sizeof(GrVertex)),
		               "indexed draw reconstructs each original corner");
	}
	NativeModels_Release();
	CTR_TEST_CHECK(!NativeModels_Get(&model.command), "release retires all model references");
	CTR_TEST_SECTION("Native sprite and HUD sampling");
	g_config.renderer = RENDERER_NATIVE;
	ClearSplits();
	activeDrawEnv.tpage = 0;
	const int savedDfe = activeDrawEnv.dfe;
	activeDrawEnv.dfe = 1;
	AddSpriteSplit(false, false);
	CTR_TEST_CHECK_EQ(s_gpu.splits[1].textureSource, TEXTURE_BASE_ONLY, "sprites keep level zero");
	s_gpu.vertexIndex += 6;
	AddSplit(false, true, false, 0);
	CTR_TEST_CHECK_EQ(s_gpu.splits[2].textureSource, TEXTURE_RESIDENT, "world filtering starts a separate split");
	ClearSplits();
	s_gpu.uiPhase = true;
	AddSplit(false, true, false, 0);
	CTR_TEST_CHECK_EQ(s_gpu.splits[1].textureSource, TEXTURE_BASE_ONLY, "native HUD keeps level zero");
	g_config.renderer = RENDERER_CLASSIC;
	ClearSplits();
	s_gpu.uiPhase = true;
	AddSplit(false, true, false, 0);
	CTR_TEST_CHECK_EQ(s_gpu.splits[1].textureSource, TEXTURE_LIVE, "classic HUD retains packed sampling");
	s_gpu.uiPhase = false;
	activeDrawEnv.dfe = savedDfe;
	ClearSplits();
	CTR_TEST_SECTION("semi-transparent polygons without STP texels share a split");
	activeDrawEnv.tpage = 0; // 4-bit
	for (int blend = NATIVE_CLUT_OPAQUE; blend <= NATIVE_CLUT_BLENDED; blend++)
	{
		s_clutBlend = blend;
		ClearSplits();
		for (int polygon = 0; polygon < 3; polygon++)
		{
			AddSplit(true, true, false, 0x4000);
			s_gpu.vertexIndex += 6;
		}
		CTR_TEST_CHECK_EQ(s_gpu.splitIndex, blend == NATIVE_CLUT_MIXED ? 3 : 1, "uniform palettes batch together");
		CTR_TEST_CHECK_EQ(s_gpu.splits[1].psxTexturedSemiTrans, blend == NATIVE_CLUT_MIXED, "only mixed palettes require two passes");
		CTR_TEST_CHECK_EQ(s_gpu.splits[1].blendMode, blend == NATIVE_CLUT_OPAQUE ? BM_NONE : BM_AVERAGE, "uniform STP retains blending");
	}

	CTR_TEST_SECTION("the indexed formats share a split and carry their format per vertex");
	s_clutBlend = NATIVE_CLUT_OPAQUE;
	ClearSplits();
	for (int format = TF_4_BIT; format <= TF_8_BIT; format++)
	{
		activeDrawEnv.tpage = (u16)(format << 7);
		AddSplit(false, true, false, 0x4000);
		s_gpu.vertexIndex += 3;
	}
	NativeGpu_StampVertexFormats();
	CTR_TEST_CHECK_EQ(s_gpu.splitIndex, 1, "a format change no longer splits");
	CTR_TEST_CHECK_EQ(s_gpu.vertexBuffer[0].format, TF_4_BIT, "the first polygon keeps its format");
	CTR_TEST_CHECK_EQ(s_gpu.vertexBuffer[3].format, TF_8_BIT, "the second polygon keeps its own");
	s_allowPrimitiveParsing = false;
	CTR_TEST_SECTION("overdue screen batches keep VRAM updates and skip vertex upload");
	s_gpu.splits[1].drawOnScreen = 1;
	NativeGpu_SkipScreenRaster(true);
	DrawAllSplits();
	NativeGpu_SkipScreenRaster(false);
	CTR_TEST_CHECK_EQ(s_updates, 1, "VRAM transfers still run");
	CTR_TEST_CHECK(!NativeGpu_HasPendingSplits() && !s_gpu.vertexIndex, "dropped vertices cannot leak into the next frame");
	CTR_TEST_SECTION("decoded texture regions eliminate only empty passes");
	s_testingUi = true;
	s_expectedTexture = VRAM_TEXTURE;
	for (int blend = NATIVE_CLUT_OPAQUE; blend <= NATIVE_CLUT_BLENDED; blend++)
	{
		ClearSplits();
		s_clutBlend = blend;
		GPUDrawSplit *split = &s_gpu.splits[1];
		*split = MakeSplit(512, 216, VRAM_TEXTURE);
		split->drawOnScreen = 1;
		split->textureSource = TEXTURE_RESIDENT;
		split->psxTexturedSemiTrans = true;
		split->blendMode = BM_ADD;
		s_gpu.splitIndex = 1;
		s_gpu.vertexIndex = 12;
		before = s_draws;
		DrawAllSplits();
		CTR_TEST_CHECK_EQ(s_draws - before, blend == NATIVE_CLUT_MIXED ? 2 : 1, "only mixed regions draw twice");
		CTR_TEST_CHECK_EQ(s_blend, blend == NATIVE_CLUT_OPAQUE ? BM_NONE : BM_ADD, "the remaining pass keeps its blend equation");
	}
	CTR_TEST_SECTION("neighboring triangles become compatible after texture preparation");
	for (int blend = NATIVE_CLUT_OPAQUE; blend <= NATIVE_CLUT_BLENDED; blend += 2)
	{
		ClearSplits();
		s_clutBlend = blend;
		GPUDrawSplit *first = &s_gpu.splits[1];
		*first = MakeSplit(512, 216, VRAM_TEXTURE);
		first->drawOnScreen = 1;
		first->textureSource = TEXTURE_RESIDENT;
		first->blendMode = blend == NATIVE_CLUT_OPAQUE ? BM_NONE : BM_ADD;
		first->numVerts = 3;
		GPUDrawSplit *next = &s_gpu.splits[2];
		*next = *first;
		next->startVertex += 3;
		next->psxTexturedSemiTrans = true;
		next->blendMode = BM_ADD;
		s_gpu.splitIndex = 2;
		s_gpu.vertexIndex = 12;
		before = s_draws;
		DrawAllSplits();
		CTR_TEST_CHECK_EQ(s_draws - before, 1, "two contiguous triangles issue one draw after resolving the palette");
		CTR_TEST_CHECK_EQ(s_blend, first->blendMode, "the combined draw keeps its original blend equation");
	}
	CTR_TEST_SECTION("mixed average draws combine only with dual-source blending");
	s_clutBlend = NATIVE_CLUT_MIXED;
	for (int enabled = 0; enabled <= 1; enabled++)
	{
		ClearSplits();
		s_dualSource = enabled != 0;
		GPUDrawSplit *first = &s_gpu.splits[1];
		*first = MakeSplit(512, 216, VRAM_TEXTURE);
		first->drawOnScreen = 1;
		first->textureSource = TEXTURE_RESIDENT;
		first->psxTexturedSemiTrans = true;
		first->blendMode = BM_AVERAGE;
		if (enabled)
		{
			first->numVerts = 3;
			s_gpu.splits[2] = *first;
			s_gpu.splits[2].startVertex += 3;
		}
		s_gpu.splitIndex = enabled ? 2 : 1;
		s_gpu.vertexIndex = 12;
		before = s_draws;
		DrawAllSplits();
		CTR_TEST_CHECK_EQ(s_draws - before, enabled ? 1 : 2, "adjacent averages preserve the legacy path on older GL");
		CTR_TEST_CHECK_EQ(s_blend, enabled ? BM_AVERAGE_STP : BM_AVERAGE, "only mixed averages use per-pixel weights");
		CTR_TEST_CHECK_EQ(s_semiTransPass, enabled ? NATIVE_STP_COMBINED : NATIVE_STP_ALL, "combined pass preserves filtered coverage");
	}
	CTR_TEST_SECTION("opaque and mixed STP triangles share a draw in either order");
	for (int mixed = 1; mixed <= 2; mixed++)
	{
		ClearSplits();
		for (int i = 1; i <= 2; i++)
		{
			GPUDrawSplit *split = &s_gpu.splits[i];
			*split = MakeSplit(512, 216, VRAM_TEXTURE);
			split->drawOnScreen = 1;
			split->textureSource = TEXTURE_RESIDENT;
			split->numVerts = 3;
			split->startVertex += (i - 1) * 3;
			split->psxTexturedSemiTrans = i == mixed;
			split->blendMode = i == mixed ? BM_AVERAGE : BM_NONE;
		}
		s_gpu.splitIndex = 2;
		s_gpu.vertexIndex = 12;
		s_gpu.pendingFormat = TF_8_BIT;
		before = s_draws;
		DrawAllSplits();
		CTR_TEST_CHECK_EQ(s_draws - before, 1, "opaque neighbors preserve submission order in one draw");
		CTR_TEST_CHECK_EQ(s_blend, BM_AVERAGE_STP, "mixed triangles enable dual-source blending");
		for (int j = 6; j < 12; j++)
		{
			int offset = j / 3 - 1 == mixed ? NATIVE_STP_FORMAT_OFFSET : 0;
			CTR_TEST_CHECK_EQ(s_gpu.vertexBuffer[j].format, TF_8_BIT + offset, "only mixed vertices select STP coverage");
		}
	}
	CTR_TEST_SECTION("merged level triangles retain opaque depth coverage");
	GPUDrawSplit levelBatch = MakeSplit(512, 216, VRAM_TEXTURE);
	levelBatch.drawOnScreen = 1;
	levelBatch.geometry = NATIVE_GEOMETRY_LEVEL;
	levelBatch.blendMode = BM_AVERAGE_STP;
	DrawSplit(&levelBatch);
	CTR_TEST_CHECK_EQ(s_levelPasses, 2, "one opaque and one blended pass for the entire batch");
	s_levelPasses = 0;
	levelBatch.geometry = NATIVE_GEOMETRY_MODEL;
	DrawSplit(&levelBatch);
	CTR_TEST_CHECK_EQ(s_levelPasses, 2, "mixed models also separate opaque depth writes from blending");
	CTR_TEST_CHECK_EQ(s_semiTransPass, NATIVE_STP_ALL, "level coverage does not leak to subsequent draws");
	s_dualSource = false;
	CTR_TEST_SECTION("the world is filtered before the UI");
	ClearSplits();
	s_gpu.splits[1] = MakeSplit(512, 216, VRAM_TEXTURE);
	s_gpu.splits[1].drawOnScreen = 1;
	s_gpu.splitIndex = 1;
	s_gpu.vertexIndex = 12;
	before = s_draws;
	NativeGpu_SetUiBoundary(&before, false);
	NativeGpu_BeginUi();
	CTR_TEST_CHECK(s_effectPasses == 0 && NativeGpu_HasPendingSplits(), "disabled effects leave batching intact");
	g_config.fxaa = true;
	NativeGpu_SetUiBoundary(&before, false);
	NativeGpu_BeginUi();
	CTR_TEST_CHECK_EQ(s_semiTransPass, NATIVE_STP_ALL, "ordinary draws clear the combined pass");
	CTR_TEST_CHECK(s_draws == before + 1 && s_effectPasses == 1 && s_fxaa && !s_timeStop, "FXAA follows the pending world draw");
	CTR_TEST_CHECK(s_gpu.uiPhase && !s_uiBoundary, "HUD packets follow the consumed boundary");
	NativeGpu_SetUiBoundary(&before, true);
	NativeGpu_BeginUi();
	CTR_TEST_CHECK(s_effectPasses == 2 && s_fxaa && s_timeStop && s_draws == before + 1, "an already flushed world receives both effects once");
	g_config.fxaa = false;
	NativeGpu_SetUiBoundary(&before, true);
	NativeGpu_BeginUi();
	CTR_TEST_CHECK(s_effectPasses == 3 && !s_fxaa && s_timeStop, "the palette works independently of FXAA");
	return CtrTest_Summary();
}
