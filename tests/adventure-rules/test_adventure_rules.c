#include <shared/ctr_test.h>
#include <common.h>
#include <game/adventure-rules/AdventureRules.c>

static bool GrantAll(const struct AdventureEvent *event, int position, void *user)
{
	(void)event;
	(void)position;
	(void)user;
	return true;
}

static bool GrantNone(const struct AdventureEvent *event, int position, void *user)
{
	(void)event;
	(void)position;
	(void)user;
	return false;
}

static bool GrantFirstRelicOnly(const struct AdventureEvent *event, int position, void *user)
{
	(void)user;
	return event->kind == ADV_EVENT_RELIC_RACE && position == ADV_RELIC_SAPPHIRE;
}

int main(void)
{
	// Hub tracks in retail portal order; the values only need to be distinct levels.
	int16_t hubTracks[16];
	int16_t colors[32] = {0};
	for (int i = 0; i < 16; i++)
	{
		hubTracks[i] = (int16_t)i;
		colors[i] = (int16_t)(i % 4);
	}
	struct AdventureRetailSource source = {hubTracks, colors, {16, 17}};
	struct AdventureRules rules;
	struct AdventureRewardTotals totals;

	CTR_TEST_SECTION("Retail baseline");
	AdventureRules_InitRetail(&rules, &source);
	AdventureRules_CountRewards(&rules, GrantAll, NULL, &totals);
	CTR_TEST_CHECK_EQ(totals.trophies, 16, "retail has sixteen trophies");
	CTR_TEST_CHECK_EQ(totals.relics, 18, "retail counts one relic per track");
	CTR_TEST_CHECK_EQ(totals.keys, 4, "retail has four boss keys");
	CTR_TEST_CHECK_EQ(totals.gems, 5, "retail has five gem cups");
	CTR_TEST_CHECK_EQ(totals.finales, 1, "retail has one finale");
	CTR_TEST_CHECK_EQ(totals.tokensTotal, 20, "retail has sixteen CTR tokens and four purple tokens");
	CTR_TEST_CHECK_EQ(totals.tokensByColor[4], 4, "purple tokens use the fifth color");
	CTR_TEST_CHECK_EQ(totals.tokensByColor[0], 4, "each retail color has four CTR tokens");

	CTR_TEST_SECTION("Partial and disabled counting");
	AdventureRules_CountRewards(&rules, GrantNone, NULL, &totals);
	CTR_TEST_CHECK_EQ(totals.trophies + totals.relics + totals.keys + totals.gems + totals.tokensTotal, 0, "nothing granted counts nothing");
	AdventureRules_CountRewards(&rules, GrantFirstRelicOnly, NULL, &totals);
	CTR_TEST_CHECK_EQ(totals.relics, 18, "the sapphire position counts once per relic race");
	int before = AdventureRules_PositionTotal(&rules);
	for (int i = 0; i < rules.eventCount; i++)
	{
		if (rules.events[i].kind == ADV_EVENT_RELIC_RACE && rules.events[i].level == 3)
		{
			rules.events[i].enabled = false;
		}
	}
	CTR_TEST_CHECK_EQ(before - AdventureRules_PositionTotal(&rules), 3, "disabling a relic race removes its three positions");

	CTR_TEST_SECTION("Completion percent");
	CTR_TEST_CHECK_EQ(AdventureRules_Percent(0, 10), 0, "nothing completed is 0%");
	CTR_TEST_CHECK_EQ(AdventureRules_Percent(9, 10), 90, "the last missing objective stays below 101%");
	CTR_TEST_CHECK_EQ(AdventureRules_Percent(10, 10), 101, "everything completed is 101%");
	CTR_TEST_CHECK_EQ(AdventureRules_Percent(1, 0), 0, "an empty adventure does not divide by zero");
	CTR_TEST_CHECK_EQ(AdventureRules_Percent(1, 101), 1, "percent is floored, not rounded");
	return CtrTest_Summary();
}
