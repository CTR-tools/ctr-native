#include "AdventureRules.h"

#include <string.h>

enum
{
	RETAIL_GEMSTONE_HUB = -1,
	FINAL_BOSS_HUB = ADV_REWARD_HUB_COUNT,
};

static struct AdventureEvent *AdventureRules_Add(struct AdventureRules *rules, int kind, int hub, int portal, int level)
{
	if (rules->eventCount >= ADV_RULES_MAX_EVENTS)
	{
		return NULL;
	}
	int index = rules->eventCount++;
	struct AdventureEvent *event = &rules->events[index];
	memset(event, 0, sizeof(*event));
	event->kind = (uint8_t)kind;
	event->enabled = true;
	event->hub = (int8_t)hub;
	event->portal = (int8_t)portal;
	event->level = (int16_t)level;
	rules->lookup[kind][hub + 1][portal] = (int8_t)index;
	return event;
}

static void AdventureRules_SetSingle(struct AdventureEvent *event, int rewardKind, int variant)
{
	if (event == NULL)
	{
		return;
	}
	event->positionCount = 1;
	event->positions[0].kind = (uint8_t)rewardKind;
	event->positions[0].variant = (uint8_t)variant;
}

// Retail counts a relic once, at the sapphire grade; gold and platinum only
// upgrade it, so those positions are conditions that grant nothing.
static void AdventureRules_InitRetailRelic(struct AdventureEvent *relic)
{
	relic->positionCount = ADV_RULES_RELIC_GRADE_COUNT;
	relic->positions[ADV_RELIC_SAPPHIRE].kind = ADV_REWARD_KIND_RELIC;
	relic->positions[ADV_RELIC_SAPPHIRE].variant = ADV_RELIC_SAPPHIRE;
	for (int grade = ADV_RELIC_GOLD; grade < ADV_RULES_RELIC_GRADE_COUNT; grade++)
	{
		relic->positions[grade].kind = ADV_REWARD_KIND_NONE;
		relic->positions[grade].variant = (uint8_t)grade;
	}
}

void AdventureRules_InitRetail(struct AdventureRules *rules, const struct AdventureRetailSource *source)
{
	memset(rules, 0, sizeof(*rules));
	memset(rules->lookup, -1, sizeof(rules->lookup));

	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		int hub = slot / ADV_RULES_HUB_PORTAL_COUNT;
		int portal = slot % ADV_RULES_HUB_PORTAL_COUNT;
		int level = source->hubTrackIDs[slot];

		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_TROPHY_RACE, hub, portal, level), ADV_REWARD_KIND_TROPHY, 0);
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal, level), ADV_REWARD_KIND_TOKEN,
		                         source->tokenColorByLevel[level]);

		struct AdventureEvent *relic = AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, hub, portal, level);
		if (relic != NULL)
		{
			AdventureRules_InitRetailRelic(relic);
		}
	}

	// Relic-only portals sit outside the four hubs; the portal index continues after them.
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		struct AdventureEvent *relic = AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, RETAIL_GEMSTONE_HUB, i, source->relicOnlyLevels[i]);
		if (relic != NULL)
		{
			AdventureRules_InitRetailRelic(relic);
		}
	}

	// Each hub's boss grants its key; the arena grants the purple (fifth color) token.
	for (int hub = 0; hub < ADV_REWARD_HUB_COUNT; hub++)
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, hub, ADV_RULES_HUB_PORTAL_COUNT, -1), ADV_REWARD_KIND_KEY, hub);
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_HUB_PORTAL_COUNT + 1, -1),
		                         ADV_REWARD_KIND_TOKEN, ADV_RULES_TOKEN_COLOR_COUNT - 1);
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_GEM_CUP, RETAIL_GEMSTONE_HUB, cup, -1), ADV_REWARD_KIND_GEM, cup);
	}
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_FINAL_BOSS, FINAL_BOSS_HUB, 0, -1), ADV_REWARD_KIND_FINALE, 0);

	for (int i = 0; i < rules->eventCount; i++)
	{
		rules->positionTotal += rules->events[i].positionCount;
	}
}

