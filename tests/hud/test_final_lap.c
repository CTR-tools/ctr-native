#include <shared/ctr_test.h>
#include <common.h>
#include <game/UI/UI_FinalLap.c>

struct sData sdata_static;
static struct GameTracker game;
static char *strings[LNG_FINAL_LAP + 1];
static u32 tables[len(sdata->finalLapTextTimer)];
static int draws;
static s16 lastX;
static s16 lastY;
static u32 *lastTable;

void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	CTR_TEST_CHECK(text == strings[LNG_FINAL_LAP] && font == FONT_BIG && flags == (s16)(JUSTIFY_CENTER | ORANGE),
	               "the banner keeps its localized text and style");
	lastX = x;
	lastY = y;
	lastTable = ot;
	draws++;
}

static void TestTimeline(void)
{
	game.backBuffer = &game.db[0];
	struct NativeScreenGroup groups[len(sdata->finalLapTextTimer)];
	int previousX = 0;
	game.pushBuffer[0].rect.w = 511;
	game.pushBuffer[0].rect.h = 240;
	sdata->finalLapTextTimer[0] = UI_FINAL_LAP_FRAMES;
	CTR_TEST_CHECK_EQ(UI_FINAL_LAP_FRAMES, 90, "the original animation runs for 90 updates");
	for (int tick = 0; tick < 90; tick++)
	{
		const struct FinalLapFrame frame = UI_FinalLap_Advance(&game);
		const int expectedX = tick <= 10 ? 611 + tick * (255 - 611) / 10 :
		                      tick <= 80 ? 255 : 255 + (tick - 80) * (-100 - 255) / 10;
		CTR_TEST_CHECK_EQ(sdata->finalLapTextTimer[0], 89 - tick, "preparation advances once without a draw");
		for (int repeat = 0; repeat < 3; repeat++)
		{
			draws = 0;
			size_t count = UI_FinalLap_Draw(&game, &frame, groups);
			bool moving = tick > 0 && expectedX != previousX;
			CTR_TEST_CHECK(count == (size_t)moving && (!moving || (groups[0].dx == expectedX - previousX && !groups[0].dy)),
			               "only the active slide publishes its exact displacement");
			CTR_TEST_CHECK_EQ(draws, 1, "only the active viewport draws");
			CTR_TEST_CHECK(lastX == expectedX && lastY == 60, "the original slide and hold positions survive redraws");
			CTR_TEST_CHECK_EQ(sdata->finalLapTextTimer[0], 89 - tick, "drawing leaves the timer unchanged");
		}
		previousX = expectedX;
	}
	const struct FinalLapFrame expired = UI_FinalLap_Advance(&game);
	draws = 0;
	UI_FinalLap_Draw(&game, &expired, NULL);
	CTR_TEST_CHECK_EQ(draws, 0, "the banner disappears on the update after its last visible frame");
}

static void TestCapturedWidth(void)
{
	game.pushBuffer[0].rect = (RECT){0, 0, 512, 240};
	sdata->finalLapTextTimer[0] = UI_FINAL_LAP_FRAMES;
	const struct FinalLapFrame entry = UI_FinalLap_Advance(&game);
	game.pushBuffer[0].rect.w = 256;
	UI_FinalLap_Draw(&game, &entry, NULL);
	CTR_TEST_CHECK_EQ(lastX, 612, "the banner uses the captured viewport width");
	CTR_TEST_CHECK_EQ(sdata->finalLapTextTimer[0], 89, "drawing never advances the timer");
}

static void TestSplitScreen(void)
{
	for (size_t i = 0; i < len(tables); i++)
	{
		game.pushBuffer[i].ptrOT = &tables[i];
		game.pushBuffer[i].rect.w = 256;
		game.pushBuffer[i].rect.h = 120;
		sdata->finalLapTextTimer[i] = UI_FINAL_LAP_FRAMES;
	}
	const struct FinalLapFrame first = UI_FinalLap_Advance(&game);
	(void)UI_FinalLap_Advance(&game);
	draws = 0;
	UI_FinalLap_Draw(&game, &first, NULL);
	CTR_TEST_CHECK_EQ(draws, 4, "all four banners survive a skipped presentation");
	CTR_TEST_CHECK(lastTable == &tables[3] && lastX == 356 && lastY == 30, "the saved pose uses the fourth viewport's ordering table");
	CTR_TEST_CHECK_EQ(sdata->finalLapTextTimer[3], 88, "drawing an older pose does not rewind the timer");
}

int main(void)
{
	sdata->lngStrings = strings;
	strings[LNG_FINAL_LAP] = "Final lap";
	TestTimeline();
	TestCapturedWidth();
	TestSplitScreen();
	return CtrTest_Summary();
}
