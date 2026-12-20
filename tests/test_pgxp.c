// Pins the sub-pixel vertex precision contract in platform/native_pgxp.c.
//
// The suite compiles the module into its own translation unit, because every
// guarantee worth testing lives in the file-static shadow tables rather than in
// the public API: an address-keyed lookup with no way to reset it between cases
// would test nothing.
//
// What is deliberately NOT asserted here: whether a real race looks right. A
// seam appears when a shared vertex comes back precise in one polygon and retail
// in its neighbour, which depends on copy paths in the level overlay, not on
// anything expressible below. This suite pins the invariants that make those
// copy paths correct; the visual check still has to happen in the game.
//
// Run it through CTest (`ctest -R test_pgxp`), from the Run menu in CLion, or
// build the `test_pgxp` target and run the binary directly.

#include <shared/ctr_test.h>
#include <common.h>

#include <math.h>

#include <macros.h>
#include <platform/config/native_config.h>
#include <platform/native_pgxp.h>
#include <platform/native_renderer_types.h>

#include <psx/libgpu.h>

// native_pgxp.c only reads the mode, so a default instance is enough; the real
// one is defined in native_config.c.
NativeConfig g_config;
struct sData sdata_static;

#include "platform/native_pgxp.c"
#include "game/RenderBucket/RenderBucket_ModelProjection.h"

static u32 PackSxy(int x, int y)
{
	return (u16)x | ((u32)(u16)y << 16);
}

// Every case starts from a retired generation so a leftover entry from the
// previous case can never be mistaken for a live one.
static void Reset(void)
{
	g_config.renderer = PGXP_MODE_OFF;
	NativePgxp_EndFrame();
	NativePgxp_SetPrimRegion(0, NULL, 0);
	NativePgxp_SetPrimRegion(1, NULL, 0);
}

// === Mode ladder ===

static void TestModeLadder(void)
{
	g_config.renderer = RENDERER_NATIVE;
	CTR_TEST_CHECK_EQ(NativePgxp_Mode(), PGXP_MODE_OFF, "Native bypasses packet tracking");
	CTR_TEST_CHECK(NativeProjection_Enabled() && NativeProjection_Perspective(), "Native projects precise textured vertices");
	NativeProjection_ProjectAt(0, 1.25f, 2, 3, 0);
	NativeProjection_SaveView();
	NativeProjection_ProjectAt(0, 7, 8, 9, 0);
	NativeProjection_RestoreView();
	CTR_TEST_CHECK(NativeProjection_Read(0).x == 1.25f, "Native redraw restores confirmed projection");
	NativeProjection_Reset();
	CTR_TEST_CHECK(!s_sample && !NativeProjection_Read(0).w, "Native frame reset needs no PGXP sample");
	CTR_TEST_SECTION("mode ladder: an out-of-range config.ini value falls back to Off");

	// NativeConfig_Load parses an unrecognised enum name with atoi, so
	// config.ini can hold anything the user typed.
	g_config.renderer = PGXP_MODE_OFF;
	CTR_TEST_CHECK_EQ(NativePgxp_Mode(), PGXP_MODE_OFF, "Off stays Off");
	CTR_TEST_CHECK(!NATIVE_PGXP_ACTIVE(), "Off is inactive");

	g_config.renderer = PGXP_MODE_GEOMETRY;
	CTR_TEST_CHECK_EQ(NativePgxp_Mode(), PGXP_MODE_GEOMETRY, "Geometry survives");
	CTR_TEST_CHECK(NATIVE_PGXP_ACTIVE(), "Geometry is active");
	CTR_TEST_CHECK(NATIVE_PGXP_GEOMETRY_ACTIVE(), "Geometry implies precise positions");
	CTR_TEST_CHECK(!NATIVE_PGXP_TEXTURES_ACTIVE(), "Geometry keeps retail affine textures");

	g_config.renderer = PGXP_MODE_PERSPECTIVE;
	CTR_TEST_CHECK(NATIVE_PGXP_ACTIVE(), "Perspective is active");
	CTR_TEST_CHECK(NATIVE_PGXP_GEOMETRY_ACTIVE(), "Perspective implies precise positions");
	CTR_TEST_CHECK(NATIVE_PGXP_TEXTURES_ACTIVE(), "Perspective implies perspective-correct textures");

	// Geometry and Perspective must agree about positions: the two differ only
	// in whether a depth divisor reaches the vertex.
	g_config.renderer = PGXP_MODE_GEOMETRY;
	CTR_TEST_CHECK(NATIVE_PGXP_GEOMETRY_ACTIVE() && !NATIVE_PGXP_TEXTURES_ACTIVE(), "Geometry: positions only");
	g_config.renderer = PGXP_MODE_PERSPECTIVE;
	CTR_TEST_CHECK(NATIVE_PGXP_GEOMETRY_ACTIVE() && NATIVE_PGXP_TEXTURES_ACTIVE(), "Perspective: positions and textures");

	g_config.renderer = 99;
	CTR_TEST_CHECK_EQ(NativePgxp_Mode(), PGXP_MODE_OFF, "hand-edited 99 falls back to Off");
	CTR_TEST_CHECK(!NATIVE_PGXP_ACTIVE(), "hand-edited 99 is inactive");
	g_config.renderer = -1;
	CTR_TEST_CHECK_EQ(NativePgxp_Mode(), PGXP_MODE_OFF, "hand-edited -1 falls back to Off");

	Reset();
}

