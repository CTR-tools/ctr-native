// The words of the Customize screen. They know nothing of the screen: whatever depends on an
// adventure takes its rules.

#include <common.h>
#include <game/adventure-rules/AdventureBosses.h>
#include <level_info.h>

enum
{
	CUSTOMIZE_TEXT_SIZE = 160,
	CUSTOMIZE_NUMBER_SIZE = 16,
};

static const int s_customizeGrades[ADV_RULES_RELIC_GRADE_COUNT] = {LNG_SAPPHIRE, LNG_GOLD, LNG_PLATINUM};

static const char *Customize_HubName(int hub)
{
	return LANG_GetString(data.metaDataLEV[GEM_STONE_VALLEY + hub].name_LNG);
}

static const char *Customize_WeaponsName(int boss)
{
	return LANG_GetString(data.MetaDataCharacters[AdventureRules_BossCharacter(boss)].name_LNG_long);
}

static const char *Customize_LevelName(int level, char *buffer, size_t capacity)
{
	const int cup = AdventureRules_CupOfLevel(level);
	if (cup >= 0)
	{
		return LANG_GetString(LNG_RED_GEM_CUP + cup);
	}
	return level < 0 ? LANG_GetString(LNG_EXPANDED_NONE) : LevelInfo_DisplayTitle(level, sdata->lngStrings, buffer, capacity);
}

// A garage goes by who waits there.
static const char *Customize_PortalName(const struct AdventureRules *rules, int hub, int portal, char *buffer, size_t capacity)
{
	return portal == ADV_RULES_OXIDE_PORTAL ? AdventureBosses_Name(&rules->bosses[hub])
	                                       : Customize_LevelName(rules->portals[hub][portal].level, buffer, capacity);
}

// What a reward is called: one as a prize, several as something to collect.
struct CustomizeItemNames
{
	int trophy;
	int key;
	int relic;
	int token;
	int gem;
};

static const struct CustomizeItemNames s_customizeOne = {
	.trophy = LNG_EXPANDED_ADVENTURE_REWARD_TROPHY,
	.key = LNG_EXPANDED_ADVENTURE_REWARD_KEY,
	.relic = LNG_EXPANDED_ADVENTURE_REWARD_RELIC,
	.token = LNG_EXPANDED_ADVENTURE_REWARD_TOKEN,
	.gem = LNG_EXPANDED_ADVENTURE_REWARD_GEM,
};
static const struct CustomizeItemNames s_customizeMany = {
	.trophy = LNG_EXPANDED_ADVENTURE_TROPHIES,
	.key = LNG_EXPANDED_ADVENTURE_KEYS,
	.relic = LNG_RELICS,
	.token = LNG_CTR_TOKENS,
	.gem = LNG_GEMS,
};

static void Customize_RewardName(const struct CustomizeItemNames *names, int reward, char *text, size_t capacity)
{
	static const int colors[ADV_RULES_TOKEN_COLOR_COUNT] = {
		LNG_EXPANDED_CHARACTERS_COLOR_RED, LNG_EXPANDED_CHARACTERS_COLOR_GREEN, LNG_EXPANDED_CHARACTERS_COLOR_BLUE,
		LNG_EXPANDED_ADVENTURE_YELLOW, LNG_EXPANDED_ADVENTURE_PURPLE,
	};
	const int token = AdventureRules_TokenColor(reward);
	const int gem = AdventureRules_GemColor(reward);
	if (token >= 0 || gem >= 0)
	{
		snprintf(text, capacity, "%s: %s", LANG_GetString(token >= 0 ? names->token : names->gem), LANG_GetString(colors[token >= 0 ? token : gem]));
	}
	else if (reward >= ADV_REWARD_KIND_RELIC_SAPPHIRE && reward <= ADV_REWARD_KIND_RELIC_PLATINUM)
	{
		snprintf(text, capacity, "%s: %s", LANG_GetString(names->relic), LANG_GetString(s_customizeGrades[reward - ADV_REWARD_KIND_RELIC_SAPPHIRE]));
	}
	else
	{
		snprintf(text, capacity, "%s", LANG_GetString(reward == ADV_REWARD_KIND_KEY ? names->key : names->trophy));
	}
}

