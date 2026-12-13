#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <ovr_232.h>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/adventure-rules/AdventureRetailBits.c>

// Retail checks only the activation once the player stands at the pad.
static bool ActivationMet(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	return event >= 0 && event < rules->eventCount && AdventureValidation_RequirementSatisfied(rules, progress, AdventureRules_Access(rules, event));
}

// The conditions AH_Garage used before it asked the rules, kept here as the oracle.
static bool LegacyBossGarageOpen(const u32 *rewards, const int16_t *hubTracks, int hub)
{
	if (hub == ADV_HUB_GEM_STONE_VALLEY)
	{
		for (int i = 0; i < ADV_REWARD_BOSS_KEY_COUNT; i++)
		{
			if (!CHECK_ADV_BIT(rewards, i + ADV_REWARD_FIRST_BOSS_KEY))
			{
				return false;
			}
		}
		return true;
	}
	for (int i = 0; i < ADV_RULES_HUB_PORTAL_COUNT; i++)
	{
		if (!CHECK_ADV_BIT(rewards, hubTracks[(hub - ADV_HUB_N_SANITY_BEACH) * ADV_RULES_HUB_PORTAL_COUNT + i] + ADV_REWARD_FIRST_TROPHY))
		{
			return false;
		}
	}
	return true;
}

// AH_WarpPad's former checks for a trophy track: keys held against the hub's need, and
// the stay-on-pad rule when the trophy is won but the hub's boss key is not.
static int LegacyKeysHeld(const u32 *rewards)
{
	int keys = 0;
	for (int i = 0; i < ADV_REWARD_HUB_COUNT; i++)
	{
		keys += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_BOSS_KEY + i);
	}
	return keys;
}

static int LegacyCount(const u32 *rewards, int firstBit, int count)
{
	int owned = 0;
	for (int i = 0; i < count; i++)
	{
		owned += CHECK_ADV_BIT(rewards, firstBit + i);
	}
	return owned;
}

static int LegacyTokensOfColor(const u32 *rewards, const struct RetailFixture *retail, int color)
{
	int owned = color == ADV_RULES_TOKEN_COLOR_COUNT - 1 ? LegacyCount(rewards, ADV_REWARD_FIRST_PURPLE_TOKEN, ADV_REWARD_HUB_COUNT) : 0;
	for (int level = 0; level < ADV_REWARD_RACE_TRACK_COUNT; level++)
	{
		owned += retail->colors[level] == color && CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_CTR_TOKEN + level);
	}
	return owned;
}

static bool UnlockMatches(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event, int counter, int owned, int needed)
{
	struct AdventureClause unlock;
	return event >= 0 && AdventureRules_UnlockClause(AdventureRules_Access(rules, event), &unlock) && unlock.counter == counter && unlock.amount == needed &&
	       AdventureValidation_ClauseHave(progress, &unlock) == owned;
}

// The door checks AH_Door made before it asked the rules, by where the door stands.
struct LegacyDoor
{
	int level;
	int id;
	int index;
	int keysNeeded;
	u32 writtenMask;
};

// The retail sum GAMEPROG_AdvPercent computed from the reward bits before it asked the rules.
static int LegacyPercent(const u32 *rewards)
{
	int relics = 0, trophies = 0, keys = 0, tokens = 0, gems = 0, purple = 0, oxide = 0, gold = 1;
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT; i++)
	{
		relics += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC + i) != 0;
		gold &= CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_GOLD_RELIC + i) != 0;
		if (i < ADV_REWARD_RACE_TRACK_COUNT)
		{
			trophies += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_TROPHY + i) != 0;
			tokens += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_CTR_TOKEN + i) != 0;
		}
		if (i < ADV_REWARD_HUB_COUNT)
		{
			keys += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_BOSS_KEY + i) != 0;
			purple += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_PURPLE_TOKEN + i) != 0;
		}
		if (i < ADV_REWARD_GEM_COUNT)
		{
			gems += CHECK_ADV_BIT(rewards, ADV_REWARD_FIRST_GEM + i) != 0;
		}
		if (i < ADV_REWARD_OXIDE_BEAT_COUNT && CHECK_ADV_BIT(rewards, ADV_REWARD_BEAT_OXIDE_FIRST + i))
		{
			oxide = i == 0 ? 2 : 3;
		}
	}
	return gold + oxide + (relics + trophies) * 2 + keys + tokens + purple + gems;
}

static uint32_t s_seed = 0x2545f491u;

