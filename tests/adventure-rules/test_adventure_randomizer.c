#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <common.h>
#include <game/MixRNG/RngDeadCoed.c>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>

// Stand-ins for the session, which Apply reaches through the active rules.
static struct AdventureRules s_active;
static int s_begun;

static struct AdventureRules s_retail;

const struct AdventureRules *AdventureSession_RetailRules(void)
{
	return &s_retail;
}

void AdventureSession_BeginCustom(const struct AdventureRules *rules)
{
	s_active = *rules;
	s_begun++;
}

#include <game/adventure-rules/AdventureRandomizer.c>

static bool IsArena(int level)
{
	return level >= NITRO_COURT && level <= LAB_BASEMENT;
}

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRules original;
	AdventureRules_InitRetail(&original, &retail.source);

	CTR_TEST_SECTION("Destinations");
	int unsuited = 0;
	int onePerPortal = 0;
	int arenaAtRacePortal = 0;
	int raceAtArenaPortal = 0;
	int raceAtRelicOnly = 0;
	int dropped = 0;
	for (uint32_t seed = 1; seed <= 500; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, seed);
		int played[GEM_STONE_VALLEY + 1] = {0};
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			unsuited += entry->level >= 0 && !AdventureRandomizer_Hosts(entry->kind, entry->level);
			onePerPortal += entry->level >= 0 && AdventureRules_FindEvent(&rules, entry->kind, entry->hub, entry->portal) == event &&
			                ++played[entry->level] > 1 && entry->kind != ADV_EVENT_CTR_CHALLENGE && entry->kind != ADV_EVENT_RELIC_RACE;
			arenaAtRacePortal += entry->kind == ADV_EVENT_CRYSTAL_ARENA && entry->portal != ADV_RULES_ARENA_PORTAL;
		}
		raceAtArenaPortal += AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL) >= 0;
		raceAtRelicOnly += AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE) >= 0;
		dropped += rules.eventCount < original.eventCount;
	}
	CTR_TEST_CHECK_EQ(unsuited, 0, "every event plays a track that hosts it");
	CTR_TEST_CHECK_EQ(onePerPortal, 0, "no two portals play one track");
	CTR_TEST_CHECK(arenaAtRacePortal > 100, "a race portal can come to host a crystal challenge");
	CTR_TEST_CHECK(raceAtArenaPortal > 100, "an arena portal can come to host a race");
	CTR_TEST_CHECK(raceAtRelicOnly == 0, "a portal never gains an event it did not have");
	CTR_TEST_CHECK(dropped > 100, "events a track does not host are dropped");

	struct AdventureRules first = original;
	struct AdventureRules again = original;
	AdventureRandomizer_Destinations(&first, 77);
	AdventureRandomizer_Destinations(&again, 77);
	CTR_TEST_CHECK(memcmp(&first, &again, sizeof(first)) == 0, "a seed gives one arrangement");

	CTR_TEST_SECTION("Adapting events to the track");
	struct AdventureRules two;
	AdventureRules_Clear(&two);
	struct AdventureEvent trophy = {.kind = ADV_EVENT_TROPHY_RACE, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0, .level = SKULL_ROCK};
	struct AdventureEvent challenge = {.kind = ADV_EVENT_CTR_CHALLENGE, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0, .level = SKULL_ROCK};
	AdventureRules_AddEvent(&two, &trophy);
	AdventureRules_AddEvent(&two, &challenge);
	AdventureRandomizer_Adapt(&two);
	CTR_TEST_CHECK(two.eventCount == 1 && AdventureRules_FindEvent(&two, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_N_SANITY_BEACH, 0) == 0 && IsArena(two.events[0].level),
	               "a trophy race on a battle level becomes a crystal challenge and the CTR challenge goes");

	CTR_TEST_SECTION("Lowering thresholds");
	int completable = 0;
	int withDrops = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, seed);
		completable += AdventureValidation_LowerThresholds(&rules);
		withDrops += rules.eventCount < original.eventCount;
	}
	CTR_TEST_CHECK_EQ(completable, 200, "what the dropped events leave is always completable once the thresholds follow");
	CTR_TEST_CHECK(withDrops > 100, "even though events were dropped");
	struct AdventureRules fresh = original;
	CTR_TEST_CHECK(AdventureValidation_LowerThresholds(&fresh) && memcmp(&fresh, &original, sizeof(fresh)) == 0, "a completable adventure keeps its thresholds");

	CTR_TEST_SECTION("Rewards follow the role");
	int traded = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, seed);
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			traded += entry->kind == ADV_EVENT_CRYSTAL_ARENA && entry->positions[0].kind != ADV_REWARD_KIND_TOKEN;
			traded += entry->kind == ADV_EVENT_TROPHY_RACE && entry->positions[0].kind != ADV_REWARD_KIND_TROPHY;
		}
	}
	CTR_TEST_CHECK_EQ(traded, 0, "a crystal challenge always gives a token and a trophy race a trophy");
	CTR_TEST_SECTION("Active adventure");
	s_retail = original;
	memset(&s_active, 0, sizeof(s_active));
	CTR_TEST_CHECK(AdventureRandomizer_Apply(5) && s_begun == 1, "the active adventure becomes the randomized one");
	CTR_TEST_CHECK(memcmp(&s_active, &original, sizeof(original)) != 0 && AdventureValidation_Playable(&s_active), "which can still be completed");
	struct AdventureRules clean = s_active;
	AdventureRules_RemoveEvent(&s_active, 0);
	AdventureRandomizer_Apply(5);
	CTR_TEST_CHECK(memcmp(&s_active, &clean, sizeof(clean)) == 0, "the active adventure does not matter, the original campaign is what is shuffled");
	return CtrTest_Summary();
}