void AdventureRules_SetEventEnabled(struct AdventureRules *rules, int event, bool enabled)
{
	if (event < 0 || event >= rules->eventCount || rules->events[event].enabled == enabled)
	{
		return;
	}
	rules->events[event].enabled = enabled;
	rules->positionTotal += enabled ? rules->events[event].positionCount : -rules->events[event].positionCount;
}

int AdventureRules_PositionTotal(const struct AdventureRules *rules)
{
	return rules->positionTotal;
}

static void AdventureRewardTotals_Add(struct AdventureRewardTotals *totals, const struct AdventureReward *reward)
{
	switch (reward->kind)
	{
	case ADV_REWARD_KIND_TROPHY: totals->trophies++; break;
	case ADV_REWARD_KIND_RELIC: totals->relics++; break;
	case ADV_REWARD_KIND_KEY: totals->keys++; break;
	case ADV_REWARD_KIND_GEM: totals->gems++; break;
	case ADV_REWARD_KIND_FINALE: totals->finales++; break;
	case ADV_REWARD_KIND_TOKEN:
		totals->tokensTotal++;
		if (reward->variant < ADV_RULES_TOKEN_COLOR_COUNT)
		{
			totals->tokensByColor[reward->variant]++;
		}
		break;
	default: break;
	}
}

void AdventureRules_CountRewards(const struct AdventureRules *rules,
                                 bool (*isGranted)(const struct AdventureEvent *event, int position, void *user), void *user,
                                 struct AdventureRewardTotals *totals)
{
	memset(totals, 0, sizeof(*totals));
	for (int i = 0; i < rules->eventCount; i++)
	{
		const struct AdventureEvent *event = &rules->events[i];
		for (int position = 0; event->enabled && position < event->positionCount; position++)
		{
			if (!isGranted(event, position, user))
			{
				continue;
			}
			AdventureRewardTotals_Add(totals, &event->positions[position]);
		}
	}
}

int AdventureRules_Percent(int completed, int total)
{
	if (total <= 0 || completed < 0)
	{
		return 0;
	}
	if (completed > total)
	{
		completed = total;
	}
	return (int)((int64_t)ADV_RULES_FULL_PERCENT * completed / total);
}

int AdventureRules_FindEvent(const struct AdventureRules *rules, int kind, int hub, int portal)
{
	if (kind < 0 || kind >= ADV_EVENT_KIND_COUNT || hub < -1 || hub >= ADV_RULES_HUB_LOOKUP_COUNT - 1 || portal < 0 ||
	    portal >= ADV_RULES_PORTAL_LOOKUP_COUNT)
	{
		return -1;
	}
	return rules->lookup[kind][hub + 1][portal];
}

static bool AdventureProgress_ValidPosition(const struct AdventureRules *rules, int event, int position)
{
	return event >= 0 && event < rules->eventCount && rules->events[event].enabled && position >= 0 &&
	       position < rules->events[event].positionCount;
}

bool AdventureProgress_IsGranted(const struct AdventureProgress *progress, int event, int position)
{
	return event >= 0 && event < ADV_RULES_MAX_EVENTS && position >= 0 && position < ADV_RULES_MAX_POSITIONS &&
	       progress->granted[event][position];
}

bool AdventureProgress_Grant(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int position)
{
	if (!AdventureProgress_ValidPosition(rules, event, position) || progress->granted[event][position])
	{
		return false;
	}
	progress->granted[event][position] = true;
	progress->completed++;
	AdventureRewardTotals_Add(&progress->totals, &rules->events[event].positions[position]);
	return true;
}

int AdventureProgress_GrantThrough(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int lastPosition,
                                   int newlyGranted[ADV_RULES_MAX_POSITIONS])
{
	int count = 0;
	for (int position = 0; position <= lastPosition && position < ADV_RULES_MAX_POSITIONS; position++)
	{
		if (AdventureProgress_Grant(progress, rules, event, position))
		{
			if (newlyGranted != NULL)
			{
				newlyGranted[count] = position;
			}
			count++;
		}
	}
	return count;
}

int AdventureProgress_CompletedCount(const struct AdventureProgress *progress)
{
	return progress->completed;
}

const struct AdventureRewardTotals *AdventureProgress_Totals(const struct AdventureProgress *progress)
{
	return &progress->totals;
}
