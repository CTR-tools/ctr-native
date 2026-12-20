#include <shared/ctr_test.h>
#include <common.h>

NativeConfig g_config;
struct sData sdata_static;

#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/226/226_midpoint.h"

static void LoadBank(int bank, int scale, int translation)
{
	const s16 rotation[9] = {scale, 0, 0, 0, scale, 0, 0, 0, scale};
	for (int word = 0; word < 4; word++)
	{
		CTC2(CTR_PackS16Pair(rotation[word * 2], rotation[word * 2 + 1]), bank * 8 + word);
	}
	CTC2((u32)(s32)rotation[8], bank * 8 + 4);
	for (int axis = 0; axis < 3; axis++)
	{
		CTC2((u32)(translation + axis), bank * 8 + 5 + axis);
	}
}

static void TestSelectedBanks(void)
{
	CTR_TEST_SECTION("MVMVA precision falls back to the selected register banks");
	for (int mode = PGXP_MODE_GEOMETRY; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		for (int mx = 0; mx < 3; mx++)
		{
			for (int cv = 0; cv < 4; cv++)
			{
				// CV=2 has the hardware's far-color bug and no PGXP counterpart.
				if (cv == 2)
				{
					continue;
				}
				NativePgxp_EndFrame();
				memset(&gteRegs, 0, sizeof(gteRegs));
				g_config.renderer = mode;
				LoadBank(0, 4096, 100);
				LoadBank(1, 2048, 200);
				LoadBank(2, -4096, 300);
				const s16 input[3] = {40, 80, 120};
				CTR_GteLoadS16TripletV0(input);
				doCOP2((1 << 19) | (mx << 17) | (cv << 13) | 0x12);
				const s16 ir[3] = {C2_IR1, C2_IR2, C2_IR3};
				float precise[3];
				CTR_TEST_CHECK(NativeProjection_GetMvmvaResult(ir, precise), "MVMVA exposes its precise result");
				for (int axis = 0; axis < 3; axis++)
				{
					// All operations here are exact integers: PGXP must agree with IR,
					// including CV=3's zero translation, not silently use bank zero.
					CTR_TEST_CHECK_NEAR(precise[axis], ir[axis], "without shadows, PGXP and integer MVMVA use the same selected banks");
				}
			}
		}
	}
}

static void TestEvictedClipTransform(void)
{
	CTR_TEST_SECTION("near clipping survives eviction of the view-projection shadow");
	NativePgxp_EndFrame();
	g_config.renderer = PGXP_MODE_GEOMETRY;
	LoadBank(0, 4096, 0);
	CTC2(0, 6);
	CTC2(0, 7);
	LoadBank(1, 2048, 200);
	const s16 rotation[9] = {2048, 0, 0, 0, 2048, 0, 0, 0, 2048};
	const s32 translation[3] = {200, 201, 202};
	const double preciseRotation[9] = {2048, 0, 0, 0, 2048, 0, 0, 0, 2048};
	const double preciseTranslation[3] = {200.25, 201.25, 202.25};
	static u32 keys[32768];
	const void *viewKey = &keys[0];
	const void *collidingKey = NULL;
	// Reproduce the address-dependent eviction caused by another model matrix.
	// Internal access is needed only to locate an actual direct-map collision.
	for (size_t i = 1; i < len(keys); i++)
	{
		if (NativePgxp_TransformSlot(viewKey, false) == NativePgxp_TransformSlot(&keys[i], false))
		{
			collidingKey = &keys[i];
			break;
		}
	}
	CTR_TEST_CHECK(collidingKey != NULL, "the fixture contains a colliding matrix address");
	static u32 sample[16];
	NativePgxp_SetTransform(viewKey, rotation, translation, preciseRotation, preciseTranslation);
	for (int i = 0; i < 2; i++)
	{
		CTR_TEST_CHECK(NativePgxp_BeginSample(sample, sizeof(sample)), "sample transform cache available");
		CTR_TEST_CHECK(NativePgxp_TransformSlot(viewKey, false)->key == viewKey, "untouched transforms use the live view");
		NativePgxp_SetTransform(collidingKey, rotation, translation, preciseRotation, preciseTranslation);
		CTR_TEST_CHECK(NativePgxp_TransformSlot(viewKey, false)->key == collidingKey, "sample eviction stays visible until the sample ends");
		NativePgxp_EndSample();
		CTR_TEST_CHECK(NativePgxp_TransformSlot(viewKey, false)->key == viewKey, "the live view survives sample eviction");
	}
	NativePgxp_ReleaseSample();
	for (int evicted = 0; evicted <= 1; evicted++)
	{
		NativePgxp_SetTransform(viewKey, rotation, translation, preciseRotation, preciseTranslation);
		if (evicted)
		{
			NativePgxp_SetTransform(collidingKey, rotation, translation, preciseRotation, preciseTranslation);
		}
		NativeProjection_LoadTransform(viewKey, rotation, translation, 1);
		NativeProjection_LoadTransform(viewKey, rotation, translation, 5);
		const s16 input[3] = {40, 80, 120};
		CTR_GteLoadS16TripletV0(input);
		// LLV0BK: the terminal clipping pass transforms world positions through
		// bank 1 while bank 0 holds an identity matrix for re-projection.
		gte_llv0bk_b();
		const s16 ir[3] = {C2_IR1, C2_IR2, C2_IR3};
		float precise[3];
		CTR_TEST_CHECK(NativeProjection_GetMvmvaResult(ir, precise), "the clip transform has a precise result");
		for (int axis = 0; axis < 3; axis++)
		{
			CTR_TEST_CHECK_NEAR(precise[axis], ir[axis] + (evicted ? 0.0 : 0.25),
			                    "eviction drops only the fractional precision, not the camera transform");
		}
	}
}

