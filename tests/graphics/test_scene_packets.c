#include <shared/ctr_test.h>
#include <game/MAIN/ScenePackets.h>
#include <game/RenderLevel/LevelOrder.h>
#include <platform/native_prim.c>

static void Link(u32 *packet, u32 *next, u32 words)
{
	*packet = (words << 24) | (next ? NativeGpuLinks_FromHostPointer(next) : NATIVE_GPU_LINK_TERMINATOR);
}

static void TestPausedViews(void)
{
	CTR_TEST_SECTION("Paused views keep their world and HUD around a sampled 3D icon");
	enum { VIEWS = len(((struct GameTracker *)0)->pushBuffer) };
	u32 live[VIEWS], sample[VIEWS], icons[VIEWS][2];
	struct
	{
		u32 world[VIEWS][2], icon[VIEWS][2], hud[VIEWS][2];
	} packets;
	struct RenderSpan spans[VIEWS];
	u32 *items[4 * VIEWS];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	NativeGpuLinks_Reset();
	NativeGpuLinks_RegisterRangeChecked("views", live, sizeof(live));
	NativeGpuLinks_RegisterRangeChecked("redraw", sample, sizeof(sample));
	NativeGpuLinks_RegisterRangeChecked("paused", &packets, sizeof(packets));
	NativeGpuLinks_RegisterRangeChecked("icons", icons, sizeof(icons));
	for (int i = 0; i < VIEWS; i++)
	{
		u32 *world = packets.world[i], *icon = packets.icon[i], *hud = packets.hud[i];
		Link(live + i, hud, 0);
		Link(hud, icon, 1);
		Link(icon, world, 1);
		Link(world, i ? live + i - 1 : NULL, 1);
		Link(sample + i, icons[i], 0);
		Link(icons[i], i ? sample + i - 1 : NULL, 1);
		spans[i] = (struct RenderSpan){(uintptr_t)icon, (uintptr_t)(icon + 2)};
	}
	for (int views = 1; views <= VIEWS; views++)
	{
		struct SceneLayers layers = {.models = spans, .spans = views};
		CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, live, sample, views, views, (uintptr_t)(icons + VIEWS)) &&
		               list.count == (size_t)views * 4, "every view retains exactly one icon");
		for (int i = 0; i < views; i++)
		{
			u32 **draw = items + (views - 1 - i) * 4;
			CTR_TEST_CHECK(draw[0] == live + i && draw[1] == packets.hud[i] &&
			               draw[2] == icons[i] && draw[3] == packets.world[i], "each camera preserves its composition order");
		}
	}
}

static void TestTokenRanges(void)
{
	CTR_TEST_SECTION("OT decoding respects registered bytes across range changes");
	u32 first[2], second[2];
	u32 a, b;
	NativeGpuLinks_Reset();
	NativeGpuLinks_RegisterRangeChecked("first", first, sizeof(first));
	NativeGpuLinks_RegisterRangeChecked("partial", second, sizeof(second) - 1);
	a = NativeGpuLinks_FromHostPointer(first);
	b = NativeGpuLinks_FromHostPointer(second);
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer(b) == second, "decode a different arena");
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer((5u << 24) | (b + sizeof(u32))) == second + 1, "length bits do not affect a cached link");
	CTR_TEST_CHECK(!NativeGpuLinks_ToHostPointer(b + sizeof(second) - 1), "alignment padding is outside the cached range");
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer(a) == first, "switch back at the adjacent boundary");
	CTR_TEST_CHECK(!NativeGpuLinks_ToHostPointer(b + sizeof(second) - 1), "a full search also rejects padding");
	NativeGpuLinks_Reset();
	CTR_TEST_CHECK(!NativeGpuLinks_ToHostPointer(a), "reset drops cached links");
	NativeGpuLinks_RegisterRangeChecked("replacement", second, sizeof(second));
	CTR_TEST_CHECK(NativeGpuLinks_ToHostPointer(a) == second, "reused tokens point to the replacement arena");
	NativeGpuLinks_Reset();
}

