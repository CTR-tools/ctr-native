#include "AdventureProgress.h"

static void AdventureRewardTotals_Add(struct AdventureRewardTotals *totals, const struct AdventureEvent *event, int reward)
{
	switch (reward)
	{
	case ADV_REWARD_KIND_TROPHY:
		totals->trophies++;
		if (event->hub >= 0 && event->hub < LOAD_ADV_HUB_COUNT)
		{
			totals->trophiesByHub[event->hub]++;
		}
		break;
	case ADV_REWARD_KIND_RELIC_SAPPHIRE: totals->sapphireRelics++; break;
	case ADV_REWARD_KIND_RELIC_GOLD: totals->goldRelics++; break;
	case ADV_REWARD_KIND_RELIC_PLATINUM: totals->platinumRelics++; break;
	case ADV_REWARD_KIND_KEY: totals->keys++; break;
	case ADV_REWARD_KIND_FINALE: totals->finales++; break;
	default:
	{
		const int color = AdventureRules_TokenColor(reward);
		if (color >= 0)
		{
			totals->tokensTotal++;
			totals->tokensByColor[color]++;
		}
		else if (AdventureRules_GemColor(reward) >= 0)
		{
			totals->gems++;
		}
	}
	}
}

int AdventureRewardTotals_TokensOfColor(const struct AdventureRewardTotals *totals, int color)
{
	return color >= 0 && color < ADV_RULES_TOKEN_COLOR_COUNT ? totals->tokensByColor[color] : 0;
}

int AdventureProgress_Percent(int completed, int total)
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

static bool AdventureProgress_ValidPosition(const struct AdventureRules *rules, int event, int position)
{
	return event >= 0 && event < rules->eventCount && position >= 0 &&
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
	AdventureRewardTotals_Add(&progress->totals, &rules->events[event], rules->events[event].positions[position]);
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

void AdventureProgress_GrantAll(struct AdventureProgress *progress, const struct AdventureRules *rules)
{
	for (int event = 0; event < rules->eventCount; event++)
	{
		AdventureProgress_GrantThrough(progress, rules, event, ADV_RULES_MAX_POSITIONS - 1, NULL);
	}
}

int AdventureProgress_PortalUnlockEvent(const struct AdventureProgress *progress, const struct AdventurePortal *portal)
{
	const int8_t *events = portal->events;
	const int trophy = events[ADV_EVENT_TROPHY_RACE];
	if (trophy >= 0 && !AdventureProgress_IsGranted(progress, trophy, 0))
	{
		return trophy;
	}
	static const int kinds[] = {ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE, ADV_EVENT_CRYSTAL_ARENA, ADV_EVENT_GEM_CUP};
	for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		if (events[kinds[i]] >= 0)
		{
			return events[kinds[i]];
		}
	}
	return trophy;
}

bool AdventureProgress_IsDoorOpen(const struct AdventureProgress *progress, int door)
{
	return door >= 0 && door < ADV_RULES_DOOR_COUNT && progress->doorOpened[door];
}

void AdventureProgress_OpenDoor(struct AdventureProgress *progress, int door)
{
	if (door >= 0 && door < ADV_RULES_DOOR_COUNT)
	{
		progress->doorOpened[door] = true;
	}
}