static void TestProjectedTriangle(void)
{
	const s16 triangle[][2] = {{0, 0}, {0, 5}, {6, 0}};
	NativePgxp_EndFrame();
	g_config.renderer = PGXP_MODE_PERSPECTIVE;
	CTR_TEST_CHECK_EQ(NativeGte_NclipProjectedTriangle(triangle[0], triangle[1], triangle[2]), -30, "unbound triangle retains integer winding");
	CTR_TEST_SECTION("projected triangle matches ordered register writes and address reloads");
	const s16 points[3][2] = {{-2, 7}, {-2, 7}, {8, -4}};
	for (int mode = PGXP_MODE_OFF; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		g_config.renderer = mode;
		for (unsigned bindings = 0; bindings < 8; bindings++)
		{
			NativePgxp_EndFrame();
			u32 values[3];
			for (int i = 0; i < 3; i++)
			{
				values[i] = CTR_PackS16Pair(points[i][0], points[i][1]);
				if (bindings & (1u << i))
				{
					NativePgxpVertex vertex = {points[i][0] + 0.25f * i, points[i][1], 10.0f + i, values[i]};
					NativePgxp_SetShadow(points[i], vertex);
				}
			}
			NativeProjection_Project(-1.75f, 7.5f, 20.0f, values[0]);
			NativeProjectionRegister initial[3], expected[3];
			memcpy(initial, s_projection.fifo, sizeof(initial));
			for (int i = 0; i < 3; i++)
			{
				MTC2(values[i], 12 + i);
			}
			if (NATIVE_PGXP_ACTIVE())
			{
				for (int i = 0; i < 3; i++)
				{
					NativePgxp_GteLoadSXY(12 + i, points[i], values[i]);
				}
			}
			gte_nclip();
			const s32 area = C2_MAC0;
			memcpy(expected, s_projection.fifo, sizeof(expected));
			memcpy(s_projection.fifo, initial, sizeof(initial));
			C2_SXY0 = C2_SXY1 = C2_SXY2 = 0;
			C2_FLAG = 1;
			m_sf = 1;
			const s32 direct = NativeGte_NclipProjectedTriangle(points[0], points[1], points[2]);
			CTR_TEST_CHECK(direct == area && C2_MAC0 == area && !C2_FLAG && !m_sf, "direct winding matches NCLIP state");
			CTR_TEST_CHECK(C2_SXY0 == values[0] && C2_SXY1 == values[1] && C2_SXY2 == values[2], "packed coordinates");
			CTR_TEST_CHECK(memcmp(expected, s_projection.fifo, sizeof(expected)) == 0, "exact FIFO including fallback");
		}
	}
}