static void TestOffscreenRange(void)
{
	CTR_TEST_SECTION("Native offscreen pass reuses its environment and resumes the parent");
	u32 root, sample = 0, depths[3] = {0}, replacement[3] = {0};
	u32 env, world, model, rebuilt;
	u32 *items[5];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	struct SceneLayers layers = {0};
	NativeGpuLinks_Reset();
	SceneOrder_Begin(&root, 1);
	CtrGpu_SubmitPacket(&root, &world, NativeCommand_Header(1));
	SceneOrder_AttachRange(&root, depths, depths + 2);
	CtrGpu_SubmitPacket(depths + 1, &model, 1u << 24);
	CtrGpu_SubmitPacket(depths + 2, &env, 1u << 24);
	CtrGpu_SubmitPacket(replacement + 1, &rebuilt, NativeCommand_Header(1));
	list.offscreen = (struct SceneOffscreen){
		.environment = SceneOrder_Command(depths + 2), .liveStart = depths,
		.sampleEnd = replacement + 2, .sampleStart = replacement,
	};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, &root, &sample, 1, 3, 0) &&
	               list.count == 4 && items[1] == &env && items[2] == &rebuilt && items[3] == &world,
	               "replace private geometry only");
	CTR_TEST_CHECK(world == NativeCommand_Header(1) && rebuilt == world, "recording preserves native headers");
	root = sceneOrder.count + 1;
	CTR_TEST_CHECK(!ScenePackets_Collect(&list, &layers, &root, NULL, 1, 3, 0), "reject an invalid index");
	SceneOrder_Shutdown();

	NativeGpuLinks_RegisterRangeChecked("classic command", &world, sizeof(world));
	root = NATIVE_GPU_LINK_TERMINATOR;
	CtrGpu_SubmitPacket(&root, &world, NativeCommand_Header(1));
	CTR_TEST_CHECK(nextPrim(&root) == &world && !nextPrim(&world) && getlen(&world) == 1, "classic submission restores tagged links");
}

static void TestKartPass(void)
{
	CTR_TEST_SECTION("the sampled sky stays outside the kart texture");
	u32 root, sample = 0, depths[2] = {0};
	u32 live[5], rebuilt[2];
	u32 *items[7];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	struct SceneLayers layers = {
	    .worldResume = {(uintptr_t)live, (uintptr_t)(live + 1)},
	    .level = {(uintptr_t)(live + 2), (uintptr_t)(live + 3)},
	    .worldStart = {(uintptr_t)(live + 3), (uintptr_t)(live + 4)},
	};
	SceneOrder_Begin(&root, 1);
	SceneOrder_Push(&root, live);
	SceneOrder_AttachRange(&root, depths, depths + 1);
	SceneOrder_Push(depths, live + 1);
	SceneOrder_Push(&root, live + 2);
	SceneOrder_Push(&root, live + 3);
	SceneOrder_Push(depths + 1, live + 4);
	SceneOrder_Push(&sample, rebuilt);
	SceneOrder_Push(&sample, rebuilt + 1);
	u32 *expected[] = {&root, live + 3, rebuilt + 1, live + 4, live + 1, live, rebuilt};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, &root, &sample, 1, 2, (uintptr_t)(rebuilt + 1)) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)),
	               "sky before offscreen pass, particles after viewport restoration");
	SceneOrder_Shutdown();

	NativeGpuLinks_Reset();
	NativeGpuLinks_RegisterRangeChecked("views", live, sizeof(live));
	NativeGpuLinks_RegisterRangeChecked("redraw", rebuilt, sizeof(rebuilt));
	Link(&root, live + 3, 0);
	Link(live + 3, live + 2, 1);
	Link(live + 2, live + 4, 1);
	Link(live + 4, live + 1, 1);
	Link(live + 1, live, 1);
	Link(live, NULL, 1);
	Link(&sample, rebuilt + 1, 0);
	Link(rebuilt + 1, rebuilt, 1);
	Link(rebuilt, NULL, 1);
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, &root, &sample, 1, 2, (uintptr_t)(rebuilt + 1)) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)),
	               "classic and PGXP preserve the same offscreen boundaries");
}