// === Shadow round trip ===

static void TestShadowRoundTrip(void)
{
	CTR_TEST_SECTION("shadow: a bound address returns its vertex, and only for the integer it holds");

	const u32 sxy = PackSxy(100, 200);
	VERTTYPE word[2];
	s16 buffer[4];
	NativePgxpVertex found = {0};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	// Address is inside no registered region, so this exercises the cache path.
	word[0] = (VERTTYPE)100;
	word[1] = (VERTTYPE)200;
	NativeProjection_Project(100.4f, 200.6f, 900.0f, sxy);
	NativePgxp_StoreGteSXY(word, 14, sxy);

	CTR_TEST_CHECK(NativePgxp_Lookup(word, sxy, &found) == 1, "a bound address resolves");
	// Expect the value the float actually holds, not the decimal literal.
	CTR_TEST_CHECK_NEAR(found.x, (double)(float)100.4, "x survives the round trip");
	CTR_TEST_CHECK_NEAR(found.y, (double)(float)200.6, "y survives the round trip");
	CTR_TEST_CHECK_NEAR(found.w, 900.0, "the depth divisor survives the round trip");

	// This is the guard that makes the whole scheme safe: a lookup is keyed by
	// address AND value, so a packet word that has since been overwritten with
	// a different vertex cannot pick up the old precision.
	CTR_TEST_CHECK(NativePgxp_Lookup(word, PackSxy(101, 200), &found) == 0, "a different integer does not resolve");
	CTR_TEST_CHECK(NativePgxp_Lookup(word, PackSxy(100, 201), &found) == 0, "a moved y does not resolve");

	// An address nobody bound must not resolve, however plausible its integer.
	CTR_TEST_CHECK(NativePgxp_Lookup(buffer, sxy, &found) == 0, "an unbound address does not resolve");

	Reset();
}

static void TestShadowGeneration(void)
{
	CTR_TEST_SECTION("shadow: nothing survives a frame boundary");

	const u32 sxy = PackSxy(50, 60);
	VERTTYPE word[2];
	NativePgxpVertex found = {0};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	word[0] = (VERTTYPE)50;
	word[1] = (VERTTYPE)60;

	NativeProjection_Project(50.5f, 60.5f, 800.0f, sxy);
	NativePgxp_StoreGteSXY(word, 14, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(word, sxy, &found) == 1, "bound within the frame");

	// The GPU parses this frame's packets before the next frame starts building
	// one, so the OT being consumed is the retire point.
	NativePgxp_EndFrame();
	CTR_TEST_CHECK(NativePgxp_Lookup(word, sxy, &found) == 0, "EndFrame retires the binding");
	NativePgxp_EndFrame();
	CTR_TEST_CHECK(NativePgxp_Lookup(word, sxy, &found) == 0, "a second EndFrame does not resurrect it");

	Reset();
}

static void TestSampleIsolation(void)
{
	static u32 live[16], sample[16];
	const u32 sxy = PackSxy(11, 22);
	NativePgxpVertex found;
	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	NativePgxp_SetPrimRegion(0, live, sizeof(live));
	NativeProjection_Project(11.5f, 22.5f, 700.0f, sxy);
	NativePgxp_StoreGteSXY(live, 14, sxy);
	static u32 keys[32768];
	u32 *collision = NULL;
	for (size_t i = 1; i < len(keys); i++)
	{
		if (NativePgxp_CacheSlot(keys, false) == NativePgxp_CacheSlot(&keys[i], false))
		{
			collision = &keys[i];
			break;
		}
	}
	CTR_TEST_CHECK(collision != NULL, "fixture has a direct-map collision");
	const s16 vector[3] = {1, 2, 3};
	const float precise[3] = {1.5f, 2, 3};
	float out[3];
	NativePgxp_SetPosition(keys, vector, precise);
	NativePgxp_SetShadow(keys, (NativePgxpVertex){.value = sxy, .x = 11.5f});
	for (int i = 0; i < 3; i++)
	{
		if (i == 2)
		{
			s_pgxpRegions[NATIVE_PGXP_SAMPLE_REGION].generation = UINT32_MAX;
			s_pgxpRegions[NATIVE_PGXP_SAMPLE_REGION].slots[0].generation = 1;
		}
		CTR_TEST_CHECK(NativePgxp_BeginSample(sample, sizeof(sample)), "sample region available");
		CTR_TEST_CHECK(NativePgxp_FindShadow(keys, sxy) && NativePgxp_GetPosition(keys, vector, out),
		               "each sample starts with the live vertex and position");
		NativePgxp_ClearPosition(keys);
		NativePgxp_SetShadow(collision, (NativePgxpVertex){.value = sxy, .x = 99});
		CTR_TEST_CHECK(!NativePgxp_FindShadow(keys, sxy) && !NativePgxp_GetPosition(keys, vector, out),
		               "sample collisions and clears hide live entries locally");
		NativePgxp_ClearShadow(collision);
		CTR_TEST_CHECK(!NativePgxp_FindShadow(collision, sxy), "clearing a sample entry leaves it invalid");
		CTR_TEST_CHECK(!NativePgxp_Lookup(sample, sxy, &found), "reused sample arena has no stale binding");
		NativeProjection_Project(11.25f, 22.25f, 500.0f, sxy);
		NativePgxp_StoreGteSXY(sample, 14, sxy);
		CTR_TEST_CHECK(NativePgxp_Lookup(sample, sxy, &found) && found.x == 11.25f, "sample uses independent precision");
		NativePgxp_EndSample();
		NativePgxp_StoreGteSXY(live + 1, 14, sxy);
		CTR_TEST_CHECK(NativePgxp_Lookup(live + 1, sxy, &found) && found.x == 11.5f, "canonical FIFO restored");
		CTR_TEST_CHECK(NativePgxp_Lookup(live, sxy, &found) && found.x == 11.5f, "live primitive retained");
	}
	NativePgxp_ReleaseSample();
	NativePgxp_SetPrimRegion(0, NULL, 0);
	Reset();
}

