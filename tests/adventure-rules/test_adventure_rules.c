#include <shared/ctr_test.h>
#include <common.h>
#include <string.h>
#include "retail_fixture.h"
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>

static void ClearRequirements(struct AdventureRules *rules)
{
	for (int event = 0; event < rules->eventCount; event++)
	{
		*AdventureRules_EditAccess(rules, event) = (struct AdventureRequirement){0};
	}
}

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	struct AdventureRetailSource source = retail.source;
	struct AdventureRules rules;
	struct AdventureProgress baseline = {0};

	CTR_TEST_SECTION("Retail baseline");
	AdventureRules_InitRetail(&rules, &source);
	AdventureProgress_GrantAll(&baseline, &rules);
	const struct AdventureRewardTotals totals = baseline.totals;
	CTR_TEST_CHECK_EQ(totals.trophies, 16, "retail has sixteen trophies");
	CTR_TEST_CHECK_EQ(totals.sapphireRelics, 18, "retail counts one relic per track");
	CTR_TEST_CHECK_EQ(totals.keys, 4, "retail has four boss keys");
	CTR_TEST_CHECK_EQ(totals.gems, 5, "retail has five gem cups");
	CTR_TEST_CHECK_EQ(totals.finales, 2, "retail has two Oxide wins");
	CTR_TEST_CHECK_EQ(totals.tokensTotal, 20, "retail has sixteen CTR tokens and four purple tokens");
	const int tokens[] = {ADV_REWARD_KIND_TOKEN_RED, ADV_REWARD_KIND_TOKEN_GREEN, ADV_REWARD_KIND_TOKEN_BLUE, ADV_REWARD_KIND_TOKEN_YELLOW, ADV_REWARD_KIND_TOKEN_PURPLE};
	const int gems[] = {ADV_REWARD_KIND_GEM_RED, ADV_REWARD_KIND_GEM_GREEN, ADV_REWARD_KIND_GEM_BLUE, ADV_REWARD_KIND_GEM_YELLOW, ADV_REWARD_KIND_GEM_PURPLE};
	for (int color = 0; color < ADV_RULES_TOKEN_COLOR_COUNT; color++)
	{
		CTR_TEST_CHECK_EQ(AdventureRewardTotals_TokensOfColor(&totals, color), 4, "each retail color has four tokens");
		CTR_TEST_CHECK(AdventureRules_TokenKind(color) == tokens[color] && AdventureRules_TokenColor(tokens[color]) == color, "tokens follow retail color order");
		CTR_TEST_CHECK(AdventureRules_GemKind(color) == gems[color] && AdventureRules_GemColor(gems[color]) == color, "gems follow retail color order");
	}
	CTR_TEST_CHECK(AdventureRewardTotals_TokensOfColor(&totals, -1) == 0 && AdventureRewardTotals_TokensOfColor(&totals, ADV_RULES_TOKEN_COLOR_COUNT) == 0,
	               "invalid colors have no tokens");
	CTR_TEST_CHECK(AdventureRules_TokenKind(-1) == ADV_REWARD_KIND_NONE && AdventureRules_GemKind(ADV_REWARD_GEM_COUNT) == ADV_REWARD_KIND_NONE,
	               "invalid colors yield no reward");
	CTR_TEST_CHECK(AdventureRules_TokenColor(ADV_REWARD_KIND_RELIC_SAPPHIRE) == -1 && AdventureRules_GemColor(ADV_REWARD_KIND_KEY) == -1,
	               "adjacent reward kinds have no color");

	CTR_TEST_SECTION("Partial counting and removal");
	struct AdventureProgress partial = {0};
	const struct AdventureRewardTotals *empty = &partial.totals;
	CTR_TEST_CHECK_EQ(empty->trophies + empty->sapphireRelics + empty->keys + empty->gems + empty->tokensTotal, 0, "nothing granted counts nothing");
	for (int i = 0; i < rules.eventCount; i++)
	{
		if (rules.events[i].kind == ADV_EVENT_RELIC_RACE)
		{
			AdventureProgress_Grant(&partial, &rules, i, ADV_RELIC_SAPPHIRE);
		}
	}
	CTR_TEST_CHECK_EQ(partial.totals.sapphireRelics, 18, "the sapphire position counts once per relic race");
	int before = rules.positionTotal;
	for (int i = rules.eventCount - 1; i >= 0; i--)
	{
		if (rules.events[i].kind == ADV_EVENT_RELIC_RACE && rules.portals[rules.events[i].hub][rules.events[i].portal].level == 3)
		{
			AdventureRules_RemoveEvent(&rules, i);
		}
	}
	CTR_TEST_CHECK_EQ(before - rules.positionTotal, 3, "removing a relic race removes its three positions");

	CTR_TEST_SECTION("Completion percent");
	CTR_TEST_CHECK_EQ(AdventureProgress_Percent(0, 10), 0, "nothing completed is 0%");
	CTR_TEST_CHECK_EQ(AdventureProgress_Percent(9, 10), 90, "the last missing objective stays below 101%");
	CTR_TEST_CHECK_EQ(AdventureProgress_Percent(10, 10), 101, "everything completed is 101%");
	CTR_TEST_CHECK_EQ(AdventureProgress_Percent(1, 0), 0, "an empty adventure does not divide by zero");
	CTR_TEST_CHECK_EQ(AdventureProgress_Percent(1, 101), 1, "percent is floored, not rounded");

	CTR_TEST_SECTION("Collection state");
	AdventureRules_InitRetail(&rules, &source);
	struct AdventureProgress progress = {0};
	int relicEvent = AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_THE_LOST_RUINS, 2);
	int ctrEvent = AdventureRules_FindEvent(&rules, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_THE_LOST_RUINS, 2);
	int newly[ADV_RULES_MAX_POSITIONS];
	CTR_TEST_CHECK(relicEvent >= 0 && ctrEvent >= 0 && relicEvent != ctrEvent, "portals resolve to distinct events");
	CTR_TEST_CHECK_EQ(AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, 9, 9), -1, "an unknown portal has no event");
	CTR_TEST_CHECK_EQ(AdventureProgress_GrantThrough(&progress, &rules, relicEvent, ADV_RELIC_PLATINUM, newly), 3, "platinum first grants all three positions");
	CTR_TEST_CHECK_EQ(AdventureProgress_GrantThrough(&progress, &rules, relicEvent, ADV_RELIC_PLATINUM, newly), 0, "a repeat grants nothing");
	struct AdventureProgress second = {0};
	CTR_TEST_CHECK_EQ(AdventureProgress_GrantThrough(&second, &rules, relicEvent, ADV_RELIC_SAPPHIRE, newly), 1, "sapphire grants one position");
	CTR_TEST_CHECK_EQ(AdventureProgress_GrantThrough(&second, &rules, relicEvent, ADV_RELIC_PLATINUM, newly), 2, "platinum afterwards grants only the missing two");
	CTR_TEST_CHECK(newly[0] == ADV_RELIC_GOLD && newly[1] == ADV_RELIC_PLATINUM, "the missing positions are reported in order");
	CTR_TEST_CHECK_EQ(second.completed, 3, "completed positions count each condition once");
	AdventureProgress_Grant(&second, &rules, ctrEvent, 0);
	CTR_TEST_CHECK_EQ(second.totals.sapphireRelics, 1, "only the sapphire relic position counts as a relic");
	CTR_TEST_CHECK(second.totals.goldRelics == 1 && second.totals.platinumRelics == 1, "the gold and platinum ones are counted apart");
	const struct AdventureClause goldClause = {.counter = ADV_COUNTER_GOLD_RELICS, .amount = 1};
	const struct AdventureClause platinumClause = {.counter = ADV_COUNTER_PLATINUM_RELICS, .amount = 1};
	CTR_TEST_CHECK(AdventureValidation_ClauseHave(&second, &goldClause) == 1 && AdventureValidation_ClauseHave(&second, &platinumClause) == 1,
	               "and a requirement can ask for each grade");
	CTR_TEST_CHECK_EQ(second.totals.tokensTotal, 1, "a granted token is counted");
	AdventureRules_RemoveEvent(&rules, relicEvent);
	CTR_TEST_CHECK_EQ(AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_THE_LOST_RUINS, 2), -1, "a removed event leaves its portal");

	CTR_TEST_SECTION("Progression validation");
	struct AdventureValidation check;
	AdventureRules_InitRetail(&rules, &source);
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(check.everythingReachable && check.finaleReachable && check.blockCount == 0, "retail requirements are fully completable");
	ClearRequirements(&rules);
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(check.everythingReachable && check.finaleReachable && check.blockCount == 0, "a rules set without requirements is fully reachable");

	int eventA = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	int eventB = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 1);
	AdventureRules_AddClause(AdventureRules_EditAccess(&rules, eventA), ADV_COUNTER_EVENT_WON, eventB, 1);
	AdventureRules_AddClause(AdventureRules_EditAccess(&rules, eventB), ADV_COUNTER_EVENT_WON, eventA, 1);
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.everythingReachable && check.unreachableCount == 2 * ADV_RULES_RACE_PORTAL_EVENTS && check.blockCount == check.unreachableCount && check.firstError == ADV_DIAG_BLOCKED,
	               "a circular dependency blocks both portals including their second activations");

	AdventureRules_InitRetail(&rules, &source);
	ClearRequirements(&rules);
	int cup = AdventureRules_FindEvent(&rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, 0);
	AdventureRules_AddClause(AdventureRules_EditAccess(&rules, cup), ADV_COUNTER_TOKEN_COLOR, 0, 4);
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(check.everythingReachable, "four tokens of a color are obtainable when four events award them");
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, 0));
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.everythingReachable && check.finaleReachable && check.blockCount == 1, "a blocked optional cup leaves the finale reachable");
	cup = AdventureRules_FindEvent(&rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, 0);
	CTR_TEST_CHECK(check.blocks[0].event == cup && check.blocks[0].clause.counter == ADV_COUNTER_TOKEN_COLOR &&
	               check.blocks[0].clause.amount == 4 && check.blocks[0].obtainable == 3,
	               "the diagnosis names four tokens needed and three obtainable");

	// The gem is out of reach only because of the cup.
	AdventureRules_AddClause(&rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_GEMS, 0, ADV_REWARD_GEM_COUNT);
	CTR_TEST_CHECK(AdventureValidation_LowerThresholds(&rules) && AdventureRules_Access(&rules, cup)->clauses[0].amount == 3 &&
	               AdventureRules_Amount(&rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_GEMS, 0) == ADV_REWARD_GEM_COUNT,
	               "a missing token lowers its cup, not who asks for the cup's gem");

	AdventureRules_InitRetail(&rules, &source);
	ClearRequirements(&rules);
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		rules.doors[door].requirement = (struct AdventureRequirement){0};
		AdventureRules_AddClause(&rules.doors[door].requirement, ADV_COUNTER_KEYS, 0, 1);
	}
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(check.everythingReachable, "doors that ask for a key open when the first hub's boss is reachable");
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, ADV_HUB_N_SANITY_BEACH, ADV_RULES_OXIDE_PORTAL));
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.everythingReachable && check.blocks[0].door == ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY && check.blocks[0].obtainable == 0,
	               "The Lost Ruins sit behind the door to Gem Stone Valley");
	CTR_TEST_CHECK(AdventureValidation_LowerThresholds(&rules) && rules.doors[ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY].requirement.clauses[0].amount > 0,
	               "a door whose reward is out of reach asks for another one");

	AdventureRules_InitRetail(&rules, &source);
	ClearRequirements(&rules);
	int finale = AdventureRules_FindEvent(&rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	AdventureRules_AddClause(AdventureRules_EditAccess(&rules, finale), ADV_COUNTER_EVENT_WON, 99, 1);
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.finaleReachable && check.firstError == ADV_DIAG_BAD_REFERENCE, "a reference to a missing event is a structural error");

	CTR_TEST_SECTION("Retail requirements");
	AdventureRules_InitRetail(&rules, &source);
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0));
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.finaleReachable && check.blocks[check.blockCount - 1].clause.counter == ADV_COUNTER_RELICS &&
	               check.blocks[check.blockCount - 1].clause.amount == ADV_OXIDE_FINAL_RELIC_COUNT &&
	               check.blocks[check.blockCount - 1].obtainable == ADV_OXIDE_FINAL_RELIC_COUNT - 1,
	               "Oxide's final challenge needs all eighteen relics");
	AdventureRules_InitRetail(&rules, &source);
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, ADV_HUB_N_SANITY_BEACH, ADV_RULES_OXIDE_PORTAL));
	AdventureValidation_Run(&rules, NULL, &check);
	CTR_TEST_CHECK(!check.finaleReachable, "without the first hub's key the later hubs and Oxide stay closed");

	CTR_TEST_SECTION("Pads and portals");
	AdventureRules_InitRetail(&rules, &source);
	struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT];
	AdventureRules_InitPads(pads, &source);
	CTR_TEST_CHECK(pads[SLIDE_COLISEUM].hub == ADV_HUB_GEM_STONE_VALLEY && pads[SLIDE_COLISEUM].portal == ADV_RULES_SLIDE_PORTAL,
	               "a relic-only pad is a Gem Stone Valley portal");
	CTR_TEST_CHECK(pads[CRASH_COVE].hub == ADV_HUB_N_SANITY_BEACH && pads[CRASH_COVE].portal == 0, "a race pad is its hub's portal");
	CTR_TEST_CHECK(pads[SKULL_ROCK].portal == ADV_RULES_ARENA_PORTAL && pads[ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + 2].portal == 2,
	               "so are the arenas and the cups");
	CTR_TEST_CHECK_EQ(pads[GEM_STONE_VALLEY].hub, -1, "a level that is no pad has no portal");
	bool portalsAreUnique = true;
	for (int a = 0; a < ADV_RULES_PAD_COUNT; a++)
	{
		for (int b = a + 1; b < ADV_RULES_PAD_COUNT; b++)
		{
			portalsAreUnique &= pads[a].hub < 0 || pads[b].hub < 0 || pads[a].hub != pads[b].hub || pads[a].portal != pads[b].portal;
		}
	}
	CTR_TEST_CHECK(portalsAreUnique, "no two pads share a portal");
	bool everyPortalExists = true;
	for (int event = 0; event < rules.eventCount; event++)
	{
		everyPortalExists &= AdventureRules_PortalExists(rules.events[event].kind, rules.events[event].hub, rules.events[event].portal);
	}
	CTR_TEST_CHECK(everyPortalExists, "every retail event stands at a portal the game has");
	CTR_TEST_CHECK(AdventureRules_PortalExists(ADV_EVENT_TROPHY_RACE, ADV_HUB_GEM_STONE_VALLEY, 0) && AdventureRules_PortalExists(ADV_EVENT_GEM_CUP, ADV_HUB_N_SANITY_BEACH, 0),
	               "the cups' portals host races and the others cups");
	CTR_TEST_CHECK(!AdventureRules_PortalExists(ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL) &&
	               !AdventureRules_PortalExists(ADV_EVENT_GEM_CUP, ADV_HUB_N_SANITY_BEACH, ADV_RULES_SLIDE_PORTAL), "but not the garages, nor portals the game lacks");
	CTR_TEST_CHECK(AdventureRules_Hosts(ADV_EVENT_GEM_CUP, AdventureRules_CupLevel(3)) && !AdventureRules_Hosts(ADV_EVENT_TROPHY_RACE, AdventureRules_CupLevel(3)) &&
	               !AdventureRules_Hosts(ADV_EVENT_GEM_CUP, CRASH_COVE), "a cup is played where the portal holds one");
	int crashCove = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	rules.portals[ADV_HUB_N_SANITY_BEACH][0].level = ROO_TUBES;
	CTR_TEST_CHECK_EQ(AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0), crashCove, "changing the destination keeps the portal's event");
	CTR_TEST_CHECK(AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 1) != crashCove,
	               "the new destination does not take over another portal's event");

	CTR_TEST_SECTION("Removing events");
	AdventureRules_InitRetail(&rules, &source);
	int removed = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	int oxideEvent = AdventureRules_FindEvent(&rules, ADV_EVENT_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	AdventureRules_AddClause(&rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_CHALLENGE],
	                         ADV_COUNTER_EVENT_WON, oxideEvent, 1);
	int eventsBefore = rules.eventCount;
	AdventureRules_RemoveEvent(&rules, removed);
	CTR_TEST_CHECK(rules.eventCount == eventsBefore - 1 && AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0) == -1,
	               "a removed event is gone from its portal");
	int challenge = AdventureRules_FindEvent(&rules, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, 0);
	CTR_TEST_CHECK(challenge >= 0 && AdventureRules_Access(&rules, challenge)->clauseCount == 1 &&
	               AdventureRules_Access(&rules, challenge)->clauses[0].counter == ADV_COUNTER_TROPHIES,
	               "without a trophy race the challenges use the opening gate");
	int last = AdventureRules_FindEvent(&rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	CTR_TEST_CHECK_EQ(AdventureRules_Access(&rules, last)->clauses[1].arg, oxideEvent - 1, "clauses on later events follow them");

	int remaining = AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	CTR_TEST_CHECK(AdventureRules_Access(&rules, remaining) == AdventureRules_Access(&rules, challenge), "both challenges share one activation");
	AdventureRules_RemoveEvent(&rules, challenge);
	remaining = AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	CTR_TEST_CHECK_EQ(AdventureRules_Access(&rules, remaining)->clauseCount, 1, "removing CTR preserves the portal lock");

	CTR_TEST_SECTION("Oxide garage");
	AdventureRules_InitRetail(&rules, &source);
	struct AdventurePortal *garage = &rules.portals[ADV_HUB_GEM_STONE_VALLEY][ADV_RULES_OXIDE_PORTAL];
	garage->access[ADV_ACTIVATION_CHALLENGE].clauseCount = 0;
	struct AdventureProgress atGarage = {0};
	atGarage.totals.keys = ADV_REWARD_BOSS_KEY_COUNT;
	int rematch = garage->events[ADV_EVENT_FINAL_BOSS];
	CTR_TEST_CHECK(!AdventureValidation_EventOpen(&rules, &atGarage, rematch), "the rematch follows the first win even with no extra conditions");
	AdventureProgress_Grant(&atGarage, &rules, garage->events[ADV_EVENT_BOSS], 0);
	CTR_TEST_CHECK(AdventureValidation_EventOpen(&rules, &atGarage, rematch), "the first win activates the same garage again");
	AdventureRules_RemoveEvent(&rules, garage->events[ADV_EVENT_BOSS]);
	CTR_TEST_CHECK(!AdventureValidation_Playable(&rules), "a missing garage race cannot lead to a playable rematch");

	CTR_TEST_SECTION("Physical doors");
	AdventureRules_InitRetail(&rules, &source);
	rules.doors[ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS].requirement.clauses[0].amount = 5;
	AdventureValidation_Run(&rules, NULL, &check);
	int blockedCups = 0;
	for (int i = 0; i < check.blockCount; i++)
	{
		blockedCups += check.blocks[i].door == ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS;
	}
	CTR_TEST_CHECK(!check.everythingReachable && blockedCups == ADV_REWARD_GEM_COUNT,
	               "a closed cup door blocks the cups even with enough tokens");
	CTR_TEST_CHECK(AdventureValidation_LowerThresholds(&rules) &&
	               rules.doors[ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS].requirement.clauses[0].amount == 4,
	               "repair changes the door the game actually checks");
	rules.doors[ADV_DOOR_BEACH_TO_GLACIER_PARK].requirement.clauses[0].amount = 5;
	CTR_TEST_CHECK(AdventureValidation_Playable(&rules), "Glacier Park can still be entered from the ruins");
	rules.doors[ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK].requirement.clauses[0].amount = 5;
	CTR_TEST_CHECK(!AdventureValidation_Playable(&rules), "closing both entrances blocks progression");
	AdventureRules_InitRetail(&rules, &source);
	ClearRequirements(&rules);
	// The door to Gem Stone Valley never opens, the one to Glacier Park does.
	rules.doors[ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY].requirement.clauses[0].amount = 5;
	rules.doors[ADV_DOOR_BEACH_TO_GLACIER_PARK].requirement.clauses[0].amount = 1;
	CTR_TEST_CHECK(AdventureValidation_Playable(&rules), "the ruins and Gem Stone Valley can be entered from Glacier Park");

	AdventureRules_InitRetail(&rules, &source);
	ClearRequirements(&rules);
	rules.doors[ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS].requirement.clauses[0].amount = 5;
	// The red cup changes places with Crash Cove.
	rules.portals[ADV_HUB_N_SANITY_BEACH][0].level = (int16_t)AdventureRules_CupLevel(0);
	rules.portals[ADV_HUB_GEM_STONE_VALLEY][0].level = CRASH_COVE;
	AdventureRules_ChangeKind(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, 0), ADV_EVENT_TROPHY_RACE);
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, 0));
	AdventureRules_RemoveEvent(&rules, AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0));
	const int movedCup = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0);
	AdventureRules_ChangeKind(&rules, movedCup, ADV_EVENT_GEM_CUP);
	CTR_TEST_CHECK_EQ(rules.events[movedCup].positions[0], ADV_REWARD_KIND_GEM_RED, "a race that becomes a cup grants the cup's gem");
	const struct AdventureProgress none = {0};
	CTR_TEST_CHECK(AdventureValidation_EventOpen(&rules, &none, movedCup), "a cup outside the cups' room needs no door");
	const int insideRace = AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_GEM_STONE_VALLEY, 0);
	AdventureValidation_Run(&rules, NULL, &check);
	bool raceBehindDoor = false;
	for (int i = 0; i < check.blockCount; i++)
	{
		raceBehindDoor |= check.blocks[i].event == insideRace && check.blocks[i].door == ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS;
	}
	CTR_TEST_CHECK(raceBehindDoor, "and a race in the room does");

	CTR_TEST_SECTION("Hub levels");
	CTR_TEST_CHECK_EQ(AdventureRules_HubOfLevel(GEM_STONE_VALLEY), ADV_HUB_GEM_STONE_VALLEY, "Gem Stone Valley is the first hub");
	CTR_TEST_CHECK_EQ(AdventureRules_HubOfLevel(CITADEL_CITY), ADV_HUB_CITADEL_CITY, "Citadel City is the last hub");
	CTR_TEST_CHECK_EQ(AdventureRules_HubOfLevel(CRASH_COVE), -1, "a race track is not a hub");
	CTR_TEST_CHECK_EQ(AdventureRules_HubOfLevel(CITADEL_CITY + 1), -1, "a level past the hubs is not a hub");
	CTR_TEST_SECTION("What a portal can host");
	struct AdventureRules hosts;
	AdventureRules_Clear(&hosts);
	struct AdventureEvent race = {.kind = ADV_EVENT_TROPHY_RACE, .hub = ADV_HUB_GEM_STONE_VALLEY, .portal = ADV_RULES_TURBO_PORTAL};
	CTR_TEST_CHECK(AdventureRules_AddEvent(&hosts, &race) >= 0, "a trophy race on a relic-only track");
	race.kind = ADV_EVENT_CRYSTAL_ARENA;
	race.hub = ADV_HUB_N_SANITY_BEACH;
	race.portal = 0;
	hosts.portals[race.hub][race.portal].level = SKULL_ROCK;
	CTR_TEST_CHECK(AdventureRules_AddEvent(&hosts, &race) >= 0, "a crystal challenge at a race portal");
	CTR_TEST_CHECK(AdventureRules_AddEvent(&hosts, &race) < 0, "a portal holds one event of a kind");
	struct AdventureEvent cupEvent = {.kind = ADV_EVENT_GEM_CUP, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0};
	hosts.portals[cupEvent.hub][cupEvent.portal].level = (int16_t)AdventureRules_CupLevel(2);
	const int cupAdded = AdventureRules_AddEvent(&hosts, &cupEvent);
	CTR_TEST_CHECK(cupAdded >= 0, "a gem cup at a race portal");
	AdventureRules_RemoveEvent(&hosts, cupAdded);
	AdventureRules_ChangeKind(&hosts, 1, ADV_EVENT_TROPHY_RACE);
	CTR_TEST_CHECK(AdventureRules_FindEvent(&hosts, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0) == 1 &&
	               AdventureRules_FindEvent(&hosts, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_N_SANITY_BEACH, 0) == -1,
	               "an event can become another kind");

	CTR_TEST_SECTION("Editing a portal");
	AdventureRules_InitRetail(&rules, &source);
	const struct AdventurePortal *edited = &rules.portals[ADV_HUB_N_SANITY_BEACH][0];
	rules.events[edited->events[ADV_EVENT_TROPHY_RACE]].positions[0] = ADV_REWARD_KIND_KEY;
	rules.events[edited->events[ADV_EVENT_RELIC_RACE]].positions[ADV_RELIC_GOLD] = ADV_REWARD_KIND_GEM_BLUE;
	AdventureRules_SetDestination(&rules, ADV_HUB_N_SANITY_BEACH, 0, SLIDE_COLISEUM, 1);
	CTR_TEST_CHECK(edited->level == SLIDE_COLISEUM && edited->events[ADV_EVENT_CTR_CHALLENGE] < 0, "a track takes away what it does not host");
	CTR_TEST_CHECK(rules.events[edited->events[ADV_EVENT_TROPHY_RACE]].positions[0] == ADV_REWARD_KIND_KEY &&
	                   rules.events[edited->events[ADV_EVENT_RELIC_RACE]].positions[ADV_RELIC_GOLD] == ADV_REWARD_KIND_GEM_BLUE,
	               "and the events that stay keep their rewards");
	AdventureRules_SetDestination(&rules, ADV_HUB_N_SANITY_BEACH, 0, ROO_TUBES, 1);
	CTR_TEST_CHECK_EQ(rules.events[edited->events[ADV_EVENT_CTR_CHALLENGE]].positions[0], ADV_REWARD_KIND_TOKEN_GREEN, "an event it gains gives the original reward");
	AdventureRules_SetDestination(&rules, ADV_HUB_N_SANITY_BEACH, 0, AdventureRules_CupLevel(1), 0);
	AdventureRules_SetDestination(&rules, ADV_HUB_N_SANITY_BEACH, 0, AdventureRules_CupLevel(3), 0);
	CTR_TEST_CHECK(edited->events[ADV_EVENT_TROPHY_RACE] < 0 && edited->events[ADV_EVENT_RELIC_RACE] < 0 &&
	                   rules.events[edited->events[ADV_EVENT_GEM_CUP]].positions[0] == ADV_REWARD_KIND_GEM_YELLOW,
	               "a cup stands alone and brings its gem, even in place of another");
	AdventureRules_RemoveEvent(&rules, edited->events[ADV_EVENT_GEM_CUP]);
	AdventureRules_SetDestination(&rules, ADV_HUB_N_SANITY_BEACH, 0, CRASH_COVE, 0);
	CTR_TEST_CHECK(edited->events[ADV_EVENT_TROPHY_RACE] >= 0 && edited->events[ADV_EVENT_CTR_CHALLENGE] >= 0 && edited->events[ADV_EVENT_RELIC_RACE] >= 0,
	               "a portal left without events gets those of its new track");
	const int events = rules.eventCount;
	AdventureRules_OfferEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, 0, 0);
	AdventureRules_OfferEvent(&rules, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_N_SANITY_BEACH, 0, 0);
	CTR_TEST_CHECK_EQ(rules.eventCount, events, "an event is offered once, and only where it can be held");
	AdventureRules_RemoveEvent(&rules, edited->events[ADV_EVENT_RELIC_RACE]);
	AdventureRules_OfferEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, 0, 0);
	CTR_TEST_CHECK_EQ(rules.positionTotal, 99 + 2, "one given back counts all its rewards");

	CTR_TEST_SECTION("Editing a requirement");
	struct AdventureRequirement asked = {0};
	AdventureRules_AddClause(&asked, ADV_COUNTER_TROPHIES, 0, 0);
	CTR_TEST_CHECK(AdventureRules_SetAmount(&asked, ADV_COUNTER_KEYS, 0, 2) && asked.clauseCount == 1 && AdventureRules_Amount(&asked, ADV_COUNTER_KEYS, 0) == 2,
	               "something new takes the place of what asked for nothing");
	for (int color = 0; color < ADV_RULES_MAX_CLAUSES - 1; color++)
	{
		AdventureRules_SetAmount(&asked, ADV_COUNTER_TOKEN_COLOR, color, color + 1);
	}
	CTR_TEST_CHECK(!AdventureRules_SetAmount(&asked, ADV_COUNTER_GEMS, 0, 1) && asked.clauseCount == ADV_RULES_MAX_CLAUSES, "one too many is refused");
	CTR_TEST_CHECK(AdventureRules_SetAmount(&asked, ADV_COUNTER_TOKEN_COLOR, 1, 3) && AdventureRules_Amount(&asked, ADV_COUNTER_TOKEN_COLOR, 1) == 3 &&
	                   AdventureRules_Amount(&asked, ADV_COUNTER_TOKEN_COLOR, 0) == 1,
	               "colors are told apart");
	CTR_TEST_CHECK(AdventureRules_SetAmount(&asked, ADV_COUNTER_KEYS, 0, 0) && asked.clauseCount == ADV_RULES_MAX_CLAUSES - 1 &&
	                   AdventureRules_Amount(&asked, ADV_COUNTER_KEYS, 0) == 0,
	               "an amount of none drops the clause");

	return CtrTest_Summary();
}