static void TestSharedLevelVertices(void)
{
	CTR_TEST_SECTION("Shared level projections preserve RTPT state across slots and views");
	for (int mode = PGXP_MODE_OFF; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		NativePgxp_EndFrame();
		g_config.renderer = mode;
		memset(&gteRegs, 0, sizeof(gteRegs));
		LoadBank(0, 4096, 0);
		C2_H = 256;
		NativeGte_BeginLevelView();
		for (int pass = 0; pass < 4; pass++)
		{
			if (pass == 3)
			{
				C2_OFX = 100 << 16;
				NativeGte_BeginLevelView();
			}
			const int first = pass == 0 ? 0 : 1;
			for (int i = 0; i < 3; i++)
			{
				const int id = (first + i) % 3;
				MTC2(CTR_PackS16Pair(100 + id, -300), i * 2);
				MTC2(id == 1 ? 0 : 500 + id + (pass >= 2 && id == 2), i * 2 + 1);
			}
			const GTERegisters start = gteRegs;
			gte_rtpt();
			const GTERegisters expected = gteRegs;
			NativeProjectionRegister precise[3];
			memcpy(precise, s_projection.fifo, sizeof(precise));
			gteRegs = start;
			if (mode != PGXP_MODE_OFF)
			{
				memset(s_projection.fifo, 0, sizeof(precise));
			}
			NativeGte_ProjectLevelTriple(first, first + 1, (first + 2) % 3);
			CTR_TEST_CHECK(!memcmp(&expected, &gteRegs, sizeof(expected)), "registers and accumulated flags match RTPT");
			CTR_TEST_CHECK(!memcmp(precise, s_projection.fifo, sizeof(precise)), "shared edge precision matches RTPT");
		}
	}
}

static void TestLevelFourthVertex(void)
{
	CTR_TEST_SECTION("Quad corner reuse between triple and single projections");
	const s16 points[][3] = {{13, -2, 401}, {201, 88, -12}, {-93, 52, 723}};
	for (int mode = RENDERER_CLASSIC; mode <= RENDERER_NATIVE; mode++)
	{
		NativePgxp_EndFrame();
		g_config.renderer = mode;
		memset(&gteRegs, 0, sizeof(gteRegs));
		LoadBank(0, 4096, 0);
		C2_H = 256;
		C2_DQA = 51;
		NativeGte_BeginLevelView();
		for (int i = 0; i < 3; i++)
		{
			MTC2(CTR_PackS16Pair(points[i][0], points[i][1]), i * 2);
			MTC2((u32)(s32)points[i][2], i * 2 + 1);
		}
		NativeGte_ProjectLevelTriple(0, 1, 2);
		for (int pass = 0; pass < 5; pass++)
		{
			if (pass == 4)
			{
				C2_OFX = 50 << 16;
				NativeGte_BeginLevelView();
			}
			// Share a corner, then overwrite the same slot with different coordinates.
			const int index = pass < 2 ? pass : 1;
			CTR_GteLoadS16TripletV0(points[pass < 2 ? pass : 2]);
			const GTERegisters start = gteRegs;
			NativeProjectionRegister fifo[3], expectedFifo[3];
			memcpy(fifo, s_projection.fifo, sizeof(fifo));
			gte_rtps();
			const GTERegisters expected = gteRegs;
			const s64 expectedZ = m_mac3;
			memcpy(expectedFifo, s_projection.fifo, sizeof(expectedFifo));
			gteRegs = start;
			memcpy(s_projection.fifo, fifo, sizeof(fifo));
			m_mac3 = 0;
			NativeGte_ProjectLevelVertex(index);
			CTR_TEST_CHECK(!memcmp(&expected, &gteRegs, sizeof(expected)) && m_mac3 == expectedZ, "RTPS depth, flags and registers");
			CTR_TEST_CHECK(!memcmp(expectedFifo, s_projection.fifo, sizeof(fifo)), "RTPS precise FIFO");
		}
	}
}