static void TestPrimRegions(void)
{
	CTR_TEST_SECTION("primitive memory: registered ranges resolve, and a moved range is re-registered");

	static u32 region0[64];
	static u32 region1[64];
	const u32 sxy = PackSxy(11, 22);
	NativePgxpVertex found = {0};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	// Without registration the packet word falls to the cache path, which still
	// works; registration only avoids hashing on the hot path.
	NativePgxp_EndFrame();
	NativeProjection_Project(11.5f, 22.5f, 700.0f, sxy);
	NativePgxp_StoreGteSXY(&region0[4], 14, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(&region0[4], sxy, &found) == 1, "an unregistered range still resolves via the cache");

	// Registering must not lose the binding.
	NativePgxp_SetPrimRegion(0, region0, sizeof(region0));
	NativePgxp_SetPrimRegion(1, region1, sizeof(region1));
	NativeProjection_Project(11.5f, 22.5f, 700.0f, sxy);
	NativePgxp_StoreGteSXY(&region0[8], 14, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(&region0[8], sxy, &found) == 1, "a registered range resolves");
	CTR_TEST_CHECK_NEAR(found.x, 11.5, "the registered range returns the right vertex");

	// Re-registering the same range is a no-op and must not drop live entries.
	NativePgxp_SetPrimRegion(0, region0, sizeof(region0));
	NativeProjection_Project(11.5f, 22.5f, 700.0f, sxy);
	NativePgxp_StoreGteSXY(&region0[12], 14, sxy);
	NativePgxp_SetPrimRegion(0, region0, sizeof(region0));
	CTR_TEST_CHECK(NativePgxp_Lookup(&region0[12], sxy, &found) == 1, "re-registering the same range keeps the binding");

	// MEMPACK hands primitive memory back at a new address on every level load.
	// A stale region would point at memory the game has handed back.
	static u32 moved[64];
	NativePgxp_SetPrimRegion(0, moved, sizeof(moved));
	NativePgxp_EndFrame();
	NativeProjection_Project(11.5f, 22.5f, 700.0f, sxy);
	NativePgxp_StoreGteSXY(&moved[4], 14, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(&moved[4], sxy, &found) == 1, "the re-registered range resolves");

	// An out-of-range index is ignored rather than writing past the table.
	NativePgxp_SetPrimRegion(NATIVE_PGXP_PRIM_REGION_COUNT, region0, sizeof(region0));
	NativePgxp_SetPrimRegion(-1, region0, sizeof(region0));
	CTR_TEST_CHECK(1, "out-of-range region indices are ignored");

	Reset();
}

