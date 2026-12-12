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

// Follow the route from the beach, including either entrance to Glacier Park.
static bool AdventureValidation_Access(const struct AdventureRules *rules, const struct AdventureProgress *progress,
                                       int hub, bool cups, struct AdventureBlock *block)
{
	block->door = -1;
	block->hub = hub;
	block->blockedByHub = true;
	if (!AdventureValidation_RequirementSatisfied(rules, progress, &rules->hubAccess[hub]))
	{
		return false;
	}
	if (hub == ADV_HUB_CITADEL_CITY && !AdventureValidation_Access(rules, progress, ADV_HUB_GLACIER_PARK, false, block))
	{
		return false;
	}
	if (hub == ADV_HUB_GLACIER_PARK && !AdventureValidation_DoorOpen(rules, progress, ADV_DOOR_BEACH_TO_GLACIER_PARK))
	{
		if (!AdventureValidation_Access(rules, progress, ADV_HUB_THE_LOST_RUINS, false, block))
		{
			return false;
		}
		block->door = ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK;
	}
	else if (hub == ADV_HUB_CITADEL_CITY)
	{
		block->door = ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY;
	}
	else if (hub == ADV_HUB_GEM_STONE_VALLEY)
	{
		block->door = ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY;
		if (cups && AdventureValidation_DoorOpen(rules, progress, block->door))
		{
			block->door = ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS;
		}
	}
	return block->door < 0 || AdventureValidation_DoorOpen(rules, progress, block->door);
}

// Resolve the first gate on the route that still matters for this activation.
static const struct AdventureRequirement *AdventureValidation_Gate(const struct AdventureRules *rules,
                                                                   const struct AdventureProgress *progress, int event,
                                                                   struct AdventureBlock *block)
{
	const struct AdventureEvent *entry = &rules->events[event];
	int hub = entry->hub;
	block->event = event;
	if (!AdventureValidation_Access(rules, progress, hub, entry->kind == ADV_EVENT_GEM_CUP, block))
	{
		return block->door >= 0 ? &rules->doors[block->door].requirement : &rules->hubAccess[block->hub];
	}
	block->door = -1;
	block->blockedByHub = false;
	const struct AdventurePortal *portal = &rules->portals[hub][entry->portal];
	int first = AdventureRules_Predecessor(portal, entry->kind);
	// The rematch always needs the garage's opening race, even in a hand-edited profile.
	if ((first >= 0 || entry->kind == ADV_EVENT_FINAL_BOSS) && !AdventureProgress_IsGranted(progress, first, 0))
	{
		block->clause = (struct AdventureClause){.counter = ADV_COUNTER_EVENT_WON, .arg = (int8_t)first, .amount = 1};
		return NULL;
	}
	return AdventureRules_Access(rules, event);
}

static void AdventureValidation_Explain(const struct AdventureRules *rules, const struct AdventureProgress *sim, int event,
                                        struct AdventureValidation *result)
{
	struct AdventureBlock *block = &result->blocks[result->blockCount];
	const struct AdventureRequirement *source = AdventureValidation_Gate(rules, sim, event, block);
	if (source == NULL && block->clause.arg < 0)
	{
		result->firstError = ADV_DIAG_BAD_REFERENCE;
		return;
	}
	if (source != NULL)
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
			AdventureValidation_Explain(rules, &sim, event, result);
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

const struct AdventureRequirement *AdventureValidation_EventGate(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	struct AdventureBlock block;
	return event >= 0 && event < rules->eventCount ? AdventureValidation_Gate(rules, progress, event, &block) : NULL;
}

bool AdventureValidation_EventOpen(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	const struct AdventureRequirement *gate = AdventureValidation_EventGate(rules, progress, event);
	return gate != NULL && AdventureValidation_RequirementSatisfied(rules, progress, gate);
}

bool AdventureValidation_RequirementSatisfied(const struct AdventureRules *rules, const struct AdventureProgress *progress,
                                              const struct AdventureRequirement *requirement)
{
	return AdventureRequirement_FirstUnmet(rules, progress, requirement) == -1;
}

bool AdventureValidation_Playable(const struct AdventureRules *rules)
{
	struct AdventureValidation validation;
	AdventureValidation_Run(rules, NULL, &validation);
	return validation.firstError == ADV_DIAG_NONE && validation.finaleReachable && validation.everythingReachable;
}

bool AdventureValidation_LowerThresholds(struct AdventureRules *rules)
{
	struct AdventureValidation validation;
	for (bool lowered = true; lowered;)
	{
		lowered = false;
		AdventureValidation_Run(rules, NULL, &validation);
		for (int i = 0; i < validation.blockCount; i++)
		{
			const struct AdventureBlock *block = &validation.blocks[i];
			if (block->clause.counter == ADV_COUNTER_EVENT_WON)
			{
				continue;
			}
			struct AdventureRequirement *requirement = block->door >= 0 ? &rules->doors[block->door].requirement
			                                         : block->blockedByHub ? &rules->hubAccess[block->hub]
			                                         : AdventureRules_EditAccess(rules, block->event);
			requirement->clauses[block->clauseIndex].amount = (int16_t)block->obtainable;
			lowered = true;
		}
	}
	return validation.firstError == ADV_DIAG_NONE && validation.finaleReachable && validation.everythingReachable;
}