static void TestNativeOrder(void)
{
	CTR_TEST_SECTION("Native geometry and effects use no registered links");
	u32 root[2], sample[2], depths[3], rebuilt = 0x01000000;
	struct
	{
		u32 back, geometry, effect, hud, front;
	} commands = {0x01000000, 0x01000000, 0x01000000, 0x01000000, 0x01000000};
	u32 *items[8];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	struct SceneLayers layers = {0};
	NativeGpuLinks_Reset();
	SceneOrder_Begin(root, len(root));
	SceneOrder_Clear(sample, len(sample));
	SceneOrder_Clear(depths, len(depths));
	SceneOrder_Push(root, &commands.hud);
	SceneOrder_Push(root + 1, &commands.back);
	SceneOrder_Insert(root + 1, depths, depths + 2);
	SceneOrder_Push(root + 1, &commands.front);
	SceneOrder_Push(depths, &commands.geometry);
	SceneOrder_Push(depths + 2, &commands.effect);
	u32 *expected[] = {root + 1, &commands.front, &commands.effect, &commands.geometry, &commands.back, root, &commands.hud};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, root, NULL, 2, 3, 0) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)), "private depths and empty slots");
	u32 *replacement[] = {&rebuilt};
	layers.particles = (struct RenderSpan){(uintptr_t)&commands.effect, (uintptr_t)&commands.hud};
	layers.particleReplacements = replacement;
	expected[2] = &rebuilt;
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, root, sample, 2, 3, 0) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)),
	               "sampled smoke stays at its original depth inside the retained kart");
	layers = (struct SceneLayers){0};
	expected[2] = &commands.effect;
	SceneOrder_Push(sample + 1, &rebuilt);
	layers.level = (struct RenderSpan){(uintptr_t)&commands.geometry, (uintptr_t)&commands.effect};
	expected[3] = &rebuilt;
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, root, sample, 2, 3, 0) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)), "sample order");
	CTR_TEST_CHECK(commands.hud == 0x01000000 && commands.geometry == commands.hud &&
	               commands.effect == commands.hud, "no command contains a link");
	struct DB db = {0};
	db.primMem.capacityBytes = sizeof(commands);
	db.otMem.capacityBytes = sizeof(depths);
	SceneOrder_Prepare(&db);
	CTR_TEST_CHECK(sceneOrder.confirmed.count == len(expected), "first frame ready for replay");
	SceneOrder_Begin(root, len(root));
	CTR_TEST_CHECK(sceneOrder.confirmed.items && !sceneOrder.confirmed.count, "retained storage has no current commands");
	CTR_TEST_CHECK(SceneOrder_Push(root, &commands.hud), "HUD-only frame");
	SceneOrder_Prepare(&db);
	CTR_TEST_CHECK(sceneOrder.confirmed.count == 3 && sceneOrder.confirmed.items[2] == &commands.hud,
	               "replay only uses the current frame");
	SceneOrder_Begin(NULL, 0);
	CTR_TEST_CHECK(!SceneOrder_Push(root, &commands.hud), "classic submission bypasses direct commands");
	SceneOrder_Shutdown();
}

static void TestExtendedLevelOrder(void)
{
	CTR_TEST_SECTION("Extended scenery stays behind camera-visible faces");
	u32 root[SCENE_VIEW_WORDS], other[SCENE_VIEW_WORDS] = {0};
	struct PushBuffer camera = {.ptrOT = root}, second = {.ptrOT = other};
	const int visible[] = {1, 0}, opposite[] = {0, (int)0x80000000u};
	struct QuadBlock wall = {.blockID = 31}, extra = {.blockID = 32};
	u32 sky, stone, grass, hill, tree;
	u32 *back = &root[SCENE_VIEW_WORDS - 1];
	SceneOrder_Begin(root, len(root));
	LevelOrder_Begin(0, visible, 64);
	LevelOrder_Begin(1, opposite, 64);
	nativeLevelFaces.currentView = 1;
	CTR_TEST_CHECK(LevelOrder_Slot(&second, &extra, 3) == other + 3, "the second camera sees a different set of faces");
	nativeLevelFaces.currentView = 0;
	CTR_TEST_CHECK(LevelOrder_Slot(&camera, &wall, 5) == root + 5, "a visible wall keeps its original depth");
	SceneOrder_Push(LevelOrder_Slot(&camera, &wall, SCENE_VIEW_WORDS - 1), &stone);
	SceneOrder_Push(LevelOrder_Slot(&camera, &extra, 2), &grass);
	SceneOrder_Push(LevelOrder_Slot(&camera, &extra, 8), &hill);
	SceneOrder_Push(LevelOrder_Slot(&camera, &extra, 2), &tree);
	LevelOrder_End(0, root);
	LevelOrder_End(1, other);
	SceneOrder_Push(back, &sky);

	// A sample can reuse the scratch slots before the confirmed draw is consumed.
	LevelOrder_Begin(0, visible, 64);
	LevelOrder_End(0, other);
	struct SceneCursor cursor = {.head = *back};
	size_t budget = 16;
	u32 *expected[] = {&sky, &hill, &tree, &grass, &stone, NULL};
	for (size_t i = 0; i < len(expected); i++)
	{
		CTR_TEST_CHECK(SceneCursor_Next(&cursor, &budget) == expected[i], "sky, extended depths, then normal geometry");
	}
	CTR_TEST_CHECK(LevelOrder_Slot(&camera, &extra, 2) == root + 2, "the visibility override ends with the view");
	SceneOrder_Shutdown();
}