static void TestRendererSwitch(void)
{
	CTR_TEST_SECTION("PGXP shadow tables follow the active renderer");
	static u32 first[16], second[32], moved[64], sample[16];
	Reset();
	g_config.renderer = RENDERER_NATIVE;
	struct DB buffers[2] = {0};
	buffers[0].primMem.start = first;
	buffers[0].primMem.capacityBytes = sizeof(first);
	buffers[1].primMem.start = second;
	buffers[1].primMem.capacityBytes = sizeof(second);
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(!s_pgxpRegions[0].start && !s_pgxpRegions[1].start, "native retains no arena addresses");

	g_config.renderer = RENDERER_PGXP_PERSPECTIVE;
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(NativePgxp_PrimSlot(first, NULL) && NativePgxp_PrimSlot(&second[31], NULL), "both live buffers become tracked");
	CTR_TEST_CHECK(NativePgxp_BeginSample(sample, sizeof(sample)), "sample arena becomes tracked");
	NativePgxp_EndSample();
	NativePgxpPrimSlot *slots = s_pgxpRegions[0].slots;
	g_config.renderer = RENDERER_PGXP_GEOMETRY;
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(slots == s_pgxpRegions[0].slots && NativePgxp_PrimSlot(sample, NULL), "PGXP modes share the existing allocations");

	g_config.renderer = RENDERER_NATIVE;
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(!s_pgxpRegions[0].slots && !s_pgxpRegions[1].slots && !s_pgxpRegions[NATIVE_PGXP_SAMPLE_REGION].slots &&
	               !s_sampleBackup, "returning to native frees live and sampled shadows");
	buffers[0].primMem.start = moved;
	buffers[0].primMem.capacityBytes = sizeof(moved);
	CTR_TEST_CHECK(!s_pgxpRegions[0].start && !s_pgxpRegions[1].start, "leaving PGXP forgets both buffers");
	g_config.renderer = RENDERER_PGXP_GEOMETRY;
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(!NativePgxp_PrimSlot(first, NULL) && NativePgxp_PrimSlot(&moved[63], NULL), "reactivation uses the new level range");
	g_config.renderer = RENDERER_CLASSIC;
	NativePgxp_BindDrawBuffers(buffers);
	CTR_TEST_CHECK(!s_pgxpRegions[0].slots && !s_pgxpRegions[1].slots, "classic also releases both buffers");
	NativePgxp_Shutdown();
	CTR_TEST_CHECK(!s_pgxpRegions[0].start && !s_pgxpRegions[1].start, "shutdown forgets the registered ranges");
}

// === Copy propagation ===

static void TestCopyXY(void)
{
	CTR_TEST_SECTION("copies: a vertex read out of another buffer keeps its precision");

	const u32 sxy = PackSxy(70, 80);
	s16 from[4];
	s16 to[4];
	NativePgxpVertex found = {0};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	from[0] = 70;
	from[1] = 80;
	to[0] = 70;
	to[1] = 80;

	NativeProjection_Project(70.25f, 80.75f, 640.0f, sxy);
	NativePgxp_StoreGteSXY(from, 14, sxy);
	NativePgxp_CopyXY(to, from, sxy);

	CTR_TEST_CHECK(NativePgxp_Lookup(to, sxy, &found) == 1, "the copy resolves");
	CTR_TEST_CHECK_NEAR(found.x, 70.25, "the copy keeps x");
	CTR_TEST_CHECK_NEAR(found.y, 80.75, "the copy keeps y");

	// Copying from an address that holds nothing must not invent a vertex.
	NativePgxp_CopyXY(to, from, PackSxy(71, 80));
	CTR_TEST_CHECK(NativePgxp_Lookup(to, PackSxy(71, 80), &found) == 0, "copying a mismatched integer binds nothing");

	Reset();
}

static void TestWorldPhaseGate(void)
{
	CTR_TEST_SECTION("world phase: HUD quads cannot inherit a world vertex that shares their integer");

	const u32 sxy = PackSxy(120, 140);
	VERTTYPE hud[2];
	NativePgxpVertex found = {0};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	hud[0] = (VERTTYPE)120;
	hud[1] = (VERTTYPE)140;

	NativeProjection_Project(120.3f, 140.9f, 500.0f, sxy);

	// Outside the world phase the HUD writes its own screen coordinates, which
	// must not be mistaken for the world vertex that shares their integer.
	NativePgxp_GteReadSXY(14, sxy); // the MFC2 read that precedes every store
	NativePgxp_BindWrittenXY(hud, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(hud, sxy, &found) == 0, "a HUD quad binds no world precision");

	// EndFrame resets the phase, which is what stops a stale world-phase from
	// leaking into the next frame's menu drawing.
	NativePgxp_SetWorldPhase(1);
	NativeProjection_Project(120.3f, 140.9f, 500.0f, sxy);
	NativePgxp_GteReadSXY(14, sxy);
	NativePgxp_BindWrittenXY(hud, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(hud, sxy, &found) == 1, "inside the world phase it binds");

	NativePgxp_EndFrame();
	NativeProjection_Project(120.3f, 140.9f, 500.0f, sxy);
	NativePgxp_GteReadSXY(14, sxy);
	NativePgxp_BindWrittenXY(hud, sxy);
	CTR_TEST_CHECK(NativePgxp_Lookup(hud, sxy, &found) == 0, "the next frame starts outside the world phase");

	Reset();
}

// === FIFO ===