static void TestLevelProjectionBounds(void)
{
	CTR_TEST_SECTION("Level camera bounds preserve RTPT for extreme vertices and translations");
	static const s16 points[][3] = {
		{INT16_MIN, INT16_MAX, INT16_MIN}, {INT16_MAX, INT16_MIN, 0}, {-131, 57, INT16_MAX},
	};
	static const struct { s32 translation; bool fits; } cases[] = {
		{0, true}, {491519, true}, {491520, false}, {-491520, true}, {-491521, false},
		{INT32_MAX, false}, {INT32_MIN, false}, {0, true},
	};
	g_config.renderer = RENDERER_NATIVE;
	for (size_t j = 0; j < len(cases); j++)
	{
		NativePgxp_EndFrame();
		memset(&gteRegs, 0, sizeof(gteRegs));
		LoadBank(0, 4096, 0);
		C2_R12 = -2048;
		C2_R13 = 1024;
		C2_R21 = 2048;
		C2_R23 = -1024;
		C2_TRZ = cases[j].translation;
		C2_H = 256;
		NativeGte_BeginLevelView();
		CTR_TEST_CHECK(s_levelFits32 == cases[j].fits, "view selects a safe accumulator width");
		for (int i = 0; i < 3; i++)
		{
			MTC2(CTR_PackS16Pair(points[i][0], points[i][1]), i * 2);
			MTC2((u32)(s32)points[i][2], i * 2 + 1);
		}
		const GTERegisters start = gteRegs;
		gte_rtpt();
		const GTERegisters expected = gteRegs;
		const s64 expectedZ = m_mac3;
		NativeProjectionRegister precise[3];
		memcpy(precise, s_projection.fifo, sizeof(precise));
		gteRegs = start;
		memset(s_projection.fifo, 0, sizeof(precise));
		NativeGte_ProjectLevelTriple(0, 1, 2);
		CTR_TEST_CHECK(!memcmp(&expected, &gteRegs, sizeof(expected)) && m_mac3 == expectedZ, "RTPT registers and raw depth");
		CTR_TEST_CHECK(!memcmp(precise, s_projection.fifo, sizeof(precise)), "RTPT subpixel positions");
	}
}

static void TestTripleProjection(void)
{
	CTR_TEST_SECTION("RTPT retains the final state of three successive projections");
	const s16 points[][3] = {{123, -200, 400}, {-1400, 120, 0}, {300, 75, 1200}};
	for (int mode = PGXP_MODE_OFF; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		for (int shift = 0; shift <= 1; shift++)
		{
			NativePgxp_EndFrame();
			g_config.renderer = mode;
			memset(&gteRegs, 0, sizeof(gteRegs));
			LoadBank(0, 4096, 0);
			C2_H = 256;
			C2_SZ3 = 987;
			C2_SXY2 = 123;
			const GTERegisters start = gteRegs;
			for (int i = 0; i < 3; i++)
			{
				CTR_GteLoadS16TripletV0(points[i]);
				doCOP2((shift << 19) | 1);
			}
			const GTERegisters expected = gteRegs;
			NativeProjectionRegister precise[3];
			memcpy(precise, s_projection.fifo, sizeof(precise));

			NativePgxp_EndFrame();
			gteRegs = start;
			for (int i = 0; i < 3; i++)
			{
				MTC2(CTR_PackS16Pair(points[i][0], points[i][1]), i * 2);
				MTC2((u32)(s32)points[i][2], i * 2 + 1);
			}
			doCOP2((shift << 19) | 0x30);
			for (int reg = GTE_SXY0_REG; reg <= GTE_SZ1_REG + 2; reg++)
			{
				CTR_TEST_CHECK_EQ(gteRegs.CP2D.p[reg].d, expected.CP2D.p[reg].d, "screen and depth queues match RTPS");
			}
			CTR_TEST_CHECK(C2_SZ0 == 987, "only the prior last depth survives RTPT");
			CTR_TEST_CHECK(!memcmp(precise, s_projection.fifo, sizeof(precise)), "precise positions match, including divide overflow");
		}
	}
}

