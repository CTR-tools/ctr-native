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
	int trophy = RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE);
	int relic = RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	AdventureProgress_Grant(&progress, &rules, trophy, 0);
	AdventureProgress_Grant(&progress, &rules, relic, ADV_RELIC_GOLD);
	AdventureProgress_OpenDoor(&progress, ADV_DOOR_BEACH_TO_GLACIER_PARK);
	progress.secrets[ADV_HUB_GLACIER_PARK][ADV_RULES_ARENA_PORTAL] = (struct AdventureSecrets){.destination = true};
	progress.secrets[ADV_HUB_CITADEL_CITY][0] = (struct AdventureSecrets){.rewards = true};
	progress.secrets[ADV_HUB_CITADEL_CITY][1] = (struct AdventureSecrets){.destination = true, .rewards = true};

	CTR_TEST_SECTION("Round trip");
	struct AdventureSaveRecord record;
	AdventureSave_FromProgress(&record, &progress);
	record.rulesDigest = 0xA1B2C3D4u;
	record.summary = (struct AdventureSummary){.trophies = 3, .keys = 1, .relics = 2, .percent = 101};
	record.origin = (struct AdventureOrigin){.randomized = true, .details = {.name = "Mine", .author = "Ann"}};
	uint8_t bytes[ADV_SAVE_ENCODED_SIZE];
	AdventureSave_Encode(&record, bytes);
	struct AdventureSaveRecord decoded;
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, bytes), "an encoded record decodes");
	CTR_TEST_CHECK(decoded.rulesDigest == 0xA1B2C3D4u, "the rules fingerprint survives");
	CTR_TEST_CHECK(decoded.summary.trophies == 3 && decoded.summary.keys == 1 && decoded.summary.relics == 2 && decoded.summary.percent == 101,
	               "the summary survives");
	CTR_TEST_CHECK(memcmp(decoded.granted, record.granted, sizeof(record.granted)) == 0 &&
	                   memcmp(decoded.doorOpened, record.doorOpened, sizeof(record.doorOpened)) == 0,
	               "collected rewards and doors survive");
	CTR_TEST_CHECK(decoded.origin.randomized && strcmp(decoded.origin.details.name, "Mine") == 0 && strcmp(decoded.origin.details.author, "Ann") == 0,
	               "so does its origin");

	CTR_TEST_SECTION("Progress rebuilt against the rules");
	struct AdventureProgress rebuilt;
	AdventureSave_ToProgress(&decoded, &rules, &rebuilt);
	CTR_TEST_CHECK(AdventureProgress_IsGranted(&rebuilt, trophy, 0) && AdventureProgress_IsGranted(&rebuilt, relic, ADV_RELIC_GOLD) &&
	                   !AdventureProgress_IsGranted(&rebuilt, relic, ADV_RELIC_SAPPHIRE),
	               "the same positions are collected");
	CTR_TEST_CHECK(AdventureProgress_IsDoorOpen(&rebuilt, ADV_DOOR_BEACH_TO_GLACIER_PARK) && !AdventureProgress_IsDoorOpen(&rebuilt, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY),
	               "the same doors are open");
	CTR_TEST_CHECK(memcmp(rebuilt.secrets, progress.secrets, sizeof(rebuilt.secrets)) == 0, "the portals keep their secrets");
	CTR_TEST_CHECK_EQ(rebuilt.completed, progress.completed, "the totals are derived again");
	CTR_TEST_CHECK_EQ(rebuilt.totals.trophies, progress.totals.trophies, "trophy totals match");

	CTR_TEST_SECTION("Arena losses and version 2");
	bytes[0] = ADV_SAVE_VERSION_SECRETS;
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, bytes) && decoded.arenaLosses[ADV_HUB_GLACIER_PARK] == 0 &&
	               decoded.secrets[ADV_HUB_GLACIER_PARK][ADV_RULES_ARENA_PORTAL].destination, "version 2 preserves secrets and starts with zero losses");
	progress.arenaLosses[ADV_HUB_GLACIER_PARK] = 10;
	AdventureSave_FromProgress(&record, &progress);
	AdventureSave_Encode(&record, bytes);
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, bytes), "the new record decodes");
	AdventureSave_ToProgress(&decoded, &rules, &rebuilt);
	CTR_TEST_CHECK(rebuilt.arenaLosses[ADV_HUB_GLACIER_PARK] == 10 && memcmp(rebuilt.secrets, progress.secrets, sizeof(progress.secrets)) == 0,
	               "losses and secrets survive together");

	CTR_TEST_SECTION("Version 3");
	record.origin.randomized = true;
	AdventureSave_Encode(&record, bytes);
	bytes[0] = ADV_SAVE_VERSION_LOSSES;
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, bytes) && decoded.arenaLosses[ADV_HUB_GLACIER_PARK] == 10 && !decoded.origin.randomized,
	               "a record from before origins keeps the rest");
	bytes[0] = ADV_SAVE_VERSION;

	CTR_TEST_SECTION("Version 1");
	uint8_t older[ADV_SAVE_REWARDS_ENCODED_SIZE];
	memcpy(older, bytes, sizeof(older));
	older[0] = ADV_SAVE_VERSION_REWARDS;
	static const struct AdventureSecrets nothingHidden[LOAD_ADV_HUB_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
	CTR_TEST_CHECK(AdventureSave_Decode(&decoded, older) && memcmp(decoded.granted, record.granted, sizeof(record.granted)) == 0 &&
	                   memcmp(decoded.secrets, nothingHidden, sizeof(nothingHidden)) == 0,
	               "an older record keeps its rewards and hides nothing");

	CTR_TEST_SECTION("Damaged records");
	uint8_t damaged[ADV_SAVE_ENCODED_SIZE];
	memcpy(damaged, bytes, sizeof(damaged));
	damaged[0] = ADV_SAVE_VERSION + 1;
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "another version is refused");
	memcpy(damaged, bytes, sizeof(damaged));
	damaged[ADV_SAVE_REWARDS_ENCODED_SIZE - 1] = 2;
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "a flag that is not 0 or 1 is refused");

	memcpy(damaged, bytes, sizeof(damaged));
	damaged[ADV_SAVE_LOSSES_ENCODED_SIZE - 1] = ADV_SAVE_SECRET_DESTINATION + ADV_SAVE_SECRET_REWARDS + 1;
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "so is an unknown secret");

	memcpy(damaged, bytes, sizeof(damaged));
	memset(&damaged[ADV_SAVE_ENCODED_SIZE - NATIVE_ADVENTURE_TEXT_SIZE], 'A', NATIVE_ADVENTURE_TEXT_SIZE);
	CTR_TEST_CHECK(!AdventureSave_Decode(&decoded, damaged), "and a text without an end");

	return CtrTest_Summary();
}