static void TestFifo(void)
{
	CTR_TEST_SECTION("SXY FIFO: the three projected vertices stay addressable after being reloaded");

	const u32 a = PackSxy(1, 2);
	const u32 b = PackSxy(3, 4);
	const u32 c = PackSxy(5, 6);
	const NativePgxpVertex *v;

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	// Game code saves and restores SXY registers around helper calls and reloads
	// them from memory to continue a strip, so a projected vertex has to survive
	// an MTC2 of the same integer.
	NativeProjection_Project(1.5f, 2.5f, 100.0f, a);
	NativeProjection_Project(3.5f, 4.5f, 200.0f, b);
	NativeProjection_Project(5.5f, 6.5f, 300.0f, c);

	v = NativeProjection_FifoMatch(12, a);
	CTR_TEST_CHECK(v != NULL, "the first vertex is in SXY0");
	CTR_TEST_CHECK_NEAR(v != NULL ? v->x : 0.0, 1.5, "SXY0 holds the first projection");

	v = NativeProjection_FifoMatch(14, c);
	CTR_TEST_CHECK(v != NULL, "the third vertex is in SXY2");
	CTR_TEST_CHECK_NEAR(v != NULL ? v->w : 0.0, 300.0, "SXY2 carries the newest depth");

	// A reload with the matching integer recovers the vertex.
	NativePgxp_GteWriteSXY(12, a);
	v = NativeProjection_FifoMatch(12, a);
	CTR_TEST_CHECK(v != NULL, "MTC2 of a known SXY recovers it");

	// A different integer must not.
	NativePgxp_GteWriteSXY(13, PackSxy(99, 99));
	CTR_TEST_CHECK(NativeProjection_FifoMatch(13, PackSxy(99, 99)) == NULL, "MTC2 of an unknown SXY binds nothing");

	// GteLoadSXY is the reverse direction: a register loaded from a bound
	// address picks the precise vertex up again, which is what the clip record
	// needs when it reloads SXY to run NCLIP.
	VERTTYPE word[2];
	word[0] = (VERTTYPE)1;
	word[1] = (VERTTYPE)2;
	NativeProjection_Project(1.5f, 2.5f, 100.0f, a);
	NativePgxp_StoreGteSXY(word, 14, a);
	// Shift the FIFO off the projection without retiring the binding.
	NativeProjection_Project(7.0f, 7.0f, 1.0f, PackSxy(7, 7));
	NativeProjection_Project(8.0f, 8.0f, 1.0f, PackSxy(8, 8));
	NativeProjection_Project(9.0f, 9.0f, 1.0f, PackSxy(9, 9));
	CTR_TEST_CHECK(NativeProjection_FifoMatch(12, a) == NULL, "the projection has left the FIFO");
	NativePgxp_GteLoadSXY(12, word, a);
	CTR_TEST_CHECK(NativeProjection_FifoMatch(12, a) != NULL, "GteLoadSXY rebinds from the packet address");
	// Reloading an address that holds nothing must not bind anything.
	NativePgxp_GteLoadSXY(13, word, PackSxy(55, 66));
	CTR_TEST_CHECK(NativeProjection_FifoMatch(13, PackSxy(55, 66)) == NULL, "GteLoadSXY of an unknown integer binds nothing");

	Reset();
}

// === CPU-side positions ===

static void TestPositions(void)
{
	CTR_TEST_SECTION("positions: an exact vertex is trusted only while its triplet still matches");

	s16 vector[3] = {300, -400, 500};
	float exact[3] = {300.25f, -399.75f, 500.5f};
	float out[3];
	float outB[3];
	s16 copyDst[3] = {300, -400, 500};
	s16 copySrc[3] = {300, -400, 500};

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	NativePgxp_SetPosition(vector, vector, exact);
	CTR_TEST_CHECK(NativePgxp_GetPosition(vector, vector, out) == 1, "a registered position resolves");
	CTR_TEST_CHECK_NEAR(out[0], 300.25, "x survives");
	CTR_TEST_CHECK_NEAR(out[1], -399.75, "y survives");
	CTR_TEST_CHECK_NEAR(out[2], 500.5, "z survives");

	// The scratchpad slots are reused constantly, so the stored integers are
	// what say the exact value still describes the vertex at that address.
	vector[1] = -401;
	CTR_TEST_CHECK(NativePgxp_GetPosition(vector, vector, out) == 0, "a moved triplet rejects the position");
	CTR_TEST_CHECK_NEAR(out[1], -401.0, "the fallback is the integer it was handed");
	vector[1] = -400;

	NativePgxp_ClearPosition(vector);
	CTR_TEST_CHECK(NativePgxp_GetPosition(vector, vector, out) == 0, "a cleared slot rejects the position");

	// Copying to another slot is how subdivision propagates an exact midpoint;
	// without it the copy falls back to retail and the shared edge splits.
	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	NativePgxp_SetPosition(copySrc, copySrc, exact);
	NativePgxp_CopyPosition(copyDst, copySrc, copySrc);
	CTR_TEST_CHECK(NativePgxp_GetPosition(copyDst, copyDst, out) == 1, "the copy resolves");
	CTR_TEST_CHECK_NEAR(out[0], 300.25, "the copy keeps x");

	// Copying from a slot with nothing in it must not invent one.
	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	NativePgxp_CopyPosition(copyDst, copySrc, copySrc);
	CTR_TEST_CHECK(NativePgxp_GetPosition(copyDst, copyDst, outB) == 0, "copying from an empty slot binds nothing");

	// Copying a slot onto itself is a no-op, not a clear.
	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	NativePgxp_SetPosition(copySrc, copySrc, exact);
	NativePgxp_CopyPosition(copySrc, copySrc, copySrc);
	CTR_TEST_CHECK(NativePgxp_GetPosition(copySrc, copySrc, outB) == 1, "a self-copy keeps the position");

	Reset();
}

