#include "AdventureProgress.h"

#include <string.h>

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
	case ADV_REWARD_KIND_GEM_RED:
	case ADV_REWARD_KIND_GEM_GREEN:
	case ADV_REWARD_KIND_GEM_BLUE:
	case ADV_REWARD_KIND_GEM_YELLOW:
	case ADV_REWARD_KIND_GEM_PURPLE: totals->gems++; break;
	case ADV_REWARD_KIND_FINALE: totals->finales++; break;
	case ADV_REWARD_KIND_TOKEN_RED:
		totals->tokensTotal++;
		totals->redTokens++;
		break;
	case ADV_REWARD_KIND_TOKEN_GREEN:
		totals->tokensTotal++;
		totals->greenTokens++;
		break;
	case ADV_REWARD_KIND_TOKEN_BLUE:
		totals->tokensTotal++;
		totals->blueTokens++;
		break;
	case ADV_REWARD_KIND_TOKEN_YELLOW:
		totals->tokensTotal++;
		totals->yellowTokens++;
		break;
	case ADV_REWARD_KIND_TOKEN_PURPLE:
		totals->tokensTotal++;
		totals->purpleTokens++;
		break;
	default: break;
	}
}

int AdventureRewardTotals_TokensOfColor(const struct AdventureRewardTotals *totals, int color)
{
	switch (AdventureRules_TokenKind(color))
	{
	case ADV_REWARD_KIND_TOKEN_RED: return totals->redTokens;
	case ADV_REWARD_KIND_TOKEN_GREEN: return totals->greenTokens;
	case ADV_REWARD_KIND_TOKEN_BLUE: return totals->blueTokens;
	case ADV_REWARD_KIND_TOKEN_YELLOW: return totals->yellowTokens;
	case ADV_REWARD_KIND_TOKEN_PURPLE: return totals->purpleTokens;
	default: return 0;
	}
}

void AdventureTotals_CountGranted(const struct AdventureRules *rules,
                                 bool (*isGranted)(const struct AdventureEvent *event, int position, void *user), void *user,
                                 struct AdventureRewardTotals *totals)
{
	memset(totals, 0, sizeof(*totals));
	for (int i = 0; i < rules->eventCount; i++)
	{
		const struct AdventureEvent *event = &rules->events[i];
		for (int position = 0; position < event->positionCount; position++)
		{
			if (!isGranted(event, position, user))
			{
				continue;
			}
			AdventureRewardTotals_Add(totals, event, event->positions[position]);
		}
	}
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

int AdventureProgress_CompletedCount(const struct AdventureProgress *progress)
{
	return progress->completed;
}

const struct AdventureRewardTotals *AdventureProgress_Totals(const struct AdventureProgress *progress)
{
	return &progress->totals;
}

int AdventureProgress_PortalUnlockEvent(const struct AdventureProgress *progress, const struct AdventureRules *rules, int hub, int portal)
{
	// A portal offers its trophy race first, then the token and relic races that follow it.
	static const int padKinds[] = {ADV_EVENT_TROPHY_RACE, ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE, ADV_EVENT_CRYSTAL_ARENA, ADV_EVENT_GEM_CUP};
	int last = -1;
	for (size_t i = 0; i < sizeof(padKinds) / sizeof(padKinds[0]); i++)
	{
		int event = AdventureRules_FindEvent(rules, padKinds[i], hub, portal);
		if (event < 0)
		{
			continue;
		}
		if (!AdventureProgress_IsGranted(progress, event, 0))
		{
			return event;
		}
		last = event;
	}
	return last;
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
