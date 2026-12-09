#include "AdventureRetailBits.h"

#include <string.h>

static const int RELIC_GRADE_FIRST_BIT[ADV_RULES_RELIC_GRADE_COUNT] = {
    [ADV_RELIC_SAPPHIRE] = ADV_REWARD_FIRST_SAPPHIRE_RELIC,
    [ADV_RELIC_GOLD] = ADV_REWARD_FIRST_GOLD_RELIC,
    [ADV_RELIC_PLATINUM] = ADV_REWARD_FIRST_PLATINUM_RELIC,
};

int AdventureRetailBits_Bit(const struct AdventureEvent *event, int position)
{
	if (position < 0 || position >= event->positionCount)
	{
		return -1;
	}
	switch (event->kind)
	{
	case ADV_EVENT_TROPHY_RACE: return ADV_REWARD_FIRST_TROPHY + event->level;
	case ADV_EVENT_CTR_CHALLENGE: return ADV_REWARD_FIRST_CTR_TOKEN + event->level;
	case ADV_EVENT_RELIC_RACE: return RELIC_GRADE_FIRST_BIT[position] + event->level;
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
			int bit = AdventureRetailBits_Bit(&rules->events[event], position);
			if (bit >= 0 && CHECK_ADV_BIT(rewards, bit))
			{
				AdventureProgress_Grant(progress, rules, event, position);
			}
		}
	}
}