static void TestPositionGeneration(void)
{
	CTR_TEST_SECTION("positions: a position does not survive the frame it was computed in");

	s16 vector[3] = {1, 2, 3};
	float exact[3] = {1.5f, 2.5f, 3.5f};
	float out[3];

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	NativePgxp_SetPosition(vector, vector, exact);
	CTR_TEST_CHECK(NativePgxp_GetPosition(vector, vector, out) == 1, "resolved within the frame");

	NativePgxp_EndFrame();
	CTR_TEST_CHECK(NativePgxp_GetPosition(vector, vector, out) == 0, "EndFrame retires the position");

	Reset();
}

// === GTE input vectors ===

static void TestGteInput(void)
{
	CTR_TEST_SECTION("GTE input: the exact vector is dropped as soon as the register is reloaded");

	s16 vector[3] = {100, 200, 300};
	float exact[3] = {100.5f, 199.5f, 300.25f};
	double out[3];

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	NativeProjection_SetInput(0, vector, exact);
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 100, 200, 300, out) == 1, "a matching vector resolves");
	CTR_TEST_CHECK_NEAR(out[2], 300.25, "z survives");

	// Loading a vector register drops whatever exact value it held, so an
	// invalidation on write is what stops a scratch slot reused for a different
	// vertex from inheriting the previous one's position.
	NativeProjection_InvalidateInput(0);
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 100, 200, 300, out) == 0, "an invalidated slot does not resolve");

	// Each vector register is two GTE data registers: 0/1 are V0, 2/3 are V1 and
	// 4/5 are V2, so writing either half must drop that vector's exact value.
	NativeProjection_SetInput(0, vector, exact);
	NativeProjection_InvalidateInput(1);
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 100, 200, 300, out) == 0, "the second half of V0 invalidates V0");

	NativeProjection_SetInput(1, vector, exact);
	NativeProjection_InvalidateInput(2);
	CTR_TEST_CHECK(NativeProjection_GetInput(1, 100, 200, 300, out) == 0, "the first half of V1 invalidates V1");

	NativeProjection_SetInput(2, vector, exact);
	NativeProjection_InvalidateInput(5);
	CTR_TEST_CHECK(NativeProjection_GetInput(2, 100, 200, 300, out) == 0, "the second half of V2 invalidates V2");

	// Registers outside 0..5 carry no vector, so they must not disturb one.
	NativeProjection_SetInput(2, vector, exact);
	NativeProjection_InvalidateInput(6);
	CTR_TEST_CHECK(NativeProjection_GetInput(2, 100, 200, 300, out) == 1, "an unrelated register leaves V2 alone");
	CTR_TEST_CHECK(NativeProjection_GetInput(3, 100, 200, 300, out) == 0, "an out-of-range slot never resolves");
	NativeProjection_SetInput(9, vector, exact);
	NativeProjection_InvalidateInput(9);
	CTR_TEST_CHECK(1, "an out-of-range set is ignored");

	// Mismatched integers must not resolve even while the slot is valid.
	NativeProjection_SetInput(0, vector, exact);
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 100, 200, 301, out) == 0, "a different integer does not resolve");
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 101, 200, 300, out) == 0, "a moved x does not resolve");

	// The frame boundary retires them too.
	NativePgxp_EndFrame();
	CTR_TEST_CHECK(NativeProjection_GetInput(0, 100, 200, 300, out) == 0, "EndFrame retires the input");

	Reset();
}

// === Winding ===

// Retail NCLIP, as the GTE computes it on the integer SXY it stored.
static s64 RetailNclip(int x0, int y0, int x1, int y1, int x2, int y2)
{
	return (s64)((s64)x0 * y1) + (s64)((s64)x1 * y2) + (s64)((s64)x2 * y0) - (s64)((s64)x0 * y2) - (s64)((s64)x1 * y0) -
	       (s64)((s64)x2 * y1);
}

