#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureSave.c>

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRules rules;
	AdventureRules_InitRetail(&rules, &retail.source);

	struct AdventureProgress progress;
	memset(&progress, 0, sizeof(progress));
	int trophy = AdventureRules_FindEventByPad(&rules, ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE);
	int relic = AdventureRules_FindEventByPad(&rules, ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	AdventureProgress_Grant(&progress, &rules, trophy, 0);
	AdventureProgress_Grant(&progress, &rules, relic, ADV_RELIC_GOLD);
	AdventureProgress_OpenDoor(&progress, ADV_DOOR_BEACH_TO_GLACIER_PARK);

	CTR_TEST_SECTION("Round trip");
	struct AdventureSaveRecord record;
	AdventureSave_FromProgress(&record, "0123456789abcdef0123456789abcdef", 0xA1B2C3D4u, &progress);
	uint8_t bytes[ADV_SAVE_ENCODED_SIZE];
	AdventureSave_Encode(&record, bytes);
	struct AdventureSaveRecord decoded;
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, bytes), "an encoded record decodes");
	CTR_TEST_CHECK(strcmp(decoded.rulesId, record.rulesId) == 0 && decoded.rulesDigest == 0xA1B2C3D4u, "the rules reference survives");
	CTR_TEST_CHECK(memcmp(decoded.granted, record.granted, sizeof(record.granted)) == 0 &&
	                   memcmp(decoded.doorOpened, record.doorOpened, sizeof(record.doorOpened)) == 0,
	               "collected rewards and doors survive");

	CTR_TEST_SECTION("Progress rebuilt against the rules");
	struct AdventureProgress rebuilt;
	AdventureSave_ToProgress(&decoded, &rules, &rebuilt);
	CTR_TEST_CHECK(AdventureProgress_IsGranted(&rebuilt, trophy, 0) && AdventureProgress_IsGranted(&rebuilt, relic, ADV_RELIC_GOLD) &&
	                   !AdventureProgress_IsGranted(&rebuilt, relic, ADV_RELIC_SAPPHIRE),
	               "the same positions are collected");
	CTR_TEST_CHECK(AdventureProgress_IsDoorOpen(&rebuilt, ADV_DOOR_BEACH_TO_GLACIER_PARK) && !AdventureProgress_IsDoorOpen(&rebuilt, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY),
	               "the same doors are open");
	CTR_TEST_CHECK_EQ(rebuilt.completed, progress.completed, "the totals are derived again");
	CTR_TEST_CHECK_EQ(rebuilt.totals.trophies, progress.totals.trophies, "trophy totals match");

	CTR_TEST_SECTION("Damaged records");
	uint8_t damaged[ADV_SAVE_ENCODED_SIZE];
	memcpy(damaged, bytes, sizeof(damaged));
	damaged[0] = ADV_SAVE_VERSION + 1;
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "another version is refused");
	memcpy(damaged, bytes, sizeof(damaged));
	damaged[ADV_SAVE_RULES_ID_SIZE] = 'x';
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "an id without terminator is refused");
	memcpy(damaged, bytes, sizeof(damaged));
	damaged[ADV_SAVE_ENCODED_SIZE - 1] = 2;
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "a flag that is not 0 or 1 is refused");

	return CtrTest_Summary();
}
