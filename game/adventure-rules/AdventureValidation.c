#include "AdventureValidation.h"

#include <string.h>

static bool AdventureClause_ValidReference(const struct AdventureRules *rules, const struct AdventureClause *clause)
{
	switch (clause->counter)
	{
	case ADV_COUNTER_HUB_TROPHIES: return clause->arg >= 0 && clause->arg < LOAD_ADV_HUB_COUNT;
	case ADV_COUNTER_TOKEN_COLOR: return clause->arg >= 0 && clause->arg < ADV_RULES_TOKEN_COLOR_COUNT;
	case ADV_COUNTER_EVENT_WON: return clause->arg >= 0 && clause->arg < rules->eventCount;
	case ADV_COUNTER_COUNT: return false;
	default: return true;
	}
}

int AdventureValidation_ClauseHave(const struct AdventureProgress *progress, const struct AdventureClause *clause)
{
	const struct AdventureRewardTotals *totals = &progress->totals;
	switch (clause->counter)
	{
	case ADV_COUNTER_TROPHIES: return totals->trophies;
	case ADV_COUNTER_HUB_TROPHIES: return totals->trophiesByHub[clause->arg];
	case ADV_COUNTER_RELICS: return totals->sapphireRelics;
	case ADV_COUNTER_GOLD_RELICS: return totals->goldRelics;
	case ADV_COUNTER_PLATINUM_RELICS: return totals->platinumRelics;
	case ADV_COUNTER_KEYS: return totals->keys;
	case ADV_COUNTER_GEMS: return totals->gems;
	case ADV_COUNTER_TOKENS: return totals->tokensTotal;
	case ADV_COUNTER_TOKEN_COLOR: return AdventureRewardTotals_TokensOfColor(totals, clause->arg);
	case ADV_COUNTER_EVENT_WON: return progress->granted[clause->arg][0];
	default: return 0;
	}
}

// Index of the first unmet clause, -1 when the requirement holds, -2 for a bad reference.
static int AdventureRequirement_FirstUnmet(const struct AdventureRules *rules, const struct AdventureProgress *progress,
                                           const struct AdventureRequirement *requirement)
{
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		const struct AdventureClause *clause = &requirement->clauses[i];
		if (!AdventureClause_ValidReference(rules, clause))
		{
			return -2;
		}
		if (AdventureValidation_ClauseHave(progress, clause) < clause->amount)
		{
			return i;
		}
	}
	return -1;
}

static bool AdventureValidation_DoorOpen(const struct AdventureRules *rules, const struct AdventureProgress *progress, int door)
{
	return AdventureProgress_IsDoorOpen(progress, door) ||
	       AdventureValidation_RequirementSatisfied(rules, progress, &rules->doors[door].requirement);
}

// The door that keeps the player out of a hub, or out of the cups' room in Gem Stone Valley;
// -1 when there is a way in. The beach leads to Gem Stone Valley, open to the ruins, and to
// Glacier Park, and another door joins the ruins and Glacier Park.
static int AdventureValidation_BlockingDoor(const struct AdventureRules *rules, const struct AdventureProgress *progress, int hub, bool cupRoom)
{
	const bool toValley = AdventureValidation_DoorOpen(rules, progress, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY);
	const bool toGlacier = AdventureValidation_DoorOpen(rules, progress, ADV_DOOR_BEACH_TO_GLACIER_PARK);
	const bool ruinsToGlacier = AdventureValidation_DoorOpen(rules, progress, ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK);
	int inner = -1;
	switch (hub)
	{
	case ADV_HUB_GEM_STONE_VALLEY:
	case ADV_HUB_THE_LOST_RUINS:
		if (!toValley && !(toGlacier && ruinsToGlacier))
		{
			return ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY;
		}
		inner = cupRoom ? ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS : -1;
		break;
	case ADV_HUB_GLACIER_PARK:
	case ADV_HUB_CITADEL_CITY:
		if (!toGlacier && !(toValley && ruinsToGlacier))
		{
			return toValley ? ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK : ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY;
		}
		inner = hub == ADV_HUB_CITADEL_CITY ? ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY : -1;
		break;
	default:
		break;
	}
	return inner >= 0 && !AdventureValidation_DoorOpen(rules, progress, inner) ? inner : -1;
}

const struct AdventureRequirement *AdventureValidation_EventGate(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	if (event < 0 || event >= rules->eventCount)
	{
		return NULL;
	}
	const struct AdventureEvent *entry = &rules->events[event];
	const int first = AdventureRules_Predecessor(&rules->portals[entry->hub][entry->portal], entry->kind);
	// The rematch always needs the garage's opening race, even in a hand-edited profile.
	const bool follows = first >= 0 || entry->kind == ADV_EVENT_FINAL_BOSS;
	return follows && !AdventureProgress_IsGranted(progress, first, 0) ? NULL : AdventureRules_Access(rules, event);
}

