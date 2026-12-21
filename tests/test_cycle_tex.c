#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;

uint32_t NativeGpuLinks_FromHostPointerAt(const void *hostPtr, const char *file, int line, const char *function)
{
	(void)hostPtr;
	(void)file;
	(void)line;
	(void)function;
	CtrTest_Bail("level animation must not emit HUD primitive links");
	return 0;
}

#include <game/CTR/CTR_CycleTex.c>
#include <game/CTR/CTR_Visibility.c>
#include <game/CTR/CTR_RenderLists.c>
#include <game/CTR/CTR_Ghost.c>

int main(void)
{
	CTR_TEST_SECTION("levels without animated textures");
	CTR_CycleTex_LEV(NULL, 0);
	CTR_TEST_CHECK(1, "a missing level animation list is a no-op");

	CTR_TEST_SECTION("packed level animation list");
	static struct IconGroup4 textures[3];
	struct
	{
		struct AnimTex first;
		struct IconGroup4 *firstFrames[2];
		struct AnimTex second;
		struct IconGroup4 *secondFrames[3];
		u32 terminator;
	} list = {0};
	list.first.numFrames = len(list.firstFrames);
	list.first.frameOffset = 1;
	list.firstFrames[0] = &textures[0];
	list.firstFrames[1] = &textures[1];
	list.second.numFrames = len(list.secondFrames);
	list.second.frameSkip = 1;
	for (unsigned int i = 0; i < len(list.secondFrames); i++)
	{
		list.secondFrames[i] = &textures[i];
	}
	list.terminator = (u32)&list.first;

	CTR_CycleTex_LEV(&list.first, 4);
	CTR_TEST_CHECK(list.first.frameCurr == 1 && (void *)list.first.ptrActiveTex == &textures[1],
	               "the first animation applies its offset and loops through frames");
	CTR_TEST_CHECK(list.second.frameCurr == 2 && (void *)list.second.ptrActiveTex == &textures[2],
	               "the next packed animation applies its frame skip");

	CTR_CycleTex_LEV(&list.first, 6);
	CTR_TEST_CHECK(list.second.frameCurr == 0 && (void *)list.second.ptrActiveTex == &textures[0],
	               "the later animation wraps without treating the terminator as an entry");

	CTR_TEST_SECTION("resident visibility decoders and render-list reset");
	u8 encoded[] = {2, 0x80, 0x01, (u8)-2, 0x40, 0};
	u8 decoded[6] = {0};
	const u8 expected[] = {0x80, 0x01, 0x40, 0x40, 0x40, 0};
	CTR_unknownMaybeThunk1(decoded, encoded);
	CTR_TEST_CHECK(memcmp(decoded, expected, sizeof(decoded)) == 0, "signed runs copy literals and repeat negative counts plus one");
	memset(decoded, 2, sizeof(decoded));
	CTR_unknownMaybeThunk2(decoded, encoded);
	CTR_TEST_CHECK(decoded[0] == 0x82 && decoded[1] == 3 && decoded[4] == 0x42 && decoded[5] == 2,
	               "visibility union preserves existing bits and stops before the sentinel");
	int visible = 0;
	int raw = 0x04;
	_Alignas(int) u8 packed[] = {(u8)-3, 0x10, 0};
	CTR_OrPackedVisList(&visible, &raw, sizeof(visible));
	CTR_OrPackedVisList(&visible, (void *)((uintptr_t)packed | 1), sizeof(visible));
	CTR_TEST_CHECK_EQ(visible, 0x10101014, "raw and compressed visibility retain shared exclusions");
	static struct GameTracker tracker;
	int destination;
	data.ptrRenderedQuadblockDestination_forEachPlayer[0] = &destination;
	memset(&tracker.LevRenderLists[0], 0xff, sizeof(tracker.LevRenderLists[0]));
	CTR_ClearRenderLists_1P2P(&tracker, 1);
	for (int i = 0; i < (int)len(tracker.LevRenderLists[0].list); i++)
	{
		CTR_TEST_CHECK(tracker.LevRenderLists[0].list[i].bspListStart == NULL &&
		               (void *)tracker.LevRenderLists[0].list[i].ptrQuadBlocksRendered == &destination,
		               "each single-player list resets its BSP and retains the player's output buffer");
	}
	CTR_TEST_CHECK(tracker.LevRenderLists[0].bspListStart_FullDynamic == NULL &&
	               tracker.LevRenderLists[0].ptrQuadBlocksRendered_FullDynamic == NULL, "dynamic lists are reset with the normal lists");
	data.ptrRenderedQuadblockDestination_again[0] = &destination;
	CTR_ClearRenderLists_3P4P(&tracker, 1);
	CTR_TEST_CHECK((void *)tracker.LevRenderLists[0].list[3].ptrQuadBlocksRendered == &destination &&
	               tracker.LevRenderLists[0].list[4].ptrQuadBlocksRendered == NULL, "split-screen resets four lists and disables the fifth output");

	CTR_TEST_SECTION("ghost string mapping treats high source bytes as unsigned");
	data.ghostScrambleData[0] = 0x1234;
	data.ghostScrambleData[1] = 0x80;
	data.ghostScrambleData[2] = 0x5678;
	data.ghostScrambleData[3] = 0x0255;
	data.ghostScrambleData[5] = 0xffff;
	char scrambled[5] = {0};
	CTR_ScrambleGhostString(scrambled, "\x80\x02\x55");
	CTR_TEST_CHECK(memcmp(scrambled, "\x12\x34\x56\x78", sizeof(scrambled)) == 0,
	               "single-byte and two-byte keys produce the mapped sequence and terminator");
	return CtrTest_Summary();
}
