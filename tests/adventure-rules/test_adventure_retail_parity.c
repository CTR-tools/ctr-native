#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/adventure-rules/AdventureRetailBits.c>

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
			bool modern = AdventureValidation_RequirementMet(&rules, &progress,
			                                                 AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL));
			mismatches += legacy != modern;
			openCases += legacy;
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
			int trophy = AdventureRules_FindEventByPad(&rules, ADV_EVENT_TROPHY_RACE, level);
			int ctr = AdventureRules_FindEventByPad(&rules, ADV_EVENT_CTR_CHALLENGE, level);
			int relic = AdventureRules_FindEventByPad(&rules, ADV_EVENT_RELIC_RACE, level);
			bool legacyTrophy = CHECK_ADV_BIT(rewards, level + ADV_REWARD_FIRST_TROPHY);
			bool legacyKeysOk = LegacyKeysHeld(rewards) >= retail.keysNeeded[hubID];
			bool legacyStay = legacyTrophy && !CHECK_ADV_BIT(rewards, ADV_REWARD_BOSS_KEY_HUB_ID_BASE + hubID);
			int boss = AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, hubID, ADV_RULES_OXIDE_PORTAL);

			padMismatches += legacyTrophy != AdventureProgress_IsGranted(&progress, trophy, 0);
			padMismatches += legacyStay != (AdventureProgress_IsGranted(&progress, trophy, 0) && !AdventureProgress_IsGranted(&progress, boss, 0));
			if (legacyTrophy)
			{
				selectionCases++;
				padMismatches += legacyKeysOk != AdventureValidation_RequirementMet(&rules, &progress, ctr);
				padMismatches += legacyKeysOk != AdventureValidation_RequirementMet(&rules, &progress, relic);
			}
		}
	}
	CTR_TEST_CHECK_EQ(padMismatches, 0, "the token and relic selection and the stay-on-pad rule match the legacy checks");
	CTR_TEST_CHECK(selectionCases > 1000, "the random saves exercise won trophies");
	CTR_TEST_CHECK(openCases > 100, "the random saves exercise open garages");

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
	const struct AdventureRewardTotals *totals = AdventureProgress_Totals(&progress);
	CTR_TEST_CHECK_EQ(totals->trophies, 1, "a trophy bit is one trophy");
	CTR_TEST_CHECK_EQ(totals->relics, 1, "gold and sapphire bits of one track are one relic");
	CTR_TEST_CHECK_EQ(totals->tokensTotal, 2, "a CTR token and a purple token are counted");
	CTR_TEST_CHECK_EQ(totals->tokensByColor[retail.colors[ROO_TUBES]], 1, "the CTR token takes the track's color");
	CTR_TEST_CHECK_EQ(totals->tokensByColor[4], 1, "the arena token is purple");
	CTR_TEST_CHECK_EQ(totals->keys, 1, "a key bit is one key");
	CTR_TEST_CHECK_EQ(totals->gems, 1, "a gem bit is one gem");
	CTR_TEST_CHECK_EQ(AdventureProgress_CompletedCount(&progress), 7, "every set bit is one completed position");
	return CtrTest_Summary();
}
