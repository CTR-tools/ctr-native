#include <shared/ctr_test.h>
#include <game/MAIN/ScenePackets.h>

static void Link(u32 *packet, u32 *next, u32 words)
{
	*packet = (words << 24) | (next ? NativeGpuLinks_FromHostPointer(next) : NATIVE_GPU_LINK_TERMINATOR);
}

int main(void)
{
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
