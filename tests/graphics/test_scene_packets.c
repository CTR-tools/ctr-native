#include <shared/ctr_test.h>
#include <game/MAIN/ScenePackets.h>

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

static void TestNativeOrder(void)
{
	CTR_TEST_SECTION("Direct commands retain their order around linked geometry");
	u32 root[2], sample[2], rebuilt;
	struct { u32 geometry[3], hud, front, back; } commands = {.hud = 0x01000000, .front = 0x01000000, .back = 0x01000000};
	// These commands deliberately have no registered link tokens.
	u32 *items[8];
	struct ScenePacketList list = {.items = items, .capacity = len(items)};
	struct SceneLayers layers = {0};
	NativeGpuLinks_Reset();
	NativeGpuLinks_RegisterRangeChecked("geometry", commands.geometry, sizeof(commands.geometry));
	NativeGpuLinks_RegisterRangeChecked("replacement", &rebuilt, sizeof(rebuilt));
	SceneOrder_Begin(root, len(root));
	SceneOrder_Clear(sample, len(sample));
	CTR_TEST_CHECK(!SceneOrder_Push(sample, &commands.hud), "private roots are independent");
	CTR_TEST_CHECK(SceneOrder_Push(root, &commands.hud), "direct HUD");
	for (size_t i = 0; i < len(commands.geometry); i++)
	{
		Link(commands.geometry + i, NULL, 1);
		Link(root + 1, commands.geometry + i, 0);
		if (i < 2)
		{
			CTR_TEST_CHECK(SceneOrder_Push(root + 1, i ? &commands.front : &commands.back), "mixed layer");
		}
	}
	u32 *expected[] = {root + 1, commands.geometry + 2, &commands.front, commands.geometry + 1, &commands.back, commands.geometry, root, &commands.hud};
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, root, NULL, 2, 0, 0) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)), "confirmed order");
	Link(&rebuilt, NULL, 1);
	Link(sample + 1, &rebuilt, 0);
	layers.level = (struct RenderSpan){(uintptr_t)commands.geometry, (uintptr_t)(commands.geometry + 1)};
	expected[5] = &rebuilt;
	CTR_TEST_CHECK(ScenePackets_Collect(&list, &layers, root, sample, 2, 0, 0) &&
	               list.count == len(expected) && !memcmp(items, expected, sizeof(expected)), "sample order");
	CTR_TEST_CHECK(commands.hud == 0x01000000 && commands.front == commands.hud && commands.back == commands.hud, "direct commands remain untouched");
	struct DB db = {0};
	db.primMem.capacityBytes = sizeof(commands);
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

int main(void)
{
	TestNativeOrder();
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
