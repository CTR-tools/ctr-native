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

const struct AdventureRules *AdventureSession_Rules(void)
{
	return &s_active;
}

void AdventureSession_BeginCustom(const struct AdventureRules *rules)
{
	s_active = *rules;
	s_begun++;
}

#include <game/adventure-rules/AdventureRandomizer.c>

static int LevelAt(const struct AdventureRules *rules, int kind, int hub, int portal)
{
	return rules->events[AdventureRules_FindEvent(rules, kind, hub, portal)].level;
}

// Whether the rules play each track once per portal and only where it suits.
static bool Arranged(const struct AdventureRules *rules)
{
	int played[GEM_STONE_VALLEY + 1] = {0};
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->level >= 0 && !AdventureRules_LevelFits(entry->kind, entry->level))
		{
			return false;
		}
		const bool firstAtPortal = entry->level >= 0 && AdventureRules_FindEvent(rules, entry->kind, entry->hub, entry->portal) == event &&
		                           (entry->kind == ADV_EVENT_TROPHY_RACE || entry->kind == ADV_EVENT_CRYSTAL_ARENA ||
		                            AdventureRules_FindEvent(rules, ADV_EVENT_TROPHY_RACE, entry->hub, entry->portal) < 0);
		played[entry->level >= 0 ? entry->level : 0] += firstAtPortal;
	}
	for (int level = 0; level < GEM_STONE_VALLEY; level++)
	{
		if (played[level] > 1)
		{
			return false;
		}
	}
	return true;
}

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRules original;
	AdventureRules_InitRetail(&original, &retail.source);

	CTR_TEST_SECTION("Destinations");
	int moved = 0;
	int unsuited = 0;
	int lettersMoved = 0;
	int splitPortals = 0;
	for (uint32_t seed = 1; seed <= 500; seed++)
	{
		struct AdventureRules rules = original;
		if (!AdventureRandomizer_Destinations(&rules, seed))
		{
			unsuited++;
			continue;
		}
		unsuited += !Arranged(&rules);
		moved += LevelAt(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0) != CRASH_COVE;
		const int slide = LevelAt(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE);
		lettersMoved += slide != SLIDE_COLISEUM && slide != TURBO_TRACK;
		for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
		{
			for (int portal = 0; portal < ADV_RULES_HUB_PORTAL_COUNT; portal++)
			{
				const int level = LevelAt(&rules, ADV_EVENT_TROPHY_RACE, hub, portal);
				splitPortals += LevelAt(&rules, ADV_EVENT_CTR_CHALLENGE, hub, portal) != level || LevelAt(&rules, ADV_EVENT_RELIC_RACE, hub, portal) != level;
			}
		}
	}
	CTR_TEST_CHECK_EQ(unsuited, 0, "every seed gives each portal its own track, and one that suits it");
	CTR_TEST_CHECK(moved > 400, "most seeds move a track");
	CTR_TEST_CHECK_EQ(lettersMoved, 0, "the tracks without CTR letters only trade the portals that need no letters");
	CTR_TEST_CHECK_EQ(splitPortals, 0, "a portal's trophy, CTR and relic races stay on one track");

	struct AdventureRules first = original;
	struct AdventureRules again = original;
	AdventureRandomizer_Destinations(&first, 77);
	AdventureRandomizer_Destinations(&again, 77);
	CTR_TEST_CHECK(memcmp(&first, &again, sizeof(first)) == 0, "a seed gives one arrangement");
	CTR_TEST_CHECK_EQ(first.eventCount, original.eventCount, "no event is added or lost");
	int arenaMoved = 0;
	for (uint32_t seed = 1; seed <= 100; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, seed);
		const int level = LevelAt(&rules, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL);
		arenaMoved += level != retail.source.arenaLevels[ADV_HUB_N_SANITY_BEACH];
	}
	CTR_TEST_CHECK(arenaMoved > 50, "the arenas trade battle levels among themselves");

	CTR_TEST_SECTION("A track that fits one portal only");
	struct AdventureRules narrow;
	AdventureRules_Clear(&narrow);
	struct AdventureEvent challenge = {.kind = ADV_EVENT_CTR_CHALLENGE, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0, .level = CRASH_COVE};
	struct AdventureEvent trophy = challenge;
	trophy.kind = ADV_EVENT_TROPHY_RACE;
	trophy.portal = 1;
	trophy.level = SLIDE_COLISEUM;
	AdventureRules_AddEvent(&narrow, &challenge);
	AdventureRules_AddEvent(&narrow, &trophy);
	int arrangedEveryTime = 0;
	for (uint32_t seed = 1; seed <= 50; seed++)
	{
		struct AdventureRules rules = narrow;
		arrangedEveryTime += AdventureRandomizer_Destinations(&rules, seed) && LevelAt(&rules, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, 0) == CRASH_COVE;
	}
	CTR_TEST_CHECK_EQ(arrangedEveryTime, 50, "the CTR portal keeps its only track however the order falls");

	CTR_TEST_SECTION("No arrangement");
	struct AdventureRules stuck;
	AdventureRules_Clear(&stuck);
	challenge.level = CRASH_COVE;
	AdventureRules_AddEvent(&stuck, &challenge);
	challenge.portal = 1;
	challenge.level = ROO_TUBES;
	AdventureRules_AddEvent(&stuck, &challenge);
	stuck.events[1].level = SLIDE_COLISEUM;
	struct AdventureRules untouched = stuck;
	CTR_TEST_CHECK(!AdventureRandomizer_Destinations(&stuck, 3) && memcmp(&stuck, &untouched, sizeof(stuck)) == 0,
	               "two CTR portals with one lettered track left change nothing");

	CTR_TEST_SECTION("Active adventure");
	s_active = original;
	CTR_TEST_CHECK(AdventureRandomizer_Apply(5) && s_begun == 1, "the active adventure becomes the randomized one");
	CTR_TEST_CHECK(memcmp(&s_active, &original, sizeof(original)) != 0 && AdventureValidation_Playable(&s_active), "which can still be completed");
	return CtrTest_Summary();
}