static void TestNclipAgreement(void)
{
	CTR_TEST_SECTION("winding: precise winding must agree with retail on any polygon that is not a sliver");

	// The culling decision in the level overlay is the sign of NCLIP, so a
	// disagreement culls a polygon retail draws and shows as a hole. The
	// sub-pixel residual can only move the cross product by roughly the
	// coordinate magnitude, so a well-conditioned triangle is far outside that
	// band and must never flip.
	int flips = 0;
	int tested = 0;

	for (int w = 8; w <= 40; w += 8)
	{
		for (int h = 8; h <= 40; h += 8)
		{
			for (int ox = 0; ox < 24; ox += 4)
			{
				for (int oy = 0; oy < 24; oy += 4)
				{
					const int x0 = 100 + ox;
					const int y0 = 200 + oy;
					const int x1 = x0 + w;
					const int y1 = y0;
					const int x2 = x0;
					const int y2 = y0 + h;
					const s64 retail = RetailNclip(x0, y0, x1, y1, x2, y2);

					// Sweep the full sub-pixel residual range for each corner.
					for (int a = 0; a < 4; a++)
					{
						for (int b = 0; b < 4; b++)
						{
							for (int c = 0; c < 4; c++)
							{
								const double ra = (a + 1) * 0.25;
								const double rb = (b + 1) * 0.25;
								const double rc = (c + 1) * 0.25;
								s64 precise = 0;

								Reset();
								g_config.renderer = PGXP_MODE_GEOMETRY;
								NativeProjection_Project(x0 + ra, y0 + rb, 500.0, PackSxy(x0, y0));
								NativeProjection_Project(x1 + rb, y1 + rc, 500.0, PackSxy(x1, y1));
								NativeProjection_Project(x2 + rc, y2 + ra, 500.0, PackSxy(x2, y2));

								CTR_TEST_CHECK(NativeProjection_Nclip(PackSxy(x0, y0), PackSxy(x1, y1), PackSxy(x2, y2), &precise) == 1,
										               "the winding resolves from the FIFO");
								tested++;
								if ((retail < 0) != (precise < 0))
								{
									flips++;
								}
							}
						}
					}
				}
			}
		}
	}

	CTR_TEST_CHECK(tested > 0, "the sweep exercised the winding path");
	CTR_TEST_CHECK_EQ(flips, 0, "no well-conditioned triangle flips its winding sign");
	Reset();
}

static void TestNclipAreaLimits(void)
{
	Reset();
	g_config.renderer = RENDERER_NATIVE;
	static const struct { float width, height; s64 expected; } cases[] = {
		{1, 0.0625f, 0}, {1, 0.125f, 1}, {1, -0.125f, -1}, {2, -1.75f, -3},
		{65536, 32768, 2147483648LL}, {65536, -32769, -2147549184LL},
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		NativeProjection_Project(0, 0, 1, 0);
		NativeProjection_Project(cases[i].width, 0, 1, 1);
		NativeProjection_Project(0, cases[i].height, 1, 2);
		s64 area;
		CTR_TEST_CHECK(NativeProjection_Nclip(0, 1, 2, &area) && area == cases[i].expected, "fractional and wide winding");
	}
	Reset();
}

static void TestNclipUnknownVertices(void)
{
	CTR_TEST_SECTION("winding: an unresolved corner falls back to retail rather than guessing");

	const u32 sxy0 = PackSxy(10, 10);
	s64 out = 12345;

	Reset();
	g_config.renderer = PGXP_MODE_GEOMETRY;

	// Only two of three corners are known, so the third would have to be
	// invented. Guessing would cull on a position nobody drew.
	NativeProjection_Project(10.5f, 10.5f, 500.0f, sxy0);
	NativeProjection_Project(11.5f, 10.5f, 500.0f, PackSxy(11, 10));
	NativeProjection_Project(10.5f, 11.5f, 500.0f, PackSxy(10, 11));

	CTR_TEST_CHECK(NativeProjection_Nclip(sxy0, PackSxy(11, 10), PackSxy(77, 88), &out) == 0, "an unknown corner declines the winding");
	CTR_TEST_CHECK_EQ(out, 12345, "the caller's value is untouched");

	Reset();
}

// === Vertex layout ===

static void TestVertexLayout(void)
{
	CTR_TEST_SECTION("vertex layout: the float attributes stay 4-byte aligned for the GL upload");

	// The vertex buffer is uploaded with glVertexAttribPointer and a
	// sizeof(GrVertex) stride, so the float fields must not straddle a 4-byte
	// boundary and the struct must not gain padding the stride does not cover.
	CTR_TEST_CHECK_EQ(sizeof(GrVertex), 32, "the vertex is 32 bytes");
	CTR_TEST_CHECK_EQ(offsetof(GrVertex, u), 16, "texcoords follow position and page/clut");
	CTR_TEST_CHECK_EQ(offsetof(GrVertex, page), 12, "page sits after the float position");

	// w is the perspective divisor; leaving it at 0 is what keeps an affine
	// polygon affine, because the shader only scales clip w when w > 0.
	GrVertex vertex;
	memset(&vertex, 0, sizeof(vertex));
	CTR_TEST_CHECK_EQ((int)(vertex.w == 0.0f), 1, "a zeroed vertex has no perspective divisor");
}

