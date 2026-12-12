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

static bool AdventureProgress_Won(const struct AdventureProgress *progress, int event)
{
	return progress->granted[event][0];
}

// Wins an event the player may enter. Returns true when it changed the state.
static const struct AdventureRequirement *AdventureValidation_HubAccess(const struct AdventureRules *rules, int hub)
{
	return hub >= 0 && hub < LOAD_ADV_HUB_COUNT ? &rules->hubAccess[hub] : NULL;
}

static bool AdventureValidation_TryWin(const struct AdventureRules *rules, struct AdventureProgress *sim, int event)
{
	const struct AdventureEvent *entry = &rules->events[event];
	if (entry->positionCount == 0 || AdventureProgress_Won(sim, event))
	{
		return false;
	}
	const struct AdventureRequirement *access = AdventureValidation_HubAccess(rules, entry->hub);
	bool hubOpen = access == NULL || AdventureRequirement_FirstUnmet(rules, sim, access) == -1;
	if (!hubOpen || AdventureRequirement_FirstUnmet(rules, sim, &rules->eventRequirement[event]) != -1)
	{
		return false;
	}
	return AdventureProgress_GrantThrough(sim, rules, event, entry->positionCount - 1, NULL) > 0;
}

static void AdventureValidation_Explain(const struct AdventureRules *rules, const struct AdventureProgress *sim, int event,
                                        struct AdventureValidation *result)
{
	const struct AdventureEvent *entry = &rules->events[event];
	struct AdventureBlock *block = &result->blocks[result->blockCount];
	int unmet = -1;
	block->event = event;
	block->blockedByHub = false;
	block->hub = entry->hub;
	const struct AdventureRequirement *access = AdventureValidation_HubAccess(rules, entry->hub);
	if (access != NULL)
	{
		unmet = AdventureRequirement_FirstUnmet(rules, sim, access);
		if (unmet != -1)
		{
			block->blockedByHub = true;
		}
	}
	const struct AdventureRequirement *source = block->blockedByHub ? access : &rules->eventRequirement[event];
	if (!block->blockedByHub)
	{
		unmet = AdventureRequirement_FirstUnmet(rules, sim, source);
	}
	if (unmet == -2)
	{
		result->firstError = ADV_DIAG_BAD_REFERENCE;
		return;
	}
	if (unmet < 0)
	{
		return;
	}
	block->clauseIndex = unmet;
	block->clause = source->clauses[unmet];
	block->obtainable = AdventureValidation_ClauseHave(sim, &block->clause);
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
			changed |= AdventureValidation_TryWin(rules, &sim, event);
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
		bool won = AdventureProgress_Won(&sim, event);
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
	       AdventureRequirement_FirstUnmet(rules, progress, &rules->eventRequirement[event]) == -1;
}

bool AdventureValidation_EventOpen(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event)
{
	if (event < 0 || event >= rules->eventCount)
	{
		return false;
	}
	const struct AdventureRequirement *access = AdventureValidation_HubAccess(rules, rules->events[event].hub);
	return (access == NULL || AdventureRequirement_FirstUnmet(rules, progress, access) == -1) &&
	       AdventureValidation_RequirementMet(rules, progress, event);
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
			struct AdventureRequirement *requirement = block->blockedByHub ? &rules->hubAccess[block->hub] : &rules->eventRequirement[block->event];
			struct AdventureClause *clause = &requirement->clauses[block->clauseIndex];
			if (clause->counter != ADV_COUNTER_EVENT_WON)
			{
				clause->amount = (int16_t)block->obtainable;
				lowered = true;
			}
		}
	}
	return validation.firstError == ADV_DIAG_NONE && validation.finaleReachable && validation.everythingReachable;
}
