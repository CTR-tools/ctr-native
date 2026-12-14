#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>

struct sData sdata_static;
struct Data data;
struct OverlayDATA_232 D232;

#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/adventure-rules/AdventureRetailBits.c>
#include <game/adventure-rules/AdventureSave.c>
#include <game/adventure-rules/AdventureSession.c>
#include <game/adventure-rules/AdventureSlots.c>
#include <game/adventure-rules/AdventureRulesFiles.c>

// Stands in for the rules files: one result, and the rules to hand out when it is OK.
static enum NativeAdventureRulesStorageResult s_storageResult;
static struct AdventureRules s_storedRules;
// Which slots have a rules file.
static bool s_files[MEMCARD_ADV_PROFILE_COUNT];
static bool s_writeFails;

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Save(int slot, const struct AdventureRules *rules, uint32_t *digest)
{
	(void)rules;
	if (s_writeFails)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	(void)slot;
	*digest = 77;
	return NATIVE_ADVENTURE_RULES_OK;
}

void NativeAdventureRulesStorage_Finish(int slot, const uint32_t *previous, const uint32_t *next, bool committed)
{
	(void)previous;
	if (committed)
	{
		s_files[slot] = next != NULL;
	}
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Load(int slot, uint32_t digest, struct AdventureRules *rules)
{
	(void)slot;
	(void)digest;
	*rules = s_storedRules;
	return s_storageResult;
}

enum NativeAdventureRulesStorageResult NativeAdventureRulesStorage_Import(const char *path, struct AdventureRules *rules,
                                                                          struct NativeAdventureDetails *details, struct NativeAdventureRulesError *error)
{
	*details = (struct NativeAdventureDetails){0};
	snprintf(details->name, sizeof(details->name), "%s", path);
	memset(error, 0, sizeof(*error));
	*rules = s_storedRules;
	return s_storageResult;
}

enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Load(const char *id, struct AdventureRules *rules, struct NativeAdventureDetails *details,
                                                                   struct NativeAdventureRulesError *error)
{
	return NativeAdventureRulesStorage_Import(id, rules, details, error);
}

static int s_librarySaves;
static struct NativeAdventureDetails s_savedDetails;
enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Save(char id[NATIVE_FILE_NAME_SIZE], const struct AdventureRules *rules,
                                                                   const struct NativeAdventureDetails *details)
{
	(void)id;
	(void)rules;
	s_librarySaves++;
	s_savedDetails = *details;
	return s_writeFails ? NATIVE_ADVENTURE_RULES_IO_ERROR : NATIVE_ADVENTURE_RULES_OK;
}

static bool BossGarageOpen(int hubLevel)
{
	return AdventureSession_Met(AdventureSession_BossEvent(hubLevel));
}

static int ActivePercent(void)
{
	struct AdventureSummary summary;
	AdventureSession_Summary(GAME_ADV_PROGRESS.rewards, &summary);
	return summary.percent;
}

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	for (int level = 0; level < ADV_RULES_RETAIL_LEVEL_COUNT; level++)
	{
		data.metaDataLEV[level].ctrTokenGroupID = retail.colors[level];
		data.metaDataLEV[level].numTrophiesToOpen = retail.trophiesToOpen[level];
	}
	memcpy(data.advHubTrackIDs, retail.hubTracks, sizeof(retail.hubTracks));
	memcpy(data.advCupTrackIDs, retail.source.cupTrackIDs, sizeof(data.advCupTrackIDs));
	memcpy(D232.keysNeededByHub, retail.keysNeeded, sizeof(retail.keysNeeded));

	CTR_TEST_SECTION("Session follows the slot's reward bits");
	CTR_TEST_CHECK(!BossGarageOpen(N_SANITY_BEACH), "a new slot has every boss garage closed");
	for (int i = 0; i < ADV_RULES_HUB_PORTAL_COUNT; i++)
	{
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_TROPHY + retail.hubTracks[i]);
		CTR_TEST_CHECK(BossGarageOpen(N_SANITY_BEACH) == (i == ADV_RULES_HUB_PORTAL_COUNT - 1),
		               "the beach garage opens with its fourth trophy and not before");
	}
	CTR_TEST_CHECK(!BossGarageOpen(THE_LOST_RUINS), "other hubs stay closed");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	CTR_TEST_CHECK(!BossGarageOpen(N_SANITY_BEACH), "a slot reset closes the garage again");

	CTR_TEST_SECTION("Oxide's garage");
	for (int key = 0; key < ADV_REWARD_BOSS_KEY_COUNT; key++)
	{
		CTR_TEST_CHECK(!BossGarageOpen(GEM_STONE_VALLEY), "Oxide stays closed until every key is held");
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_BOSS_KEY + key);
	}
	CTR_TEST_CHECK(BossGarageOpen(GEM_STONE_VALLEY), "Oxide opens with the fourth key");
	CTR_TEST_CHECK(AdventureSession_Progress()->totals.keys == ADV_REWARD_BOSS_KEY_COUNT, "the session progress counts the keys");

	CTR_TEST_SECTION("Race destinations");
	bool samePads = true;
	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		samePads &= AdventureSession_RaceDestination(retail.hubTracks[slot]) == retail.hubTracks[slot];
	}
	CTR_TEST_CHECK(samePads, "retail pads play the track of their own number");
	CTR_TEST_CHECK_EQ(AdventureSession_RaceDestination(SLIDE_COLISEUM), SLIDE_COLISEUM, "a relic-only pad plays its own track");
	CTR_TEST_CHECK_EQ(AdventureSession_RaceDestination(SKULL_ROCK), SKULL_ROCK, "a pad without a race event plays the track of its number");
	RetailFixture_Portal(&retail, &s_retailRules, CRASH_COVE)->level = ROO_TUBES;
	CTR_TEST_CHECK_EQ(AdventureSession_RaceDestination(CRASH_COVE), ROO_TUBES, "a reassigned destination is read from the portal");
	CTR_TEST_SECTION("Gem cup tracks");
	bool sameCups = true;
	for (int race = 0; race < ADV_REWARD_GEM_COUNT * ADV_RULES_CUP_RACE_COUNT; race++)
	{
		sameCups &= AdventureSession_CupTrack(race / ADV_RULES_CUP_RACE_COUNT, race % ADV_RULES_CUP_RACE_COUNT) == data.advCupTrackIDs[race];
	}
	CTR_TEST_CHECK(sameCups, "the original cups race on the game's own tracks");
	struct AdventureRules otherCups = s_retailRules;
	otherCups.cupTracks[ADV_REWARD_GEM_COUNT - 1][2] = TURBO_TRACK;
	CTR_TEST_CHECK_EQ(AdventureSession_RaceLaps(true), ADV_RULES_RACE_LAPS, "the original cups race three laps");
	otherCups.oneLapCups = true;
	AdventureSession_BeginCustom(&otherCups);
	CTR_TEST_CHECK_EQ(AdventureSession_CupTrack(ADV_REWARD_GEM_COUNT - 1, 2), TURBO_TRACK, "a custom adventure races its own");
	CTR_TEST_CHECK_EQ(AdventureSession_RaceLaps(true), 1, "and can shorten them to a lap");
	CTR_TEST_CHECK_EQ(AdventureSession_RaceLaps(false), ADV_RULES_RACE_LAPS, "which leaves every other race alone");
	CTR_TEST_CHECK_EQ(AdventureSession_CupHub(), GEM_STONE_VALLEY, "a cup returns to Gem Stone Valley");
	RetailFixture_Portal(&retail, &otherCups, TIGER_TEMPLE)->level = (int16_t)AdventureRules_CupLevel(1);
	AdventureSession_BeginCustom(&otherCups);
	CTR_TEST_CHECK_EQ(AdventureSession_EnterPad(TIGER_TEMPLE), AdventureRules_CupLevel(1), "a race pad can hold a cup");
	CTR_TEST_CHECK(AdventureSession_CupHub() == THE_LOST_RUINS && AdventureSession_PadOfLevel(AdventureRules_CupLevel(1)) == TIGER_TEMPLE,
	               "which then returns to that pad, in its hub");
	AdventureSession_EndCustom();
	CTR_TEST_SECTION("Relic grades");
	int gradeMismatches = 0;
	for (int combo = 0; combo < 8; combo++)
	{
		memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
		bool sapphire = combo & 1;
		bool gold = combo & 2;
		bool platinum = combo & 4;
		for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT; i++)
		{
			if (sapphire) { UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC + i); }
			if (gold) { UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_GOLD_RELIC + i); }
			if (platinum) { UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_PLATINUM_RELIC + i); }
		}
		// What the clock and the HUD worked out from the bits.
		int legacyNext = gold || platinum ? ADV_RELIC_PLATINUM : (sapphire ? ADV_RELIC_GOLD : ADV_RELIC_SAPPHIRE);
		int legacyBest = platinum ? ADV_RELIC_PLATINUM : (gold ? ADV_RELIC_GOLD : (sapphire ? ADV_RELIC_SAPPHIRE : -1));
		gradeMismatches += AdventureSession_RelicNext(CRASH_COVE) != legacyNext;
		gradeMismatches += AdventureSession_RelicBest(CRASH_COVE) != legacyBest;
	}
	CTR_TEST_CHECK_EQ(gradeMismatches, 0, "relic grades follow the owned relic bits as the clock and HUD did");

	CTR_TEST_SECTION("Finale and complete relic sets");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	CTR_TEST_CHECK(!AdventureSession_FinaleWon(), "the finale is not won on a new slot");
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_BEAT_OXIDE_SECOND_BOSS);
	CTR_TEST_CHECK(AdventureSession_FinaleWon(), "the second Oxide win marks the finale");
	CTR_TEST_CHECK(!AdventureSession_AllRelicsOfGrade(ADV_RELIC_SAPPHIRE), "no relics is not a complete set");
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT; i++)
	{
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC + i);
	}
	CTR_TEST_CHECK(AdventureSession_AllRelicsOfGrade(ADV_RELIC_SAPPHIRE), "every sapphire relic is a complete set");
	CTR_TEST_CHECK(!AdventureSession_AllRelicsOfGrade(ADV_RELIC_GOLD), "sapphire relics alone are not a gold set");

	CTR_TEST_SECTION("Pause page reads");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_TROPHY + TIGER_TEMPLE);
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_CTR_TOKEN + TIGER_TEMPLE);
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_GEM + 2);
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_PURPLE_TOKEN);
	CTR_TEST_CHECK(AdventureSession_PadWon(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE), "the trophy of a track is read by its pad");
	CTR_TEST_CHECK(!AdventureSession_PadWon(ADV_EVENT_TROPHY_RACE, COCO_PARK), "another track has no trophy");
	CTR_TEST_CHECK(AdventureSession_PadWon(ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE), "the CTR token of a track is read by its pad");
	CTR_TEST_CHECK(AdventureSession_PadWon(ADV_EVENT_GEM_CUP, ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + 2) &&
	                   !AdventureSession_PadWon(ADV_EVENT_GEM_CUP, ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + 1),
	               "gems are read by cup");
	CTR_TEST_CHECK(AdventureSession_PadWon(ADV_EVENT_CRYSTAL_ARENA, SKULL_ROCK) && !AdventureSession_PadWon(ADV_EVENT_CRYSTAL_ARENA, RAMPAGE_RUINS),
	               "the first purple token belongs to the beach arena");

	CTR_TEST_SECTION("Completion percent");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_TROPHY + TIGER_TEMPLE);
	CTR_TEST_CHECK_EQ(ActivePercent(), 2, "the retail adventure keeps the retail points");

	CTR_TEST_SECTION("Granting rewards");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	CTR_TEST_CHECK(AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0), "a first trophy is granted");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_TROPHY + TIGER_TEMPLE), "it lands on the retail trophy bit");
	CTR_TEST_CHECK(!AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0), "a second grant reports nothing new");
	CTR_TEST_CHECK(!AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, SLIDE_COLISEUM, 0), "a track without a trophy grants nothing");

	CTR_TEST_CHECK(AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_GOLD), "a gold relic is granted without the sapphire one");
	CTR_TEST_CHECK(!CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC + TIGER_TEMPLE), "grades are independent");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_GOLD_RELIC + TIGER_TEMPLE), "it lands on the gold relic bit");

	CTR_TEST_CHECK(AdventureSession_Grant(AdventureSession_BossEventByID(1), 0), "the second boss grants a key");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_BOSS_KEY + 1), "it lands on that hub's key bit");
	CTR_TEST_CHECK(AdventureSession_Grant(AdventureSession_BossEventByID(ADV_REWARD_BOSS_KEY_COUNT), 0), "Oxide's first win is granted");
	CTR_TEST_CHECK((GAME_ADV_PROGRESS.rewards[ADV_PROGRESS_WORD_STORY] & ADV_REWARD_OXIDE_FIRST_WIN_FLAGS) == ADV_REWARD_OXIDE_FIRST_WIN_FLAGS,
	               "it sets both story flags");
	CTR_TEST_CHECK(!AdventureSession_Grant(AdventureSession_BossEventByID(ADV_REWARD_BOSS_KEY_COUNT), 0), "Oxide's first win is granted once");

	CTR_TEST_CHECK(AdventureSession_GrantPad(ADV_EVENT_CRYSTAL_ARENA, SKULL_ROCK, 0), "the beach arena grants its token");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_PURPLE_TOKEN), "on the first purple token bit");
	CTR_TEST_CHECK(AdventureSession_GrantPad(ADV_EVENT_GEM_CUP, ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + 3, 0), "a gem cup grants its gem");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_GEM + 3), "on that cup's gem bit");

	CTR_TEST_SECTION("Podium prize");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0);
	CTR_TEST_CHECK_EQ(AdventureSession_ShowPrize(), STATIC_TROPHY, "a trophy shows the trophy");
	AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_SAPPHIRE);
	CTR_TEST_CHECK_EQ(AdventureSession_ShowPrize(), STATIC_RELIC, "a sapphire relic shows the relic");
	AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_GOLD);
	CTR_TEST_CHECK_EQ(AdventureSession_ShowPrize(), STATIC_RELIC, "a gold relic shows the relic");
	AdventureSession_Grant(AdventureSession_BossEventByID(1), 0);
	CTR_TEST_CHECK_EQ(AdventureSession_ShowPrize(), STATIC_KEY, "a boss shows its key");
	CTR_TEST_CHECK(AdventureSession_PodiumBeatBoss(), "and its podium follows a boss win");
	AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_PLATINUM);
	AdventureSession_ShowPrize();
	CTR_TEST_CHECK(!AdventureSession_PodiumBeatBoss(), "a later race podium does not");

	CTR_TEST_SECTION("Relic awards");
	bool newSapphire;
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	CTR_TEST_CHECK(AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_PLATINUM, &newSapphire) == ADV_RELIC_PLATINUM && newSapphire,
	               "a first retail platinum also earns sapphire");
	AdventureSession_ShowPrize();
	CTR_TEST_CHECK(AdventureSession_Award()->count == 1 && AdventureSession_PodiumReward() == ADV_REWARD_KIND_RELIC_PLATINUM &&
	               AdventureSession_PadWon(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE), "retail shows only the best new relic");

	int relicCounts[ADV_RULES_RELIC_GRADE_COUNT];
	AdventureSession_RelicCounts(relicCounts);
	CTR_TEST_CHECK(relicCounts[ADV_RELIC_SAPPHIRE] == 0 && relicCounts[ADV_RELIC_GOLD] == 0 && relicCounts[ADV_RELIC_PLATINUM] == 1,
	               "retail pause counts only the best grade per track");

	CTR_TEST_SECTION("Bosses");
	for (int bossID = 0; bossID <= ADV_BOSS_ID_OXIDE_FINAL; bossID++)
	{
		CTR_TEST_CHECK_EQ(AdventureSession_BossIdentity(bossID), bossID, "the original bosses are themselves");
	}
	CTR_TEST_CHECK_EQ(AdventureSession_BossHomeTrack(ADV_BOSS_KOMODO_JOE), DRAGON_MINES, "and race on their tracks");

	CTR_TEST_SECTION("Custom adventure");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	struct AdventureRules custom;
	AdventureRules_InitRetail(&custom, &retail.source);
	custom.bosses[ADV_HUB_N_SANITY_BEACH].character = NITROS_OXIDE;
	custom.bosses[ADV_HUB_GEM_STONE_VALLEY].character = PAPU_PAPU;
	custom.bosses[ADV_HUB_GLACIER_PARK].character = PURA;
	strcpy(custom.bosses[ADV_HUB_CITADEL_CITY].custom, "my.pinstripe");
	AdventureSession_BeginCustom(&custom);
	CTR_TEST_CHECK_EQ(AdventureSession_BossIdentity(0), ADV_BOSS_ID_OXIDE, "Oxide in a hub garage sounds like Oxide");
	CTR_TEST_CHECK_EQ(AdventureSession_BossIdentity(ADV_BOSS_ID_OXIDE_FINAL), ADV_BOSS_PAPU_PAPU - ADV_BOSS_RIPPER_ROO,
	                  "a final boss that is not Oxide keeps their own name");
	CTR_TEST_CHECK(AdventureSession_BossIdentity(2) == 2 && AdventureSession_BossIdentity(3) == 3, "who never was a boss takes the sounds of the garage's own");
	CTR_TEST_CHECK_EQ(AdventureSession_BossEventByID(0), AdventureRules_FindEvent(&custom, ADV_EVENT_BOSS, ADV_HUB_N_SANITY_BEACH, ADV_RULES_OXIDE_PORTAL),
	                  "the reward stays with the garage");
	AdventureSession_EndCustom();
	AdventureRules_InitRetail(&custom, &retail.source);
	CTR_TEST_CHECK_EQ(AdventureSession_ShownPositions(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE)), 1, "a retail pad shows one relic");
	AdventureSession_BeginCustom(&custom);
	CTR_TEST_CHECK_EQ(AdventureSession_ShownPositions(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE)), ADV_RULES_RELIC_GRADE_COUNT,
	                  "a custom pad shows every position");
	int customRelic = RetailFixture_FindEventByPad(&retail, &custom, ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	uint8_t *positions = custom.events[customRelic].positions;
	positions[ADV_RELIC_SAPPHIRE] = ADV_REWARD_KIND_TROPHY;
	positions[ADV_RELIC_GOLD] = ADV_REWARD_KIND_TOKEN_BLUE;
	positions[ADV_RELIC_PLATINUM] = ADV_REWARD_KIND_TOKEN_BLUE;
	AdventureSession_BeginCustom(&custom);
	CTR_TEST_CHECK_EQ(AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_PLATINUM, &newSapphire), ADV_RELIC_PLATINUM,
	                  "one finish can earn every tier");
	AdventureSession_RelicCounts(relicCounts);
	CTR_TEST_CHECK(relicCounts[ADV_RELIC_SAPPHIRE] == 0 && relicCounts[ADV_RELIC_GOLD] == 0 && relicCounts[ADV_RELIC_PLATINUM] == 0,
	               "a platinum time that gives a trophy and tokens adds no relics");
	s16 groupModel = AdventureSession_ShowPrize();
	const struct AdventureAward *award = AdventureSession_Award();
	CTR_TEST_CHECK(award->count == ADV_RULES_RELIC_GRADE_COUNT && !memcmp(positions, award->rewards, award->count),
	               "all prizes keep tier order including two identical tokens");
	AdventureSession_ArriveAtHub(THE_LOST_RUINS, &groupModel);
	CTR_TEST_CHECK(groupModel == STATIC_TOKEN && award->count == ADV_RULES_RELIC_GRADE_COUNT && AdventureSession_TakeHudPrize() == NOFUNC,
	               "arrival preserves the whole group for one ceremony");
	AdventureSession_SetFlying(1, true);
	AdventureSession_SetFlying(2, true);
	AdventureSession_SetFlying(1, false);
	CTR_TEST_CHECK(!AdventureSession_IsFlying(1) && AdventureSession_IsFlying(2), "identical tokens land independently");
	CTR_TEST_CHECK(AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_PLATINUM, &newSapphire) < 0 && !newSapphire,
	               "a repeat earns no tiers");
	positions[ADV_RELIC_PLATINUM] = ADV_REWARD_KIND_NONE;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_SAPPHIRE, &newSapphire);
	AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_PLATINUM, &newSapphire);
	CTR_TEST_CHECK(!newSapphire && AdventureSession_ShowPrize() == STATIC_TOKEN && award->count == 1 &&
	               award->rewards[0] == ADV_REWARD_KIND_TOKEN_BLUE && AdventureSession_RelicBest(TIGER_TEMPLE) == ADV_RELIC_PLATINUM,
	               "owned and empty positions are omitted while the time still earns platinum");
	positions[ADV_RELIC_SAPPHIRE] = ADV_REWARD_KIND_RELIC_GOLD;
	positions[ADV_RELIC_GOLD] = ADV_REWARD_KIND_RELIC_SAPPHIRE;
	const int ctr = AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE);
	const int originalToken = custom.events[ctr].positions[0];
	custom.events[ctr].positions[0] = ADV_REWARD_KIND_RELIC_GOLD;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_GrantRelics(TIGER_TEMPLE, ADV_RELIC_PLATINUM, &newSapphire);
	AdventureSession_Grant(ctr, 0);
	AdventureSession_RelicCounts(relicCounts);
	CTR_TEST_CHECK(relicCounts[ADV_RELIC_SAPPHIRE] == 1 && relicCounts[ADV_RELIC_GOLD] == 2 && relicCounts[ADV_RELIC_PLATINUM] == 0,
	               "custom pause counts both prizes on one track and the gold relic from a CTR challenge");
	custom.events[ctr].positions[0] = originalToken;
	AdventureRules_RemoveEvent(&custom, customRelic);
	AdventureSession_BeginCustom(&custom);
	int trophy = AdventureSession_PadEvent(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE);
	CTR_TEST_CHECK(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE) == -1, "the session reads the custom rules");
	CTR_TEST_CHECK(AdventureSession_Grant(trophy, 0) && AdventureSession_Won(trophy), "a custom grant is recorded");
	CTR_TEST_CHECK(!CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_TROPHY + TIGER_TEMPLE), "it does not touch the retail bits");
	CTR_TEST_CHECK(!AdventureSession_Grant(trophy, 0), "a custom reward is granted once");
	const int ruinsBoss = AdventureRules_FindEvent(&custom, ADV_EVENT_BOSS, ADV_HUB_THE_LOST_RUINS, ADV_RULES_OXIDE_PORTAL);
	const struct AdventureRequirement retailBoss = *AdventureRules_EditAccess(&custom, ruinsBoss);
	struct AdventureRequirement *const ruinsDoor = &custom.doors[ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY].requirement;
	const struct AdventureRequirement retailDoor = *ruinsDoor;
	ruinsDoor->clauseCount = 0;
	AdventureRules_EditAccess(&custom, ruinsBoss)->clauseCount = 0;
	AdventureRules_AddClause(AdventureRules_EditAccess(&custom, ruinsBoss), ADV_COUNTER_HUB_TROPHIES, ADV_HUB_THE_LOST_RUINS, 1);
	AdventureSession_BeginCustom(&custom);
	AdventureSession_EnterPad(TIGER_TEMPLE);
	CTR_TEST_CHECK(!AdventureSession_PodiumOpensBoss(THE_LOST_RUINS), "a closed boss has no introduction");
	AdventureSession_Grant(trophy, 0);
	s16 podium = NOFUNC;
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(TIGER_TEMPLE, &podium), TIGER_TEMPLE, "a load of a track is left alone");
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(GLACIER_PARK, &podium), THE_LOST_RUINS, "a race elsewhere returns to that hub");
	CTR_TEST_CHECK_EQ(podium, STATIC_TROPHY, "with a podium where the race has none");
	CTR_TEST_CHECK_EQ(AdventureSession_TakeHudPrize(), NOFUNC, "the boss podium already shows the prize");
	CTR_TEST_CHECK(AdventureSession_PodiumOpensBoss(THE_LOST_RUINS), "the hub arrived at introduces the boss the reward opened");
	podium = NOFUNC;
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(GLACIER_PARK, &podium), GLACIER_PARK, "only the first arrival is redirected");
	CTR_TEST_CHECK(!AdventureSession_PodiumOpensBoss(THE_LOST_RUINS), "later ones do not introduce it again");
	*ruinsDoor = retailDoor;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(GLACIER_PARK, &podium), GLACIER_PARK, "a hub the player cannot enter is not loaded");
	CTR_TEST_CHECK(AdventureSession_Met(ruinsBoss), "a closed door on the way does not close the garage to a player already there");
	AdventureRules_EditAccess(&custom, ruinsBoss)->clauseCount = 0;
	AdventureRules_AddClause(AdventureRules_EditAccess(&custom, ruinsBoss), ADV_COUNTER_KEYS, 0, 1);
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(AdventureSession_BossEventByID(0), 0);
	podium = AdventureSession_ShowPrize();
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(N_SANITY_BEACH, &podium), N_SANITY_BEACH, "a boss just beaten keeps the player for its scene");
	podium = NOFUNC;
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(N_SANITY_BEACH, &podium), N_SANITY_BEACH, "an arrival without a prize introduces nobody");
	AdventureSession_Grant(AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE), 0);
	CTR_TEST_CHECK(AdventureSession_ArriveAtHub(N_SANITY_BEACH, &podium) == THE_LOST_RUINS && AdventureSession_PodiumOpensBoss(THE_LOST_RUINS),
	               "the boss that win opened is introduced with the next prize");
	*AdventureRules_EditAccess(&custom, ruinsBoss) = retailBoss;
	custom.events[trophy].positions[0] = ADV_REWARD_KIND_NONE;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	CTR_TEST_CHECK_EQ(AdventureSession_ShowPrize(), NOFUNC, "a position that gives nothing shows nothing");
	custom.events[trophy].positions[0] = ADV_REWARD_KIND_TOKEN_BLUE;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	CTR_TEST_CHECK(AdventureSession_ShowPrize() == STATIC_TOKEN && AdventureSession_PodiumReward() == ADV_REWARD_KIND_TOKEN_BLUE, "a trophy race that gives a token shows that token");
	custom.events[trophy].positions[0] = ADV_REWARD_KIND_TOKEN_YELLOW;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	AdventureSession_ShowPrize();
	AdventureSession_Grant(AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE), 0);
	CTR_TEST_CHECK_EQ(AdventureSession_PodiumReward(), ADV_REWARD_KIND_TOKEN_YELLOW, "a later grant does not change the color the podium shows");
	AdventureSession_BeginCustom(&custom);
	const int challenge = AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE);
	podium = NOFUNC;
	AdventureSession_Grant(challenge, 0);
	AdventureSession_ArriveAtHub(THE_LOST_RUINS, &podium);
	CTR_TEST_CHECK(podium == NOFUNC && AdventureSession_TakeHudPrize() == STATIC_TOKEN &&
	               AdventureSession_PodiumReward() == custom.events[challenge].positions[0], "the CTR prize flies to its counter without a podium");
	CTR_TEST_CHECK_EQ(AdventureSession_TakeHudPrize(), NOFUNC, "the HUD picks up the prize once");
	AdventureSession_Grant(challenge, 0);
	AdventureSession_ArriveAtHub(THE_LOST_RUINS, &podium);
	CTR_TEST_CHECK_EQ(AdventureSession_TakeHudPrize(), NOFUNC, "winning again does not replay the animation");
	custom.events[trophy].positions[0] = ADV_REWARD_KIND_GEM_BLUE;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	CTR_TEST_CHECK(AdventureSession_ShowPrize() == STATIC_GEM && AdventureSession_PodiumReward() == ADV_REWARD_KIND_GEM_BLUE, "a gem shows its own color");
	const int size = AdventureSession_StateSize();
	void *checkpoint = malloc(size);
	memcpy(checkpoint, AdventureSession_State(), size);
	AdventureSession_Grant(AdventureSession_BossEventByID(1), 0);
	AdventureSession_ShowPrize();
	memcpy(AdventureSession_State(), checkpoint, size);
	free(checkpoint);
	CTR_TEST_CHECK(!AdventureSession_PodiumBeatBoss() && AdventureSession_PodiumReward() == ADV_REWARD_KIND_GEM_BLUE &&
	               AdventureSession_ShowPrize() == STATIC_GEM, "a checkpoint restores the podium and the last grant together");
	custom.events[trophy].positions[0] = ADV_REWARD_KIND_TROPHY;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_Grant(trophy, 0);
	CTR_TEST_CHECK(!AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, 0), "a removed event grants nothing");
	AdventureSession_OpenDoor(ADV_DOOR_BEACH_TO_GLACIER_PARK);
	CTR_TEST_CHECK(AdventureSession_DoorOpen(ADV_DOOR_BEACH_TO_GLACIER_PARK) && !AdventureSession_DoorOpen(ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY),
	               "a custom door opens on its own");
	CTR_TEST_CHECK_EQ(ActivePercent(), AdventureProgress_Percent(1, custom.positionTotal),
	                  "the custom percent counts the active positions");

	struct AdventureSaveRecord saved;
	CTR_TEST_CHECK(AdventureSession_IsCustom(), "a custom adventure is active");
	AdventureSession_ExportCustom(&saved);
	AdventureSession_EndCustom();
	CTR_TEST_CHECK(!AdventureSession_Won(AdventureSession_PadEvent(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE)), "ending it returns to the retail progress");
	CTR_TEST_CHECK(!AdventureSession_IsCustom(), "ending it leaves the retail adventure");
	CTR_TEST_CHECK(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE) >= 0, "and the retail rules");

	AdventureSession_ResumeCustom(&custom, &saved);
	CTR_TEST_CHECK(AdventureSession_Won(trophy), "a resumed adventure has what it had collected");
	AdventureSession_EndCustom();

	CTR_TEST_SECTION("Races on arena pads");
	struct AdventureRules arenas;
	AdventureRules_InitRetail(&arenas, &retail.source);
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		AdventureRules_SetDestination(&arenas, hub, ADV_RULES_ARENA_PORTAL, ROO_TUBES, 0);
	}
	AdventureSession_BeginCustom(&arenas);
	const struct AdvProgress beforeRaces = GAME_ADV_PROGRESS;
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		int level = AdventureSession_EnterPad(retail.source.arenaLevels[hub]);
		CTR_TEST_CHECK(level == ROO_TUBES && AdventureSession_RaceLosses(level) == 0, "each arena starts with its own counter on the same track");
		for (int loss = 0; loss < 11; loss++)
		{
			AdventureSession_RecordRace(level, false);
		}
		CTR_TEST_CHECK_EQ(AdventureSession_RaceLosses(level), 10, "the arena loss count saturates at ten");
		CTR_TEST_CHECK(memcmp(&beforeRaces, &GAME_ADV_PROGRESS, sizeof(beforeRaces)) == 0, "an arena loss leaves retail race, cup and boss counters alone");
	}
	AdventureSession_ExportCustom(&saved);
	AdventureSession_ResumeCustom(&arenas, &saved);
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		int level = AdventureSession_EnterPad(retail.source.arenaLevels[hub]);
		CTR_TEST_CHECK_EQ(AdventureSession_RaceLosses(level), 10, "each arena's losses survive resuming the adventure");
		AdventureSession_RecordRace(level, true);
		CTR_TEST_CHECK_EQ(AdventureSession_RaceLosses(level), 0, "winning resets just the entered arena's losses");
	}
	CTR_TEST_CHECK(memcmp(&beforeRaces, &GAME_ADV_PROGRESS, sizeof(beforeRaces)) == 0, "winning leaves retail counters alone");
	AdventureSession_EndCustom();

	CTR_TEST_SECTION("Entered pad");
	CTR_TEST_CHECK(AdventureSession_EnterPad(TIGER_TEMPLE) == TIGER_TEMPLE && AdventureSession_PadOfLevel(ROO_TUBES) == ROO_TUBES,
	               "a retail pad is its track");
	struct AdventureRules swapped;
	AdventureRules_InitRetail(&swapped, &retail.source);
	RetailFixture_Portal(&retail, &swapped, TIGER_TEMPLE)->level = ROO_TUBES;
	RetailFixture_Portal(&retail, &swapped, ROO_TUBES)->level = TIGER_TEMPLE;
	AdventureSession_BeginCustom(&swapped);
	CTR_TEST_CHECK_EQ(AdventureSession_PadOfLevel(ROO_TUBES), ROO_TUBES, "before entering a pad a level stands for itself");
	CTR_TEST_CHECK_EQ(AdventureSession_EnterPad(TIGER_TEMPLE), ROO_TUBES, "a swapped pad loads the other track");
	CTR_TEST_CHECK_EQ(AdventureSession_PadOfLevel(ROO_TUBES), TIGER_TEMPLE, "and the race counts for the pad entered");
	CTR_TEST_CHECK(AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, AdventureSession_PadOfLevel(ROO_TUBES), 0) &&
	               AdventureSession_PadWon(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE) && !AdventureSession_PadWon(ADV_EVENT_TROPHY_RACE, ROO_TUBES),
	               "its trophy goes there");
	CTR_TEST_CHECK_EQ(AdventureSession_PadOfLevel(CRASH_COVE), CRASH_COVE, "another level is not the entered pad's");
	AdventureSession_EndCustom();
	CTR_TEST_CHECK_EQ(AdventureSession_PadOfLevel(ROO_TUBES), ROO_TUBES, "ending the adventure forgets the pad");

	CTR_TEST_SECTION("Surprise Mode");
	AdventureSession_BeginCustom(&swapped);
	CTR_TEST_CHECK(!AdventureSession_PadHidden(TIGER_TEMPLE), "pads are known unless they are hidden");
	const int secretTrophy = AdventureSession_PadEvent(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE);
	const int secretRelic = AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE);
	const int secretBoss = AdventureSession_BossEvent(N_SANITY_BEACH);
	AdventureSession_HidePortals((struct AdventureSecrets){.destination = true});
	CTR_TEST_CHECK(AdventureSession_PadHidden(TIGER_TEMPLE) && AdventureSession_PadHidden(SKULL_ROCK) &&
	               AdventureSession_PadHidden(AdventureRules_CupLevel(0)), "races, arenas and cups can be hidden");
	CTR_TEST_CHECK(AdventureSession_RewardHidden(secretTrophy, 0) && !AdventureSession_RewardHidden(secretBoss, 0), "with their rewards, but not the bosses'");
	AdventureSession_EnterPad(TIGER_TEMPLE);
	CTR_TEST_CHECK(!AdventureSession_PadHidden(TIGER_TEMPLE) && !AdventureSession_RewardHidden(secretTrophy, 0) && AdventureSession_PadHidden(ROO_TUBES),
	               "going through a pad reveals that one alone");
	AdventureSession_HidePortals((struct AdventureSecrets){.rewards = true});
	CTR_TEST_CHECK(!AdventureSession_PadHidden(TIGER_TEMPLE) && AdventureSession_RewardHidden(secretTrophy, 0) && AdventureSession_RewardHidden(secretBoss, 0),
	               "rewards can be hidden alone, the bosses' too");
	AdventureSession_HidePortals((struct AdventureSecrets){.destination = true, .rewards = true});
	AdventureSession_EnterPad(TIGER_TEMPLE);
	CTR_TEST_CHECK(!AdventureSession_PadHidden(TIGER_TEMPLE) && AdventureSession_RewardHidden(secretTrophy, 0), "with both hidden, going through a pad leaves its rewards secret");
	AdventureSession_Grant(secretTrophy, 0);
	AdventureSession_Grant(secretRelic, ADV_RELIC_SAPPHIRE);
	CTR_TEST_CHECK(!AdventureSession_RewardHidden(secretTrophy, 0) && !AdventureSession_RewardHidden(secretRelic, ADV_RELIC_SAPPHIRE) &&
	               AdventureSession_RewardHidden(secretRelic, ADV_RELIC_GOLD), "each until it is earned");
	AdventureSession_ExportCustom(&saved);
	AdventureSession_EndCustom();
	CTR_TEST_CHECK(!AdventureSession_PadHidden(ROO_TUBES), "the original campaign hides nothing");
	AdventureSession_ResumeCustom(&swapped, &saved);
	CTR_TEST_CHECK(!AdventureSession_PadHidden(TIGER_TEMPLE) && AdventureSession_PadHidden(ROO_TUBES), "a save keeps what was revealed");
	AdventureSession_EndCustom();

	CTR_TEST_SECTION("Pads follow their events");
	struct AdventureRules moved;
	AdventureRules_InitRetail(&moved, &retail.source);
	int movedToken = RetailFixture_FindEventByPad(&retail, &moved, ADV_EVENT_CTR_CHALLENGE, TIGER_TEMPLE);
	moved.events[movedToken].positions[0] = ADV_REWARD_KIND_TOKEN_YELLOW;
	AdventureRules_RemoveEvent(&moved, RetailFixture_FindEventByPad(&retail, &moved, ADV_EVENT_TROPHY_RACE, ROO_TUBES));
	AdventureRules_RemoveEvent(&moved, RetailFixture_FindEventByPad(&retail, &moved, ADV_EVENT_RELIC_RACE, ROO_TUBES));
	RetailFixture_Portal(&retail, &moved, ROO_TUBES)->level = CRASH_COVE;
	AdventureSession_BeginCustom(&moved);
	CTR_TEST_CHECK_EQ(AdventureRules_TokenColor(AdventureSession_ChallengeReward(TIGER_TEMPLE)), 3, "the token has its reward's color");
	CTR_TEST_CHECK_EQ(AdventureRules_TokenColor(AdventureSession_ChallengeReward(SKULL_ROCK)), ADV_RULES_TOKEN_COLOR_COUNT - 1, "an arena's too");
	CTR_TEST_CHECK_EQ(AdventureSession_RaceDestination(ROO_TUBES), CRASH_COVE, "a pad with only a token race still has its track");
	AdventureSession_EndCustom();

	CTR_TEST_SECTION("Portal activation across a save");
	struct AdventureRules campaign;
	AdventureRules_InitRetail(&campaign, &retail.source);
	struct AdventurePortal *cove = RetailFixture_Portal(&retail, &campaign, CRASH_COVE);
	cove->access[ADV_ACTIVATION_CHALLENGE] = (struct AdventureRequirement){0};
	AdventureRules_AddClause(&cove->access[ADV_ACTIVATION_CHALLENGE], ADV_COUNTER_TROPHIES, 0, 2);
	AdventureSession_BeginCustom(&campaign);
	CTR_TEST_CHECK_EQ(AdventureSession_PadActivation(CRASH_COVE), cove->events[ADV_EVENT_TROPHY_RACE], "the opening race comes first");
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, CRASH_COVE, 0);
	AdventureSession_ExportCustom(&saved);
	AdventureSession_EndCustom();
	AdventureSession_ResumeCustom(&campaign, &saved);
	struct AdventureUnlockProgress unlock;
	CTR_TEST_CHECK(AdventureSession_UnlockProgress(CRASH_COVE, &unlock) && unlock.needed == 2 && unlock.owned == 1,
	               "the resumed pad advertises its second gate");
	CTR_TEST_CHECK(!AdventureSession_Met(cove->events[ADV_EVENT_CTR_CHALLENGE]) && !AdventureSession_Met(cove->events[ADV_EVENT_RELIC_RACE]),
	               "the second gate holds both challenges");
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, ROO_TUBES, 0);
	CTR_TEST_CHECK(AdventureSession_Met(cove->events[ADV_EVENT_CTR_CHALLENGE]) && AdventureSession_Met(cove->events[ADV_EVENT_RELIC_RACE]),
	               "both challenges become available together");
	AdventureSession_EndCustom();

	CTR_TEST_SECTION("Everything a pad asks for");
	AdventureRules_AddClause(&cove->access[ADV_ACTIVATION_MAIN], ADV_COUNTER_TOKEN_COLOR, 3, 2);
	AdventureRules_AddClause(&cove->access[ADV_ACTIVATION_MAIN], ADV_COUNTER_KEYS, 0, 1);
	AdventureSession_BeginCustom(&campaign);
	struct AdventureUnlockProgress asked[ADV_RULES_MAX_CLAUSES];
	CTR_TEST_CHECK_EQ(AdventureSession_PadRequirements(CRASH_COVE, asked), 2, "every collectible is listed, an amount of none is not");
	CTR_TEST_CHECK(asked[0].counter == ADV_COUNTER_TOKEN_COLOR && asked[0].color == 3 && asked[0].needed == 2 && asked[0].owned == 0,
	               "a token requirement carries its color");
	CTR_TEST_CHECK(asked[1].counter == ADV_COUNTER_KEYS && asked[1].needed == 1, "the next one follows in order");
	CTR_TEST_CHECK(AdventureSession_ShownBossRequirements(N_SANITY_BEACH, asked) == 1 && asked[0].counter == ADV_COUNTER_HUB_TROPHIES,
	               "a boss garage lists what it asks for");
	CTR_TEST_CHECK(AdventureSession_ShownDoorRequirements(ADV_DOOR_BEACH_TO_GLACIER_PARK, asked) == 1 && asked[0].counter == ADV_COUNTER_KEYS &&
	               asked[0].needed == ADV_RULES_BEACH_GLACIER_DOOR_KEYS, "and so does a door");
	CTR_TEST_CHECK_EQ(AdventureSession_ShownDoorRequirements(-1, asked), 0, "a missing door asks for nothing");
	AdventureSession_EndCustom();
	CTR_TEST_CHECK(AdventureSession_ShownBossRequirements(N_SANITY_BEACH, asked) == 0 &&
	               AdventureSession_ShownDoorRequirements(ADV_DOOR_BEACH_TO_GLACIER_PARK, asked) == 0, "the retail adventure shows nothing over them");
	CTR_TEST_CHECK_EQ(AdventureSession_PadRequirements(TIGER_TEMPLE, asked), 1, "a retail pad asks for one thing");

	CTR_TEST_SECTION("Oxide and the finale");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));
	CTR_TEST_CHECK(!AdventureSession_FinaleOffered(), "no final challenge without relics");
	for (int i = 0; i < ADV_OXIDE_FINAL_RELIC_COUNT; i++)
	{
		AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, i, ADV_RELIC_SAPPHIRE);
	}
	AdventureSession_ShowPrize();
	CTR_TEST_CHECK(AdventureSession_FinaleOffered() && AdventureSession_PodiumBringsFinale(),
	               "every relic brings it, before Oxide was ever beaten");
	CTR_TEST_CHECK(AdventureSession_GrantBoss(ADV_BOSS_ID_OXIDE_FINAL), "winning it is new");
	CTR_TEST_CHECK(AdventureSession_FinaleWon(), "the finale is won");
	CTR_TEST_CHECK(AdventureSession_Won(AdventureSession_BossEventByID(ADV_BOSS_ID_OXIDE)), "and counts as the first win over Oxide");
	CTR_TEST_CHECK(CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_BEAT_OXIDE_SECOND) &&
	               CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_BEAT_OXIDE_FIRST),
	               "both story flags are set as in retail");
	memset(GAME_ADV_PROGRESS.rewards, 0, sizeof(GAME_ADV_PROGRESS.rewards));

	CTR_TEST_SECTION("Introducing the last boss of a custom adventure");
	struct AdventureRules last;
	AdventureRules_InitRetail(&last, &retail.source);
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		last.doors[door].requirement.clauseCount = 0;
	}
	struct AdventurePortal *garage = &last.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL];
	garage->access[ADV_ACTIVATION_MAIN].clauses[0].amount = 2;
	garage->access[ADV_ACTIVATION_CHALLENGE].clauses[0].amount = 1;
	AdventureSession_BeginCustom(&last);
	AdventureSession_GrantBoss(ADV_BOSS_ID_CITADEL_CITY);
	CTR_TEST_CHECK(!AdventureSession_ValleyBossAwaits(), "Citadel City's podium stays there while the last boss is closed");
	podium = AdventureSession_ShowPrize();
	CTR_TEST_CHECK_EQ(AdventureSession_ArriveAtHub(CITADEL_CITY, &podium), CITADEL_CITY, "and so does the player");
	CTR_TEST_CHECK(!AdventureSession_PodiumOpensBoss(GEM_STONE_VALLEY), "beating Citadel City's boss does not introduce one still closed");
	AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_SAPPHIRE);
	podium = AdventureSession_ShowPrize();
	AdventureSession_ArriveAtHub(THE_LOST_RUINS, &podium);
	CTR_TEST_CHECK(!AdventureSession_PodiumBringsFinale(), "nor do the relics of the final challenge before the first race");
	AdventureSession_GrantBoss(0);
	CTR_TEST_CHECK(AdventureSession_ValleyBossAwaits(), "a win that opens the last boss leads to Gem Stone Valley");
	podium = AdventureSession_ShowPrize();
	AdventureSession_ArriveAtHub(GEM_STONE_VALLEY, &podium);
	CTR_TEST_CHECK(AdventureSession_PodiumOpensBoss(GEM_STONE_VALLEY), "the last requirement does");
	AdventureSession_GrantBoss(ADV_BOSS_ID_OXIDE);
	podium = NOFUNC;
	AdventureSession_ArriveAtHub(GEM_STONE_VALLEY, &podium);
	CTR_TEST_CHECK(podium == NOFUNC && !AdventureSession_PodiumBringsFinale(), "winning the first race has no prize to introduce the final challenge with");
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0);
	podium = AdventureSession_ShowPrize();
	CTR_TEST_CHECK(AdventureSession_ArriveAtHub(THE_LOST_RUINS, &podium) == THE_LOST_RUINS && AdventureSession_PodiumBringsFinale(),
	               "the next prize introduces it, whatever it is and wherever it is shown");
	AdventureSession_GrantPad(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE, ADV_RELIC_GOLD);
	podium = AdventureSession_ShowPrize();
	AdventureSession_ArriveAtHub(THE_LOST_RUINS, &podium);
	CTR_TEST_CHECK(!AdventureSession_PodiumBringsFinale(), "only once");
	AdventureSession_EndCustom();
	CTR_TEST_CHECK(AdventureSession_ValleyBossAwaits(), "the retail adventure always moves there");

	CTR_TEST_SECTION("Profile slots");
	sdata->ptrToMemcardBuffer1 = sdata->memcardBytes;
	AdventureSlots_ResetCard();
	struct AdventureSaveRecord slotRecord;
	AdventureSlots_Save(1);
	AdventureSlots_FinishWrite(true);
	CTR_TEST_CHECK(!AdventureSlots_Record(1, &slotRecord), "saving a retail adventure stores no custom record");
	AdventureSession_BeginCustom(&custom);
	AdventureSlots_Save(2);
	AdventureSlots_FinishWrite(true);
	CTR_TEST_CHECK(AdventureSlots_Record(2, &slotRecord) && slotRecord.rulesDigest == 77, "saving a custom adventure stores its record");
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0);
	AdventureSlots_Save(2);
	AdventureSlots_FinishWrite(true);
	struct AdventureSummary listed;
	AdventureSlots_Summary(2, GAME_ADV_PROGRESS.rewards, &listed);
	CTR_TEST_CHECK(listed.trophies == 1 && listed.percent == ActivePercent(), "a custom slot lists its own figures");
	AdventureSlots_Summary(1, GAME_ADV_PROGRESS.rewards, &listed);
	CTR_TEST_CHECK(listed.trophies == 0 && listed.percent == 0, "a retail slot lists its profile's");
	u32 listedRewards[ADV_PROGRESS_WORD_COUNT] = {0};
	UNLOCK_ADV_BIT(listedRewards, ADV_REWARD_FIRST_TROPHY);
	UNLOCK_ADV_BIT(listedRewards, ADV_REWARD_FIRST_BOSS_KEY);
	AdventureSlots_Summary(1, listedRewards, &listed);
	CTR_TEST_CHECK(listed.trophies == 1 && listed.keys == 1 && listed.percent == 3, "replacing a retail slot refreshes its figures");
	UNLOCK_ADV_BIT(listedRewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC);
	AdventureSlots_Summary(1, listedRewards, &listed);
	CTR_TEST_CHECK(listed.relics == 1 && listed.percent == 5, "an in-place reward change refreshes the same slot");
	AdventureSlots_Summary(1, GAME_ADV_PROGRESS.rewards, &listed);
	CTR_TEST_CHECK(listed.trophies == 0 && listed.keys == 0 && listed.relics == 0 && listed.percent == 0, "restoring earlier rewards clears later figures");
	CTR_TEST_CHECK(s_files[2] && !s_files[1], "and writes that slot's rules file");
	s_writeFails = true;
	CTR_TEST_CHECK(!AdventureSlots_Save(3) && !AdventureSlots_Record(3, &slotRecord), "a file that cannot be written leaves the slot as it was");
	s_writeFails = false;
	AdventureSlots_Clear(2);
	AdventureSlots_FinishWrite(true);
	CTR_TEST_CHECK(!AdventureSlots_Record(2, &slotRecord) && !s_files[2], "clearing a slot returns it to retail and deletes its file");
	AdventureSlots_Save(2);
	AdventureSlots_FinishWrite(true);
	AdventureSession_EndCustom();
	AdventureSlots_Save(2);
	AdventureSlots_FinishWrite(true);
	CTR_TEST_CHECK(!s_files[2], "saving a retail adventure over it deletes the file too");
	AdventureSession_BeginCustom(&custom);
	AdventureSlots_Save(2);
	AdventureSlots_FinishWrite(true);
	s_storedRules = custom;
	s_storageResult = NATIVE_ADVENTURE_RULES_NOT_FOUND;
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(2), ADV_SLOT_RULES_MISSING, "a custom slot without its rules file does not load");
	s_storageResult = NATIVE_ADVENTURE_RULES_CHANGED;
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(2), ADV_SLOT_RULES_CHANGED, "nor with a changed file");
	s_storageResult = NATIVE_ADVENTURE_RULES_INVALID;
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(2), ADV_SLOT_RULES_UNUSABLE, "nor with an unusable one");
	CTR_TEST_CHECK(AdventureSession_IsCustom(), "a failed load leaves the active adventure in place");
	s_storageResult = NATIVE_ADVENTURE_RULES_OK;
	AdventureSession_EndCustom();
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(2), ADV_SLOT_LOADED, "a custom slot loads with its rules");
	CTR_TEST_CHECK(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE) == -1, "and plays under them");
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(1), ADV_SLOT_LOADED, "a retail slot loads");
	CTR_TEST_CHECK(AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, TIGER_TEMPLE) >= 0, "loading a retail slot leaves the retail rules active");
	CTR_TEST_CHECK_EQ(AdventureSlots_Load(MEMCARD_ADV_PROFILE_COUNT), ADV_SLOT_RULES_UNUSABLE, "a slot out of range is refused");
	CTR_TEST_SECTION("Profile checkpoint");
	const int lastSlot = MEMCARD_ADV_PROFILE_COUNT - 1;
	AdventureSession_BeginCustom(&custom);
	AdventureSession_GrantPad(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE, 0);
	CTR_TEST_CHECK(AdventureSlots_Save(lastSlot) && AdventureSlots_WritePending(), "saving a custom profile defers checkpoints");
	AdventureSlots_FinishWrite(true);
	CTR_TEST_CHECK(!AdventureSlots_WritePending() && AdventureSlots_Record(lastSlot, &slotRecord), "the committed slot can be captured");
	AdventureSession_EndCustom();
	const int slotBytes = AdventureSlots_StateSize();
	void *profiles = malloc(slotBytes);
	if (!profiles)
	{
		CtrTest_Bail("cannot allocate the profile checkpoint");
	}
	memcpy(profiles, AdventureSlots_State(), slotBytes);
	AdventureSlots_Clear(lastSlot);
	CTR_TEST_CHECK(AdventureSlots_WritePending(), "a staged deletion defers checkpoints until the card responds");
	AdventureSlots_FinishWrite(false);
	CTR_TEST_CHECK(!AdventureSlots_WritePending(), "a failed card write releases deferred checkpoints");
	AdventureSlots_ResetCard();
	AdventureSlots_SetRecord(1, &slotRecord);
	memcpy(AdventureSlots_State(), profiles, slotBytes);
	free(profiles);
	AdventureSlots_Summary(lastSlot, GAME_ADV_PROGRESS.rewards, &listed);
	CTR_TEST_CHECK(listed.trophies == 1 && listed.percent == slotRecord.summary.percent && !AdventureSlots_Record(1, &slotRecord),
	               "restoring the list recovers the last custom summary and removes a later custom slot");
	CTR_TEST_CHECK(AdventureSlots_Load(lastSlot) == ADV_SLOT_LOADED && AdventureSession_PadWon(ADV_EVENT_TROPHY_RACE, TIGER_TEMPLE),
	               "loading the restored slot resumes the progress shown in the list");

	CTR_TEST_SECTION("Rules files");
	AdventureSession_EndCustom();
	s_writeFails = false;
	s_storageResult = NATIVE_ADVENTURE_RULES_OK;
	struct NativeAdventureRulesError error;
	s_storedRules = *AdventureSession_Rules();
	CTR_TEST_CHECK(AdventureRulesFiles_Import("original", &error) == ADV_RULES_IMPORTED && s_librarySaves == 1 && strcmp(s_savedDetails.name, "original") == 0,
	               "a file joins the library with its name");
	CTR_TEST_CHECK(!AdventureSession_IsCustom(), "and the new adventure stays as it was");
	s_writeFails = true;
	CTR_TEST_CHECK_EQ(AdventureRulesFiles_Import("original", &error), ADV_RULES_IMPORT_NOT_SAVED, "a failed save is reported");
	s_writeFails = false;
	CTR_TEST_CHECK(AdventureRulesFiles_LoadSaved("saved", &error) == ADV_RULES_IMPORTED && AdventureSession_IsCustom(),
	               "an adventure of the library is started the same way");
	CTR_TEST_CHECK(strcmp(AdventureSession_Origin()->details.name, "saved") == 0 && !AdventureSession_Origin()->randomized, "with its name");
	AdventureSession_Customize(&s_storedRules);
	CTR_TEST_CHECK(strcmp(AdventureSession_Origin()->details.name, "saved") == 0, "which customizing keeps");
	AdventureSession_BeginRandomized(&s_storedRules);
	CTR_TEST_CHECK(AdventureSession_Origin()->randomized && AdventureSession_Details()->name[0] == '\0', "and randomizing drops");
	AdventureSlots_Save(0);
	AdventureSlots_FinishWrite(true);
	AdventureSession_Customize(&s_storedRules);
	CTR_TEST_CHECK(!AdventureSession_Origin()->randomized && AdventureSlots_Origin(0)->randomized, "a customized adventure no longer counts as random");
	CTR_TEST_CHECK(AdventureSlots_Load(0) == ADV_SLOT_LOADED && AdventureSession_Origin()->randomized, "a slot remembers where its own came from");
	AdventureSession_EndCustom();
	CTR_TEST_CHECK(AdventureSession_Origin() == NULL && AdventureSlots_Origin(1) == NULL, "the retail adventure has no origin");

	AdventureSession_EndCustom();
	s_librarySaves = 0;
	s_storageResult = NATIVE_ADVENTURE_RULES_INVALID;
	CTR_TEST_CHECK_EQ(AdventureRulesFiles_Import("broken", &error), ADV_RULES_IMPORT_UNREADABLE, "a file that does not decode is refused");
	s_storageResult = NATIVE_ADVENTURE_RULES_OK;
	const int boss = AdventureSession_BossEvent(N_SANITY_BEACH);
	*AdventureRules_EditAccess(&s_storedRules, boss) = (struct AdventureRequirement){.clauseCount = 1, .clauses = {{.counter = ADV_COUNTER_TROPHIES, .amount = 99}}};
	CTR_TEST_CHECK_EQ(AdventureRulesFiles_Import("blocked", &error), ADV_RULES_IMPORT_BLOCKED, "so is one that cannot be completed");
	CTR_TEST_CHECK_EQ(AdventureRulesFiles_LoadSaved("blocked", &error), ADV_RULES_IMPORT_BLOCKED, "from the library too");
	CTR_TEST_CHECK(!AdventureSession_IsCustom() && s_librarySaves == 0, "and nothing changes");

	return CtrTest_Summary();
}