static int AdventureValidation_RouteDoor(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	const struct AdventureEvent *entry = &rules->events[event];
	return AdventureValidation_BlockingDoor(rules, progress, entry->hub, AdventureRules_InCupRoom(entry->hub, entry->portal));
}

// One of any reward the progress holds; an amount of none when it holds nothing.
static struct AdventureClause AdventureValidation_AnyHeld(const struct AdventureProgress *progress)
{
	static const int counters[] = {
		ADV_COUNTER_TROPHIES, ADV_COUNTER_RELICS, ADV_COUNTER_KEYS, ADV_COUNTER_GEMS,
		ADV_COUNTER_GOLD_RELICS, ADV_COUNTER_PLATINUM_RELICS, ADV_COUNTER_TOKENS,
	};
	for (size_t i = 0; i < sizeof(counters) / sizeof(counters[0]); i++)
	{
		const struct AdventureClause clause = {.counter = (uint8_t)counters[i], .amount = 1};
		if (AdventureValidation_ClauseHave(progress, &clause) > 0)
		{
			return clause;
		}
	}
	return (struct AdventureClause){.counter = ADV_COUNTER_TROPHIES};
}

static void AdventureValidation_Explain(const struct AdventureRules *rules, const struct AdventureProgress *sim,
                                        const struct AdventureProgress *everything, int event, struct AdventureValidation *result)
{
	struct AdventureBlock *block = &result->blocks[result->blockCount];
	block->event = event;
	block->door = AdventureValidation_RouteDoor(rules, sim, event);
	const struct AdventureRequirement *source = block->door >= 0 ? &rules->doors[block->door].requirement : AdventureValidation_EventGate(rules, sim, event);
	if (source == NULL)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		const int first = AdventureRules_Predecessor(&rules->portals[entry->hub][entry->portal], entry->kind);
		if (first < 0)
		{
			result->firstError = ADV_DIAG_BAD_REFERENCE;
			return;
		}
		block->clause = (struct AdventureClause){.counter = ADV_COUNTER_EVENT_WON, .arg = (int8_t)first, .amount = 1};
	}
	else
	{
		int unmet = AdventureRequirement_FirstUnmet(rules, sim, source);
		if (unmet < 0)
		{
			result->firstError = ADV_DIAG_BAD_REFERENCE;
			return;
		}
		block->clauseIndex = unmet;
		block->clause = source->clauses[unmet];
		block->obtainable = AdventureValidation_ClauseHave(sim, &block->clause);
		block->offered = AdventureValidation_ClauseHave(everything, &block->clause);
		block->substitute = AdventureValidation_AnyHeld(sim);
	}
	result->blockCount++;
	if (result->firstError == ADV_DIAG_NONE)
	{
		result->firstError = ADV_DIAG_BLOCKED;
	}
}

void AdventureValidation_Run(const struct AdventureRules *rules, const struct AdventureProgress *start, struct AdventureValidation *result)
{
	struct AdventureProgress sim = {0};
	bool changed = true;
	memset(result, 0, sizeof(*result));
	if (start != NULL)
	{
		sim = *start;
	}
	while (changed)
	{
		changed = false;
		for (int event = 0; event < rules->eventCount; event++)
		{
			int count = rules->events[event].positionCount;
			if (count && AdventureValidation_EventOpen(rules, &sim, event))
			{
				changed |= AdventureProgress_GrantThrough(&sim, rules, event, count - 1, NULL) > 0;
			}
		}
	}

	struct AdventureProgress everything = sim;
	AdventureProgress_GrantAll(&everything, rules);
	result->finaleReachable = true;
	bool anyFinale = false;
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->positionCount == 0)
		{
			continue;
		}
		bool won = AdventureProgress_IsGranted(&sim, event, entry->positionCount - 1);
		anyFinale |= entry->kind == ADV_EVENT_FINAL_BOSS;
		if (!won)
		{
			result->unreachableCount++;
			result->finaleReachable &= entry->kind != ADV_EVENT_FINAL_BOSS;
			AdventureValidation_Explain(rules, &sim, &everything, event, result);
		}
	}
	result->finaleReachable &= anyFinale;
	result->everythingReachable = result->unreachableCount == 0;
}

bool AdventureValidation_RequirementMet(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	return event >= 0 && event < rules->eventCount &&
	       AdventureRequirement_FirstUnmet(rules, progress, AdventureRules_Access(rules, event)) == -1;
}

