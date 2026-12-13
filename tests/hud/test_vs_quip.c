#include <common.h>
#include <character_reference.h>
#include <platform/custom-characters/native_character_library.h>
#include <shared/ctr_test.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static char s_quip[128];

s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
const char *LANG_GetString(s32 index) { return sdata->lngStrings[index]; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity) { (void)identity; return NULL; }
struct CharacterReference Character_FromDriver(int driver) { return (struct CharacterReference){.baseID = data.characterIDs[driver]}; }

s32 MixRNG_Scramble(void)
{
	return 0;
}

void RECTMENU_DrawQuip(char *comment, s16 startX, s16 startY, s16 sizeX, s16 fontType, s16 textFlag, s16 boxFlag)
{
	snprintf(s_quip, sizeof(s_quip), "%s", comment);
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

	CTR_TEST_SECTION("the racer a quip names");
	enum { QUIP, PURA_NAME, ATTACKER = 1 };
	char *texts[] = {[QUIP] = "{%s}", [PURA_NAME] = "PURA"};
	struct QuipStr named[] = {{QUIP, 1, 2}};
	struct Thread thread = {.object = &driver};
	sdata->lngStrings = texts;
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++) { data.MetaDataCharacters[i].name_Debug = "other"; }
	data.MetaDataCharacters[PURA].name_LNG_long = PURA_NAME;
	data.characterIDs[ATTACKER] = PURA;
	driver.EndOfRaceComment_ptrQuip = (void *)named;
	driver.EndOfRaceComment_characterID = ATTACKER;
	s_tracker.threadBuckets[0].thread = &thread;
	s_tracker.pushBuffer[0].rect = (RECT){0, 0, 512, 216};
	UI_VsQuipDrawAll();
	CTR_TEST_CHECK(strcmp(s_quip, "{PURA}") == 0, "is the one driving in the attacker's slot");

	return CtrTest_Summary();
}