static void TestInstanceTranslationScaling(void)
{
	CTR_TEST_SECTION("issue #83: instance PGXP translation matches retail across depth thresholds");
	static const struct
	{
		int depth;
		int retailDepth;
	} cases[] = {
		{512, 2048}, {1023, 4092}, {1024, 4096}, {2048, 8192},
		{4095, 16380}, {4096, 4096}, {4097, 4097}, {8192, 8192},
	};
	static const u32 flags[] = {0, DRAW_HUGE, SCREENSPACE_INSTANCE, DRAW_HUGE | SCREENSPACE_INSTANCE};

	for (int mode = PGXP_MODE_GEOMETRY; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		for (size_t f = 0; f < len(flags); f++)
		{
			for (size_t c = 0; c < len(cases); c++)
			{
				Reset();
				g_config.renderer = mode;
				struct PushBuffer pb = {0};
				struct Instance inst = {0};
				struct InstDrawPerPlayer idpp = {0};
				pb.matrix_ViewProj.m[0][0] = 4096;
				pb.matrix_ViewProj.m[1][1] = 4096;
				pb.matrix_ViewProj.m[2][2] = 4096;
				pb.pos.x = 7;
				pb.pos.y = -11;
				pb.pos.z = 13;
				inst.flags = flags[f];
				const int original[3] = {64, -32, cases[c].depth};
				const int camera[3] = {pb.pos.x, pb.pos.y, pb.pos.z};
				const double scale = (double)cases[c].retailDepth / cases[c].depth;
				for (int axis = 0; axis < 3; axis++)
				{
					inst.matrix.t[axis] = original[axis] + ((flags[f] & SCREENSPACE_INSTANCE) ? 0 : camera[axis]);
					idpp.mvp.t[axis] = (int)(original[axis] * scale);
					if (flags[f] & DRAW_HUGE)
					{
						idpp.mvp.t[axis] >>= 2;
					}
				}

				// Before the fix this tested the already-scaled retailDepth, losing
				// the near factor in [1024, 4095] and applying it twice for far DRAW_HUGE.
				struct RenderPose pose = RenderPose_Capture(&inst);
				pose.translationFraction[0] = FP_ONE / 2;
				double queued[3];
				RenderBucket_StoreMvpTranslationPrecise(&pb, &pose, &idpp, cases[c].depth, NULL, queued);
				const double identity[9] = {4096, 0, 0, 0, 4096, 0, 0, 0, 4096};
				idpp.mvp.m[0][0] ^= 1;
				RenderBucket_StoreMvpRotationPrecise(&idpp, identity, queued);
				NativeProjection_LoadTransform(&idpp.mvp, &idpp.mvp.m[0][0], idpp.mvp.t, 4);
				double rotation[9], translation[3];
				NativePgxp_GetTransform(&idpp.mvp, &idpp.mvp.m[0][0], idpp.mvp.t, rotation, translation);
				const double zero[3] = {0, 0, 0};
				double transformed[3];
				NativeProjection_Transform(0, 0, identity, zero, zero, transformed);
				for (int axis = 0; axis < 3; axis++)
				{
					const double residual = axis == 0 ? 0.5 : 0.0;
					const double expected = (original[axis] + residual) * scale * ((flags[f] & DRAW_HUGE) ? 0.25 : 1.0);
					CTR_TEST_CHECK_NEAR(translation[axis], expected, "stored PGXP translation uses the original depth's scale");
					CTR_TEST_CHECK_NEAR(transformed[axis] / 4096.0, expected, "live GTE translation uses the same scale as the stored transform");
				}
			}
		}
	}
	Reset();
}

static void TestRelativeMotion(void)
{
	const double view[9] = {FP_ONE, 0, 0, 0, FP_ONE, 0, 0, 0, FP_ONE};
	const s32 position[3] = {17, -25, 1000};
	const s16 camera[3] = {7, -16, 500};
	const float precise[3] = {7.25f, -15.75f, 500.5f};
	const s16 fraction[3] = {FP_ONE / 4, -3 * FP_ONE / 4, FP_ONE / 2};
	double relative[3];
	NativeProjection_ModelViewTranslation(view, position, fraction, camera, precise, relative);
	CTR_TEST_CHECK_NEAR(relative[0], 10.0, "positive camera and kart motion cancel");
	CTR_TEST_CHECK_NEAR(relative[1], -10.0, "opposite rounding directions preserve relative position");
	CTR_TEST_CHECK_NEAR(relative[2], 500.0, "constant camera distance at the midpoint");
}

int main(void)
{
	TestRelativeMotion();
	CTR_TEST_SECTION("sub-pixel vertex precision");
	printf("  GrVertex=%zu bytes, mode default=%d\n", sizeof(GrVertex), PGXP_MODE_OFF);

	TestModeLadder();
	TestShadowRoundTrip();
	TestShadowGeneration();
	TestSampleIsolation();
	TestPrimRegions();
	TestRendererSwitch();
	TestCopyXY();
	TestWorldPhaseGate();
	TestFifo();
	TestPositions();
	TestPositionGeneration();
	TestGteInput();
	TestNclipAgreement();
	TestNclipAreaLimits();
	TestNclipUnknownVertices();
	TestVertexLayout();
	TestInstanceTranslationScaling();

	return CtrTest_Summary();
}