// What a clause counts, without the amount.
static void Customize_CounterName(const struct AdventureRules *rules, int counter, int arg, char *text, size_t capacity)
{
	char title[CUSTOMIZE_TEXT_SIZE];
	switch (counter)
	{
	case ADV_COUNTER_TROPHIES: Customize_RewardName(&s_customizeMany, ADV_REWARD_KIND_TROPHY, text, capacity); break;
	case ADV_COUNTER_HUB_TROPHIES: snprintf(text, capacity, "%s: %s", LANG_GetString(LNG_EXPANDED_ADVENTURE_TROPHIES), Customize_HubName(arg)); break;
	case ADV_COUNTER_RELICS: Customize_RewardName(&s_customizeMany, ADV_REWARD_KIND_RELIC_SAPPHIRE, text, capacity); break;
	case ADV_COUNTER_GOLD_RELICS: Customize_RewardName(&s_customizeMany, ADV_REWARD_KIND_RELIC_GOLD, text, capacity); break;
	case ADV_COUNTER_PLATINUM_RELICS: Customize_RewardName(&s_customizeMany, ADV_REWARD_KIND_RELIC_PLATINUM, text, capacity); break;
	case ADV_COUNTER_KEYS: Customize_RewardName(&s_customizeMany, ADV_REWARD_KIND_KEY, text, capacity); break;
	case ADV_COUNTER_GEMS: snprintf(text, capacity, "%s", LANG_GetString(LNG_GEMS)); break;
	case ADV_COUNTER_TOKENS: snprintf(text, capacity, "%s", LANG_GetString(LNG_CTR_TOKENS)); break;
	case ADV_COUNTER_TOKEN_COLOR: Customize_RewardName(&s_customizeMany, AdventureRules_TokenKind(arg), text, capacity); break;
	case ADV_COUNTER_EVENT_WON:
	{
		const struct AdventureEvent *event = &rules->events[arg];
		snprintf(text, capacity, "%s", Customize_PortalName(rules, event->hub, event->portal, title, sizeof(title)));
		break;
	}
	}
}

static void Customize_ClauseText(const struct AdventureRules *rules, const struct AdventureClause *clause, char *text, size_t capacity)
{
	char name[CUSTOMIZE_TEXT_SIZE] = "";
	Customize_CounterName(rules, clause->counter, clause->arg, name, sizeof(name) - CUSTOMIZE_NUMBER_SIZE);
	snprintf(text, capacity, "%s %d", name, clause->amount);
}

static void Customize_DoorName(const struct AdventureRules *rules, int door, char *text, size_t capacity)
{
	static const int targets[ADV_RULES_DOOR_COUNT] = {
		[ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY] = ADV_HUB_GEM_STONE_VALLEY,
		[ADV_DOOR_BEACH_TO_GLACIER_PARK] = ADV_HUB_GLACIER_PARK,
		[ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK] = ADV_HUB_GLACIER_PARK,
		[ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY] = ADV_HUB_CITADEL_CITY,
	};
	snprintf(text, capacity, "%s - %s", Customize_HubName(rules->doors[door].hub),
	         door == ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS ? LANG_GetString(LNG_GEM_CUPS_HINT_TITLE) : Customize_HubName(targets[door]));
}

static const char *Customize_EventName(int kind, int level)
{
	switch (kind)
	{
	case ADV_EVENT_TROPHY_RACE: return LANG_GetString(LNG_TROPHY_RACE);
	case ADV_EVENT_CTR_CHALLENGE: return LANG_GetString(LNG_CTR_CHALLENGE_TITLE);
	case ADV_EVENT_RELIC_RACE: return LANG_GetString(LNG_RELIC_RACE);
	case ADV_EVENT_CRYSTAL_ARENA: return LANG_GetString(LNG_EXPANDED_CRYSTAL_CHALLENGE);
	default: return Customize_LevelName(level, NULL, 0);
	}
}

// The first thing a requirement asks for, with dots for the rest.
static void Customize_RequirementText(const struct AdventureRules *rules, const struct AdventureRequirement *requirement, char *text, size_t capacity)
{
	int asked = 0;
	snprintf(text, capacity, "%s", LANG_GetString(LNG_EXPANDED_NONE));
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		if (requirement->clauses[i].amount <= 0)
		{
			continue;
		}
		if (asked == 0)
		{
			Customize_ClauseText(rules, &requirement->clauses[i], text, capacity);
		}
		asked++;
	}
	if (asked > 1)
	{
		const size_t length = strlen(text);
		snprintf(text + length, capacity - length, "...");
	}
}