int main(void)
{
	TestNativeOrder();
	TestExtendedLevelOrder();
	TestKartPass();
	TestOffscreenRange();
	TestTokenRanges();
	TestPausedViews();
	u32 live[2] = {0}, sample[2] = {0};
	u32 packets[10] = {0}, rebuilt[4] = {0};
	NativeGpuLinks_Reset();
	NativeGpuLinks_RegisterRangeChecked("live", live, sizeof(live));
	NativeGpuLinks_RegisterRangeChecked("sample", sample, sizeof(sample));
	NativeGpuLinks_RegisterRangeChecked("packets", packets, sizeof(packets));
	NativeGpuLinks_RegisterRangeChecked("rebuilt", rebuilt, sizeof(rebuilt));
	Link(live, NULL, 0);
	Link(sample, NULL, 0);
	Link(live + 1, packets + 8, 0);
	Link(sample + 1, rebuilt + 2, 0);
	for (int i = 8; i >= 0; i -= 2)
	{
		Link(packets + i, i ? packets + i - 2 : live, 1);
	}
	Link(rebuilt + 2, rebuilt, 1);
	Link(rebuilt, sample, 1);
	struct RenderSpan model = {(uintptr_t)(packets + 2), (uintptr_t)(packets + 4)};
	struct SceneLayers layers = {.level = {(uintptr_t)(packets + 6), (uintptr_t)(packets + 8)}, .models = &model, .spans = 1};
	u32 *expected[] = {live + 1, packets + 8, rebuilt + 2, packets + 4, rebuilt, packets, live};
	u32 *items[len(expected)];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	u32 before[len(packets)];
	memcpy(before, packets, sizeof(packets));
	for (int i = 0; i < 3; i++)
	{
		CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, live, sample, len(live), 2, (uintptr_t)(rebuilt + 2)), "merge within the depth bucket");
		CTR_TEST_CHECK(list.count == len(expected) && !memcmp(expected, items, sizeof(items)), "retain commands on either side of both passes");
		CTR_TEST_CHECK(!memcmp(before, packets, sizeof(packets)), "resident links unchanged");
	}
	layers.tires = (struct RenderSpan){(uintptr_t)(packets + 4), (uintptr_t)(packets + 6)};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, live, sample, 2, 2, (uintptr_t)(rebuilt + 2)) &&
	               list.count == len(expected) - 1 && items[3] == rebuilt, "sampled tires replace the original wheel pass exactly once");
	layers.tires = (struct RenderSpan){0};
	list.capacity--;
	CTR_TEST_CHECK(!ScenePackets_Collect(&list, &layers, live, sample, 2, 2, (uintptr_t)(rebuilt + 2)), "insufficient output capacity");
	list.capacity++;
	Link(rebuilt, rebuilt, 0);
	CTR_TEST_CHECK(!ScenePackets_Collect(&list, &layers, live, sample, 2, 2, (uintptr_t)(rebuilt + 2)), "bounded traversal on a cyclic link");
	Link(rebuilt, NULL, 0);
	CTR_TEST_CHECK(!ScenePackets_Collect(&list, &layers, live, sample, 2, 2, (uintptr_t)(rebuilt + 2)), "reject a missing depth marker");
	// A VRAM-backed fruit pass sits between two live commands. Replace only
	// the packets after the draw environment, preserving its continuation.
	Link(sample + 1, sample, 0);
	Link(rebuilt + 2, rebuilt, 0);
	Link(rebuilt, sample, 1);
	layers = (struct SceneLayers){0};
	list.offscreen = (struct SceneOffscreen){
		.environment = packets + 6, .liveStart = packets + 2, .sampleEnd = rebuilt + 2, .sampleStart = sample,
	};
	u32 *fruit[] = {live + 1, packets + 8, packets + 6, rebuilt, packets, live};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, live, sample, 2, 2, 0) &&
	               list.count == len(fruit) && !memcmp(fruit, items, sizeof(fruit)), "fruit is redrawn once inside its own pass");
	CTR_TEST_CHECK(!memcmp(before, packets, sizeof(packets)), "offscreen substitution preserves live OT links");
	Link(rebuilt, rebuilt, 0);
	CTR_TEST_CHECK(!ScenePackets_Collect(&list, &layers, live, sample, 2, 2, 0), "cyclic offscreen chains are bounded");
	return CtrTest_Summary();
}
