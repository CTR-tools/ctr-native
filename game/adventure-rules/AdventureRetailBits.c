#include "AdventureRetailBits.h"

#include <string.h>

static const int RELIC_GRADE_FIRST_BIT[ADV_RULES_RELIC_GRADE_COUNT] = {
    [ADV_RELIC_SAPPHIRE] = ADV_REWARD_FIRST_SAPPHIRE_RELIC,
    [ADV_RELIC_GOLD] = ADV_REWARD_FIRST_GOLD_RELIC,
    [ADV_RELIC_PLATINUM] = ADV_REWARD_FIRST_PLATINUM_RELIC,
};

int AdventureRetailBits_Bit(const struct AdventureRules *rules, int index, int position)
{
	const struct AdventureEvent *event = &rules->events[index];
	if (position < 0 || position >= event->positionCount)
	{
		return -1;
	}
	int level = rules->portals[event->hub][event->portal].level;
	switch (event->kind)
	{
	case ADV_EVENT_TROPHY_RACE: return ADV_REWARD_FIRST_TROPHY + level;
	case ADV_EVENT_CTR_CHALLENGE: return ADV_REWARD_FIRST_CTR_TOKEN + level;
	case ADV_EVENT_RELIC_RACE: return RELIC_GRADE_FIRST_BIT[position] + level;
	case ADV_EVENT_BOSS: return event->hub == ADV_HUB_GEM_STONE_VALLEY ? ADV_REWARD_BEAT_OXIDE_FIRST_BOSS
	                                                           : ADV_REWARD_BOSS_KEY_HUB_ID_BASE + event->hub;
	case ADV_EVENT_CRYSTAL_ARENA: return ADV_REWARD_PURPLE_TOKEN_HUB_ID_BASE + event->hub;
	case ADV_EVENT_GEM_CUP: return ADV_REWARD_FIRST_GEM + event->portal;
	case ADV_EVENT_FINAL_BOSS: return ADV_REWARD_BEAT_OXIDE_SECOND_BOSS;
	default: return -1;
	}
}

void AdventureRetailBits_ReadProgress(const u32 *rewards, const struct AdventureRules *rules, struct AdventureProgress *progress)
{
	memset(progress, 0, sizeof(*progress));
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < rules->events[event].positionCount; position++)
		{
			int bit = AdventureRetailBits_Bit(rules, event, position);
			if (bit >= 0 && CHECK_ADV_BIT(rewards, bit))
			{
				AdventureProgress_Grant(progress, rules, event, position);
			}
		}
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		if (CHECK_ADV_BIT(rewards, ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY + door))
		{
			AdventureProgress_OpenDoor(progress, door);
		}
	}
}

void AdventureRetailBits_Grant(u32 *rewards, const struct AdventureRules *rules, int index, int position)
{
	int bit = AdventureRetailBits_Bit(rules, index, position);
	if (bit < 0)
	{
		return;
	}
	if (bit == ADV_REWARD_BEAT_OXIDE_FIRST_BOSS)
	{
		rewards[ADV_PROGRESS_WORD_STORY] |= ADV_REWARD_OXIDE_FIRST_WIN_FLAGS;
	}
	else if (bit == ADV_REWARD_BEAT_OXIDE_SECOND_BOSS)
	{
		rewards[ADV_PROGRESS_WORD_STORY] |= ADV_REWARD_OXIDE_SECOND_WIN_FLAGS;
	}
	else
	{
		UNLOCK_ADV_BIT(rewards, bit);
	}
}

void AdventureRetailBits_OpenDoor(u32 *rewards, int door)
{
	if (door == ADV_DOOR_BEACH_TO_GLACIER_PARK || door == ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK)
	{
		rewards[ADV_PROGRESS_WORD_STORY] |= ADV_REWARD_DOORS_TO_GLACIER_PARK_MASK;
	}
	else if (door >= 0 && door < ADV_RULES_DOOR_COUNT)
	{
		rewards[ADV_PROGRESS_WORD_STORY] |= MEMCARD_BIT_MASK(ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY + door);
	}
}

enum
{
	RETAIL_PERCENT_PER_RELIC_OR_TROPHY = 2,
	RETAIL_PERCENT_OXIDE_FIRST_WIN = 2,
	RETAIL_PERCENT_OXIDE_SECOND_WIN = 3,
	RETAIL_PERCENT_ALL_GOLD_BONUS = 1,
};

static int AdventureRetailBits_Count(const u32 *rewards, int firstBit, int count)
{
	int owned = 0;
	for (int i = 0; i < count; i++)
	{
		owned += CHECK_ADV_BIT(rewards, firstBit + i) != 0;
	}
	return owned;
}

int AdventureRetailBits_Percent(const u32 *rewards)
{
	int percent = RETAIL_PERCENT_PER_RELIC_OR_TROPHY * (AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC, ADV_REWARD_RELIC_TRACK_COUNT) +
	                                                    AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_TROPHY, ADV_REWARD_RACE_TRACK_COUNT));
	percent += AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_BOSS_KEY, ADV_REWARD_HUB_COUNT);
	percent += AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_CTR_TOKEN, ADV_REWARD_RACE_TRACK_COUNT);
	percent += AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_PURPLE_TOKEN, ADV_REWARD_HUB_COUNT);
	percent += AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_GEM, ADV_REWARD_GEM_COUNT);
	if (CHECK_ADV_BIT(rewards, ADV_REWARD_BEAT_OXIDE_SECOND))
	{
		percent += RETAIL_PERCENT_OXIDE_SECOND_WIN;
	}
	else if (CHECK_ADV_BIT(rewards, ADV_REWARD_BEAT_OXIDE_FIRST))
	{
		percent += RETAIL_PERCENT_OXIDE_FIRST_WIN;
	}
	if (AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_GOLD_RELIC, ADV_REWARD_RELIC_TRACK_COUNT) == ADV_REWARD_RELIC_TRACK_COUNT)
	{
		percent += RETAIL_PERCENT_ALL_GOLD_BONUS;
	}
	return percent;
}

void AdventureRetailBits_Summary(const u32 *rewards, struct AdventureSummary *summary)
{
	summary->trophies = AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_TROPHY, ADV_REWARD_RACE_TRACK_COUNT);
	summary->keys = AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_BOSS_KEY, ADV_REWARD_HUB_COUNT);
	summary->relics = AdventureRetailBits_Count(rewards, ADV_REWARD_FIRST_SAPPHIRE_RELIC, ADV_REWARD_RELIC_TRACK_COUNT);
	summary->percent = AdventureRetailBits_Percent(rewards);
}