static uint32_t NextRandom(void)
{
	s_seed ^= s_seed << 13;
	s_seed ^= s_seed >> 17;
	s_seed ^= s_seed << 5;
	return s_seed;
}

int main(void)
{
	struct RetailFixture retail;
	struct AdventureRules rules;
	RetailFixture_Init(&retail);
	AdventureRules_InitRetail(&rules, &retail.source);

	CTR_TEST_SECTION("Boss garage parity");
	int mismatches = 0;
	int openCases = 0;
	for (int round = 0; round < 4000; round++)
	{
		u32 rewards[6] = {0};
		// Mix sparse and dense saves so both open and closed garages occur.
		uint32_t density = 1 + NextRandom() % 15;
		for (int bit = 0; bit < 6 * 32; bit++)
		{
			if (NextRandom() % 16 < density)
			{
				UNLOCK_ADV_BIT(rewards, bit);
			}
		}
		struct AdventureProgress progress;
		AdventureRetailBits_ReadProgress(rewards, &rules, &progress);
		for (int hub = ADV_HUB_GEM_STONE_VALLEY; hub <= ADV_HUB_CITADEL_CITY; hub++)
		{
			bool legacy = LegacyBossGarageOpen(rewards, retail.hubTracks, hub);
			int boss = AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL);
			bool modern = ActivationMet(&rules, &progress, boss);
			mismatches += legacy != modern;
			openCases += legacy;
			// The map also shows whether the boss was beaten: the hub's key bit, or Oxide's first win.
			bool legacyBeaten = CHECK_ADV_BIT(rewards, hub == ADV_HUB_GEM_STONE_VALLEY ? ADV_REWARD_BEAT_OXIDE_FIRST_BOSS
			                                                                            : ADV_REWARD_BOSS_KEY_HUB_ID_BASE + hub);
			mismatches += legacyBeaten != AdventureProgress_IsGranted(&progress, boss, 0);
		}
	}
	CTR_TEST_CHECK_EQ(mismatches, 0, "the rules open each boss garage exactly when the legacy check did");

	CTR_TEST_SECTION("Warp pad parity");
	int padMismatches = 0;
	int selectionCases = 0;
	for (int round = 0; round < 4000; round++)
	{
		u32 rewards[6] = {0};
		uint32_t density = 1 + NextRandom() % 15;
		for (int bit = 0; bit < 6 * 32; bit++)
		{
			if (NextRandom() % 16 < density)
			{
				UNLOCK_ADV_BIT(rewards, bit);
			}
		}
		struct AdventureProgress progress;
		AdventureRetailBits_ReadProgress(rewards, &rules, &progress);
		for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
		{
			int level = retail.hubTracks[slot];
			int hubID = ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT;
			int trophy = RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_TROPHY_RACE, level);
			int ctr = RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_CTR_CHALLENGE, level);
			int relic = RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_RELIC_RACE, level);
			bool legacyTrophy = CHECK_ADV_BIT(rewards, level + ADV_REWARD_FIRST_TROPHY);
			bool legacyKeysOk = LegacyKeysHeld(rewards) >= retail.keysNeeded[hubID];
			bool legacyStay = legacyTrophy && !CHECK_ADV_BIT(rewards, ADV_REWARD_BOSS_KEY_HUB_ID_BASE + hubID);
			int boss = AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, hubID, ADV_RULES_OXIDE_PORTAL);

			padMismatches += legacyTrophy != AdventureProgress_IsGranted(&progress, trophy, 0);
			padMismatches += legacyStay != (AdventureProgress_IsGranted(&progress, trophy, 0) && !AdventureProgress_IsGranted(&progress, boss, 0));
			if (legacyTrophy)
			{
				selectionCases++;
				padMismatches += legacyKeysOk != ActivationMet(&rules, &progress, ctr);
				padMismatches += legacyKeysOk != ActivationMet(&rules, &progress, relic);
			}
		}
	}
	CTR_TEST_SECTION("Warp pad unlock parity");
	int unlockMismatches = 0;
	for (int round = 0; round < 2000; round++)
	{
		u32 rewards[6] = {0};
		uint32_t density = 1 + NextRandom() % 15;
		for (int bit = 0; bit < 6 * 32; bit++)
		{
			if (NextRandom() % 16 < density)
			{
				UNLOCK_ADV_BIT(rewards, bit);
			}
		}
		struct AdventureProgress progress;
		AdventureRetailBits_ReadProgress(rewards, &rules, &progress);
		int keys = LegacyCount(rewards, ADV_REWARD_FIRST_BOSS_KEY, ADV_REWARD_BOSS_KEY_COUNT);
		for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
		{
			int level = retail.hubTracks[slot];
			int hubID = ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT;
			bool won = CHECK_ADV_BIT(rewards, level + ADV_REWARD_FIRST_TROPHY);
			int event = RetailFixture_PadUnlockEvent(&retail, &progress, &rules, level);
			unlockMismatches += !(won ? UnlockMatches(&rules, &progress, event, ADV_COUNTER_KEYS, keys, retail.keysNeeded[hubID])
			                        : UnlockMatches(&rules, &progress, event, ADV_COUNTER_TROPHIES,
			                                      LegacyCount(rewards, ADV_REWARD_FIRST_TROPHY, ADV_REWARD_TROPHY_TRACK_COUNT),
			                                      retail.trophiesToOpen[level]));
		}
		unlockMismatches += !UnlockMatches(&rules, &progress, RetailFixture_PadUnlockEvent(&retail, &progress, &rules, SLIDE_COLISEUM),
		                               ADV_COUNTER_RELICS, LegacyCount(rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC, ADV_REWARD_RELIC_TRACK_COUNT),
		                               retail.trophiesToOpen[SLIDE_COLISEUM]);
		unlockMismatches += !UnlockMatches(&rules, &progress, RetailFixture_PadUnlockEvent(&retail, &progress, &rules, TURBO_TRACK), ADV_COUNTER_GEMS,
		                               LegacyCount(rewards, ADV_REWARD_FIRST_GEM, ADV_REWARD_GEM_COUNT), ADV_REWARD_GEM_COUNT);
		for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
		{
			int arena = retail.source.arenaLevels[hub];
			unlockMismatches += !UnlockMatches(&rules, &progress, RetailFixture_PadUnlockEvent(&retail, &progress, &rules, arena), ADV_COUNTER_KEYS,
			                               keys, retail.trophiesToOpen[arena]);
		}
		for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
		{
			int event = RetailFixture_PadUnlockEvent(&retail, &progress, &rules, ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + cup);
			unlockMismatches += !UnlockMatches(&rules, &progress, event, ADV_COUNTER_TOKEN_COLOR, LegacyTokensOfColor(rewards, &retail, cup),
			                               ADV_RULES_CUP_TOKENS_NEEDED);
		}
	}
	CTR_TEST_CHECK_EQ(unlockMismatches, 0, "every pad advertises the item, amount held and amount needed the legacy code computed");
	CTR_TEST_CHECK_EQ(padMismatches, 0, "the token and relic selection and the stay-on-pad rule match the legacy checks");
	CTR_TEST_CHECK(selectionCases > 1000, "the random saves exercise won trophies");
	CTR_TEST_CHECK(openCases > 100, "the random saves exercise open garages");

	CTR_TEST_SECTION("Door parity");
	const struct LegacyDoor doors[] = {
	    {N_SANITY_BEACH, AH_DOOR_BEACH_TO_GEMSTONE_VALLEY, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY, 1, ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY_MASK},
	    {N_SANITY_BEACH, AH_DOOR_BEACH_TO_GLACIER_PARK, ADV_DOOR_BEACH_TO_GLACIER_PARK, 2, ADV_REWARD_DOORS_TO_GLACIER_PARK_MASK},
	    {GEM_STONE_VALLEY, 0, ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS, retail.keysNeeded[0], ADV_REWARD_DOOR_GEMSTONE_VALLEY_TO_CUPS_MASK},
	    {THE_LOST_RUINS, 0, ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK, retail.keysNeeded[2], ADV_REWARD_DOORS_TO_GLACIER_PARK_MASK},
	    {GLACIER_PARK, 0, ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY, retail.keysNeeded[3], ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY_MASK},
	};
	int doorMismatches = 0;
	for (size_t i = 0; i < sizeof(doors) / sizeof(doors[0]); i++)
	{
		const struct LegacyDoor *door = &doors[i];
		int found = AdventureRules_FindDoor(&rules, door->level - GEM_STONE_VALLEY, door->id);
		doorMismatches += found != door->index;

		struct AdventureClause unlock;
		doorMismatches += !AdventureRules_UnlockClause(&rules.doors[door->index].requirement, &unlock) || unlock.amount != door->keysNeeded;

		u32 written[6] = {0};
		AdventureRetailBits_OpenDoor(written, door->index);
		doorMismatches += written[ADV_PROGRESS_WORD_STORY] != door->writtenMask;
	}
	for (int round = 0; round < 2000; round++)
	{
		u32 rewards[6] = {0};
		uint32_t density = 1 + NextRandom() % 15;
		for (int bit = 0; bit < 6 * 32; bit++)
		{
			if (NextRandom() % 16 < density)
			{
				UNLOCK_ADV_BIT(rewards, bit);
			}
		}
		struct AdventureProgress progress;
		AdventureRetailBits_ReadProgress(rewards, &rules, &progress);
		int keys = LegacyKeysHeld(rewards);
		for (size_t i = 0; i < sizeof(doors) / sizeof(doors[0]); i++)
		{
			const struct LegacyDoor *door = &doors[i];
			doorMismatches += AdventureProgress_IsDoorOpen(&progress, door->index) != (bool)CHECK_ADV_BIT(rewards, ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY + door->index);
			doorMismatches += AdventureValidation_RequirementSatisfied(&rules, &progress, &rules.doors[door->index].requirement) != (keys >= door->keysNeeded);
		}
	}
	CTR_TEST_CHECK_EQ(doorMismatches, 0, "doors are found, asked for keys, read and written as the legacy door code did");

	CTR_TEST_SECTION("Arena parity");
	// The purple token bit offset the warp pad read for each battle track, from the retail table.
	static const s16 battleOffsets[] = {3, 1, -1, 0, -1, 2, -1};
	int arenaMismatches = 0;
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		int arena = AdventureRules_FindEvent(&rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_ARENA_PORTAL);
		int pad = rules.portals[hub][ADV_RULES_ARENA_PORTAL].level;
		arenaMismatches += RetailFixture_FindEventByPad(&retail, &rules, ADV_EVENT_CRYSTAL_ARENA, pad) != arena;
		arenaMismatches += ADV_REWARD_FIRST_PURPLE_TOKEN + battleOffsets[pad - NITRO_COURT] != AdventureRetailBits_Bit(&rules, arena, 0);
	}
	CTR_TEST_CHECK_EQ(arenaMismatches, 0, "every arena pad reads the purple token bit the retail table gave");

	CTR_TEST_SECTION("Percent parity");
	int percentMismatches = 0;
	for (int round = 0; round < 5000; round++)
	{
		u32 rewards[6] = {0};
		uint32_t density = 1 + NextRandom() % 15;
		for (int bit = 0; bit < 6 * 32; bit++)
		{
			if (NextRandom() % 16 < density)
			{
				UNLOCK_ADV_BIT(rewards, bit);
			}
		}
		struct AdventureSummary summary;
		AdventureRetailBits_Summary(rewards, &summary);
		percentMismatches += summary.percent != LegacyPercent(rewards);
	}
	CTR_TEST_CHECK_EQ(percentMismatches, 0, "the retail percent matches the legacy sum on random saves");

	CTR_TEST_SECTION("Retail bit mapping");
	u32 rewards[6] = {0};
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_TROPHY + CRASH_COVE);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC + CRASH_COVE);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_GOLD_RELIC + CRASH_COVE);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_CTR_TOKEN + ROO_TUBES);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_BOSS_KEY + 1);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_PURPLE_TOKEN + 2);
	UNLOCK_ADV_BIT(rewards, ADV_REWARD_FIRST_GEM + 4);
	struct AdventureProgress progress;
	AdventureRetailBits_ReadProgress(rewards, &rules, &progress);
	const struct AdventureRewardTotals *totals = &progress.totals;
	CTR_TEST_CHECK_EQ(totals->trophies, 1, "a trophy bit is one trophy");
	CTR_TEST_CHECK_EQ(totals->sapphireRelics, 1, "gold and sapphire bits of one track are one relic");
	CTR_TEST_CHECK_EQ(totals->tokensTotal, 2, "a CTR token and a purple token are counted");
	CTR_TEST_CHECK_EQ(AdventureRewardTotals_TokensOfColor(totals, retail.colors[ROO_TUBES]), 1, "the CTR token takes the track's color");
	CTR_TEST_CHECK_EQ(AdventureRewardTotals_TokensOfColor(totals, ADV_RULES_TOKEN_COLOR_COUNT - 1), 1, "the arena token is purple");
	CTR_TEST_CHECK_EQ(totals->keys, 1, "a key bit is one key");
	CTR_TEST_CHECK_EQ(totals->gems, 1, "a gem bit is one gem");
	CTR_TEST_CHECK_EQ(progress.completed, 7, "every set bit is one completed position");
	return CtrTest_Summary();
}