static void TestSharedMidpointProjection(void)
{
	CTR_TEST_SECTION("Repeated midpoint projections match RTPS across views and fractional inputs");
	const s16 points[][3] = {{13, -2, 401}, {201, 88, -12}, {13, -2, 401}, {13, -2, 401}, {13, -2, 401}};
	for (int mode = PGXP_MODE_OFF; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		NativePgxp_EndFrame();
		g_config.renderer = mode;
		memset(&gteRegs, 0, sizeof(gteRegs));
		LoadBank(0, 4096, 0);
		C2_H = 256;
		C2_DQA = 51;
		NativeGte_BeginLevelView();
		for (int i = 0; i < 5; i++)
		{
			if (i == 4)
			{
				C2_OFX = 50 << 16;
				NativeGte_BeginLevelView();
			}
			const float exact[] = {points[i][0] + (i >= 3 ? 0.75f : 0.25f), points[i][1], points[i][2]};
			CTR_GteLoadS16TripletV0(points[i]);
			const GTERegisters start = gteRegs;
			NativeProjectionRegister fifo[3], expectedFifo[3];
			memcpy(fifo, s_projection.fifo, sizeof(fifo));
			if (NATIVE_PGXP_ACTIVE())
			{
				NativeProjection_SetInput(0, points[i], exact);
			}
			gte_rtps();
			const GTERegisters expected = gteRegs;
			const s64 expectedMac3 = m_mac3;
			memcpy(expectedFifo, s_projection.fifo, sizeof(expectedFifo));
			gteRegs = start;
			m_mac3 = 0;
			memcpy(s_projection.fifo, fifo, sizeof(fifo));
			NativeGte_ProjectLevelMidpoint(points[i], NATIVE_PGXP_ACTIVE() ? exact : NULL);
			CTR_TEST_CHECK(!memcmp(&expected, &gteRegs, sizeof(expected)) && m_mac3 == expectedMac3,
			               "midpoint retains register state, depth queue and overflow flags");
			CTR_TEST_CHECK(!memcmp(expectedFifo, s_projection.fifo, sizeof(fifo)), "fractional changes invalidate the screen position");
		}
	}
}

static void TestSubdivisionMidpoint(void)
{
	CTR_TEST_SECTION("Subdivision preserves fractional endpoints and integer clipping");
	for (int mode = PGXP_MODE_OFF; mode <= PGXP_MODE_PERSPECTIVE; mode++)
	{
		NativePgxp_EndFrame();
		g_config.renderer = mode;
		memset(&gteRegs, 0, sizeof(gteRegs));
		LoadBank(0, 4096, 0);
		NativeGte_BeginLevelView();
		C2_H = 256;
		struct DrawLevelOvr1PScratchVertex a = {.pos = {-11, 6, 511}}, b = {.pos = {4, 1, 600}};
		struct DrawLevelOvr1PScratchVertex mid = {0}, left = {0}, right = b;
		const float exact[] = {-10.5f, 6.25f, 511.5f};
		const s16 integerMid[] = {-4, 3, 555};
		const float exactMid[] = {-3.25f, 3.625f, 555.75f};
		const GTERegisters start = gteRegs;
		CTR_GteLoadS16TripletV0(integerMid);
		if (NATIVE_PGXP_ACTIVE())
		{
			NativeProjection_SetInput(0, integerMid, exactMid);
		}
		gte_rtps();
		const GTERegisters expected = gteRegs;
		const NativeProjectionRegister screen = s_projection.fifo[2];
		gteRegs = start;
		NativePgxp_EndFrame();
		NativePgxp_SetPosition(a.pos, a.pos, exact);
		NativePgxp_SetPosition(right.pos, right.pos, exact);
		DrawLevelOvr1P_ProjectMidpoint(&mid, &a, &b, &left, &right);
		CTR_TEST_CHECK(!memcmp(&expected, &gteRegs, sizeof(expected)), "projection matches explicit RTPS");
		CTR_TEST_CHECK(!memcmp(mid.pos, integerMid, sizeof(integerMid)), "negative odd sums round down");
		CTR_TEST_CHECK(!memcmp(left.pos, a.pos, sizeof(a.pos)) && !memcmp(right.pos, b.pos, sizeof(b.pos)), "copied coordinates");
		if (NATIVE_PGXP_ACTIVE())
		{
			float pos[3];
			CTR_TEST_CHECK(!memcmp(&screen, &s_projection.fifo[2], sizeof(screen)), "precise screen position");
			CTR_TEST_CHECK(NativePgxp_GetPosition(left.pos, left.pos, pos) && !memcmp(pos, exact, sizeof(pos)), "exact endpoint retained");
			CTR_TEST_CHECK(!NativePgxp_GetPosition(right.pos, right.pos, pos), "integer endpoint clears stale precision");
			DrawLevelOvr1P_ProjectMidpoint(&right, &mid, &b, NULL, NULL);
			CTR_TEST_CHECK(NativePgxp_GetPosition(right.pos, right.pos, pos) && pos[0] == 0.375f && pos[2] == 577.875f,
			               "next subdivision uses exact midpoint");
		}
	}
}