bool AdventureValidation_EventOpen(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	const struct AdventureRequirement *gate = AdventureValidation_EventGate(rules, progress, event);
	return gate != NULL && AdventureValidation_RouteDoor(rules, progress, event) < 0 && AdventureValidation_RequirementSatisfied(rules, progress, gate);
}

bool AdventureValidation_RequirementSatisfied(const struct AdventureRules *rules, const struct AdventureProgress *progress,
                                              const struct AdventureRequirement *requirement)
{
	return AdventureRequirement_FirstUnmet(rules, progress, requirement) == -1;
}

bool AdventureValidation_IsComplete(const struct AdventureValidation *validation)
{
	return validation->firstError == ADV_DIAG_NONE && validation->finaleReachable && validation->everythingReachable;
}

bool AdventureValidation_Playable(const struct AdventureRules *rules)
{
	struct AdventureValidation validation;
	AdventureValidation_Run(rules, NULL, &validation);
	return AdventureValidation_IsComplete(&validation);
}

// Who gives way first when the adventure stops. Portals asking for trophies lead to more of them,
// which the bosses may be waiting for; keys are usually missing because a boss is out of reach.
enum AdventureLowerOrder
{
	// More than the whole adventure holds: no other change can help.
	ADV_LOWER_IMPOSSIBLE,
	ADV_LOWER_PORTAL_TROPHIES,
	ADV_LOWER_BOSS_TROPHIES,
	ADV_LOWER_OTHERS,
	ADV_LOWER_KEYS,
};

static bool AdventureValidation_IsImpossible(const struct AdventureBlock *block)
{
	return block->offered < block->clause.amount;
}

int AdventureValidation_LoweredAmount(const struct AdventureBlock *block)
{
	return AdventureValidation_IsImpossible(block) ? block->offered : block->obtainable;
}

static int AdventureValidation_LowerOrder(const struct AdventureRules *rules, const struct AdventureBlock *block)
{
	if (AdventureValidation_IsImpossible(block))
	{
		return ADV_LOWER_IMPOSSIBLE;
	}
	switch (block->clause.counter)
	{
	case ADV_COUNTER_TROPHIES:
	case ADV_COUNTER_HUB_TROPHIES: return rules->events[block->event].kind == ADV_EVENT_BOSS ? ADV_LOWER_BOSS_TROPHIES : ADV_LOWER_PORTAL_TROPHIES;
	case ADV_COUNTER_KEYS: return ADV_LOWER_KEYS;
	default: return ADV_LOWER_OTHERS;
	}
}

const struct AdventureBlock *AdventureValidation_BlockToLower(const struct AdventureRules *rules, const struct AdventureValidation *validation)
{
	const struct AdventureBlock *best = NULL;
	for (int i = 0; i < validation->blockCount; i++)
	{
		const struct AdventureBlock *block = &validation->blocks[i];
		if (block->clause.counter == ADV_COUNTER_EVENT_WON)
		{
			continue;
		}
		const int order = AdventureValidation_LowerOrder(rules, block);
		const int bestOrder = best != NULL ? AdventureValidation_LowerOrder(rules, best) : order;
		if (best == NULL || order < bestOrder ||
		    (order == bestOrder && block->clause.amount - block->obtainable < best->clause.amount - best->obtainable))
		{
			best = block;
		}
	}
	return best;
}

static void AdventureValidation_Lower(struct AdventureRules *rules, const struct AdventureBlock *block)
{
	struct AdventureRequirement *requirement = block->door >= 0 ? &rules->doors[block->door].requirement
	                                         : AdventureRules_EditAccess(rules, block->event);
	struct AdventureClause *clause = &requirement->clauses[block->clauseIndex];
	const int kind = rules->events[block->event].kind;
	const bool mustAsk = block->door >= 0 || kind == ADV_EVENT_BOSS || kind == ADV_EVENT_FINAL_BOSS;
	const int amount = AdventureValidation_LoweredAmount(block);
	if (mustAsk && amount == 0)
	{
		*clause = block->substitute;
	}
	else
	{
		clause->amount = (int16_t)amount;
	}
}

bool AdventureValidation_LowerThresholds(struct AdventureRules *rules)
{
	struct AdventureValidation validation;
	AdventureValidation_Run(rules, NULL, &validation);
	// One at a time: most of what is blocked only waits for what comes before it.
	for (const struct AdventureBlock *block; (block = AdventureValidation_BlockToLower(rules, &validation)) != NULL;)
	{
		AdventureValidation_Lower(rules, block);
		AdventureValidation_Run(rules, NULL, &validation);
	}
	return AdventureValidation_IsComplete(&validation);
}
