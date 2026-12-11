#include <common.h>
#include <shared/ctr_test.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;

s32 MixRNG_Scramble(void)
{
	return 0;
}

void RECTMENU_DrawQuip(char *comment, s16 startX, s16 startY, s16 sizeX, s16 fontType, s16 textFlag, s16 boxFlag)
{
	(void)comment;
	(void)startX;
	(void)startY;
	(void)sizeX;
	(void)fontType;
	(void)textFlag;
	(void)boxFlag;
}

#include <game/UI/UI_VsQuip.c>

int main(void)
{
	sdata->gGT = &s_tracker;
	struct Driver driver = {0};
	struct Driver winner = {0};
	struct QuipStr strings[] = {{0x1b8, 0, 2}, {0x1b9, 0, 5}};
	struct QuipMeta meta = {0};
	meta.ptrQuipStrCurr = strings;
	meta.ptrQuipStrNext = strings + len(strings);

	CTR_TEST_SECTION("typed quip ranges and selection");
	UI_VsQuipAssign(&driver, &meta, NULL, 3);
	CTR_TEST_CHECK((void *)driver.EndOfRaceComment_ptrQuip == (void *)&strings[1], "highest priority string is selected from the owned range");
	CTR_TEST_CHECK(strings[1].priority == -5, "selected quip is marked in use");
	CTR_TEST_CHECK(driver.EndOfRaceComment_characterID == 3 && s_tracker.timerEndOfRaceVS == 300,
	               "race selection records the character and race cooldown");

	meta.flags = 4;
	winner.EndOfRaceComment_ptrQuip = NULL;
	UI_VsQuipAssign(&winner, &meta, &driver, 0);
	CTR_TEST_CHECK(winner.EndOfRaceComment_ptrQuip == NULL, "winner-only quips reject other drivers");
	meta.flags = 0;
	s_tracker.gameMode1 = BATTLE_MODE;
	UI_VsQuipAssign(&winner, &meta, NULL, 0);
	CTR_TEST_CHECK((void *)winner.EndOfRaceComment_ptrQuip == (void *)&strings[0] && s_tracker.timerEndOfRaceVS == 150,
	               "battle selects the unused alternative and its shorter cooldown");

	return CtrTest_Summary();
}