static void TestLeadingSignBits(void)
{
	CTR_TEST_SECTION("GTE leading sign bits for depth normalization");
	CTR_TEST_CHECK_EQ(gte_leadingzerocount(0), 32, "zero");
	CTR_TEST_CHECK_EQ(gte_leadingzerocount(~0u), 32, "minus one");
	for (int bit = 0; bit < 31; bit++)
	{
		const u32 value = 1u << bit;
		CTR_TEST_CHECK_EQ(gte_leadingzerocount(value), 31u - bit, "positive boundary");
		CTR_TEST_CHECK_EQ(gte_leadingzerocount(~value), 31u - bit, "negative boundary");
	}
}

static void TestNativeRegisterWrites(void)
{
	CTR_TEST_SECTION("Native raw register writes cannot inherit coincident PGXP coordinates");
	g_config.renderer = RENDERER_NATIVE;
	const u32 xy = CTR_PackS16Pair(-4, 8);
	NativeProjection_ProjectAt(0, -3.75f, 8.5f, 500, xy);
	MTC2(xy, 12);
	NativeProjectionVertex point = NativeProjection_Read(0);
	CTR_TEST_CHECK(point.x == -4 && point.y == 8 && !point.w, "integer overwrite retires the previous projection");
	NativeProjection_ProjectAt(2, 1.5f, 2, 30, 0);
	MTC2(xy, 15);
	CTR_TEST_CHECK(NativeProjection_Read(1).x == 1.5f && NativeProjection_Read(2).value == xy, "FIFO write advances precise slots");
	const s16 triangle[][2] = {{0, 0}, {0, 0}, {0, 4}};
	NativeProjection_ProjectAt(0, 0, 0, 20, 0);
	NativeProjection_ProjectAt(1, 0.125f, 0, 20, 0);
	NativeProjection_ProjectAt(2, 0, 4, 20, CTR_PackS16Pair(0, 4));
	CTR_TEST_CHECK_EQ(NativeGte_NclipProjectedTriangle(triangle[0], triangle[1], triangle[2]), 1,
	                  "native winding retains visible triangles with coincident packed corners");
	NativePgxp_EndFrame();
}

static void TestDirectLevelView(void)
{
	struct PushBuffer pb = {0};
	pb.rect.w = 512;
	pb.rect.h = 240;
	pb.distanceToScreen_PREV = 256;
	for (int axis = 0; axis < 3; axis++)
	{
		pb.matrix_ViewProj.m[axis][axis] = FP_ONE;
	}
	LevelProjection_Begin(&pb, NULL);
	const SVec3 v = {.x = 10, .z = 256};
	LevelProjection_Vertex(0, 7, &v);
	CTR_TEST_CHECK(levelProjection.corners[0].screen.x == 266, "direct level projection uses view center");
	pb.matrix_ViewProj.t[0] = 15;
	LevelProjection_Begin(&pb, NULL);
	LevelProjection_Vertex(0, 7, &v);
	CTR_TEST_CHECK(levelProjection.corners[0].screen.x == 281, "changing view invalidates the vertex cache");
	const s16 mid[3] = {10, 0, 256};
	float exact[3] = {10.25f, 0, 256};
	LevelProjection_Midpoint(mid, exact);
	exact[0] += 0.5f;
	LevelProjection_Midpoint(mid, exact);
	CTR_TEST_CHECK(levelProjection.corners[2].screen.x == 281.75f, "fractional positions distinguish midpoint cache entries");
	const s16 near[3] = {0, 0, 128};
	CTR_TEST_CHECK(!LevelProjection_Project(near, NULL).screen.w, "near plane disables perspective division");
}

int main(void)
{
	TestDirectLevelView();
	TestNativeRegisterWrites();
	TestLeadingSignBits();
	TestSharedMidpointProjection();
	TestSubdivisionMidpoint();
	TestTripleProjection();
	TestLevelProjectionBounds();
	TestLevelFourthVertex();
	TestSharedLevelVertices();
	TestProjectedTriangle();
	TestSelectedBanks();
	TestEvictedClipTransform();
	return CtrTest_Summary();
}
