#include <shared/ctr_test.h>
#include <string.h>
#include <common.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureBosses.c>

struct sData sdata_static;
struct Data data;

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID) { (void)registry; (void)levelID; return NULL; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode) { (void)track; (void)mode; return 0; }

static struct AdventureBoss s_boss;
static struct NativeCharacterMetadata s_custom;
static struct GameTracker s_tracker;

const struct AdventureBoss *AdventureSession_Boss(int bossID) { (void)bossID; return &s_boss; }
int AdventureSession_BossIdentity(int bossID) { return bossID; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	return s_custom.identity[0] != '\0' && strcmp(s_custom.identity, identity) == 0 ? &s_custom : NULL;
}
const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail) { (void)entry; (void)detail; return NULL; }
const char *LANG_GetString(s32 index)
{
	static char number[16];
	snprintf(number, sizeof(number), "T%d", (int)index);
	return index == LNG_EXPANDED_ADVENTURE_BOSS_CHALLENGE ? "{boss}'S CHALLENGE" : number;
}
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }

int main(void)
{
	enum { PURA_NAME = 7, PINSTRIPE_CHALLENGE = 42 };
	char text[64];
	sdata->gGT = &s_tracker;
	for (int i = 0; i <= NITROS_OXIDE; i++)
	{
		data.MetaDataCharacters[i].name_Debug = "other";
	}
	data.MetaDataCharacters[PURA].name_Debug = "pura";
	data.MetaDataCharacters[PURA].name_LNG_long = PURA_NAME;
	data.lng_challenge[ADV_BOSS_ID_CITADEL_CITY] = PINSTRIPE_CHALLENGE;

	CTR_TEST_SECTION("The original bosses");
	bool same = true;
	for (int boss = 0; boss < LOAD_ADV_HUB_COUNT; boss++)
	{
		s_boss = (struct AdventureBoss){.character = (uint8_t)AdventureRules_BossCharacter(boss)};
		same &= AdventureRules_OriginalBoss(&s_boss) == boss;
	}
	CTR_TEST_CHECK(same, "are told by their racer");
	CTR_TEST_CHECK(strcmp(AdventureBosses_Challenge(ADV_BOSS_ID_CITADEL_CITY, text, sizeof(text)), "T42") == 0, "and keep the game's texts");

	CTR_TEST_SECTION("Any other character");
	s_boss = (struct AdventureBoss){.character = PURA};
	CTR_TEST_CHECK(AdventureRules_OriginalBoss(&s_boss) == ADV_BOSS_NONE && strcmp(AdventureBosses_Name(&s_boss), "T7") == 0, "has their own name");
	CTR_TEST_CHECK(strcmp(AdventureBosses_Challenge(ADV_BOSS_ID_CITADEL_CITY, text, sizeof(text)), "T7'S CHALLENGE") == 0, "and challenge");
	AdventureBosses_Field(ADV_BOSS_ID_CITADEL_CITY, 1);
	CTR_TEST_CHECK(data.characterIDs[1] == PURA && !CustomCharacter_IsSelected(1), "and races as they are");

	CTR_TEST_SECTION("Custom characters");
	strcpy(s_custom.identity, "my.cat");
	strcpy(s_custom.name, "MY CAT");
	strcpy(s_custom.base, "pura");
	s_boss = (struct AdventureBoss){.character = PINSTRIPE, .custom = "my.cat"};
	CTR_TEST_CHECK(AdventureRules_OriginalBoss(&s_boss) == ADV_BOSS_NONE, "are never an original boss, even built on one");
	CTR_TEST_CHECK(strcmp(AdventureBosses_Challenge(ADV_BOSS_ID_CITADEL_CITY, text, sizeof(text)), "MY CAT'S CHALLENGE") == 0, "bring their name");
	AdventureBosses_Field(ADV_BOSS_ID_CITADEL_CITY, 2);
	CTR_TEST_CHECK(data.characterIDs[2] == PURA && CustomCharacter_IsSelected(2) && strcmp(sdata->customCharacters[2].identity, "my.cat") == 0, "and race as themselves");
	s_custom.identity[0] = '\0';
	AdventureBosses_Field(ADV_BOSS_ID_CITADEL_CITY, 2);
	CTR_TEST_CHECK(data.characterIDs[2] == PINSTRIPE && !CustomCharacter_IsSelected(2), "unless no longer installed, when the retail one takes their place");
	return CtrTest_Summary();
}
