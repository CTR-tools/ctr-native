#include "AdventureRules.h"

#include <string.h>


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
	event->pad = -1;
	event->level = (int16_t)level;
	rules->lookup[kind][hub][portal] = (int8_t)index;
	return event;
}

static void AdventureRules_BindPad(struct AdventureRules *rules, struct AdventureEvent *event, int pad)
{
	if (event != NULL)
	{
		event->pad = (int8_t)pad;
		rules->padLookup[event->kind][pad] = (int8_t)(event - rules->events);
	}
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
	if (relic == NULL)
	{
		return;
	}
	relic->positionCount = ADV_RULES_RELIC_GRADE_COUNT;
	relic->positions[ADV_RELIC_SAPPHIRE].kind = ADV_REWARD_KIND_RELIC;
	relic->positions[ADV_RELIC_SAPPHIRE].variant = ADV_RELIC_SAPPHIRE;
	for (int grade = ADV_RELIC_GOLD; grade < ADV_RULES_RELIC_GRADE_COUNT; grade++)
	{
		relic->positions[grade].kind = ADV_REWARD_KIND_NONE;
		relic->positions[grade].variant = (uint8_t)grade;
	}
}

static struct AdventureRequirement *AdventureRules_EventRequirement(struct AdventureRules *rules, int kind, int hub, int portal)
{
	int event = AdventureRules_FindEvent(rules, kind, hub, portal);
	return event >= 0 ? &rules->eventRequirement[event] : NULL;
}

// Retail requirements: portal locks, token/relic selection, doors and boss garages.
static void AdventureRules_InitRetailRequirements(struct AdventureRules *rules, const struct AdventureRetailSource *source)
{
	const int16_t *keys = source->keysNeededByHubID;
	// Doors: Beach to Gem Stone Valley, Lost Ruins and Beach to Glacier Park, Glacier Park to Citadel City.
	AdventureRules_AddClause(AdventureRules_HubAccess(rules, ADV_HUB_GEM_STONE_VALLEY), ADV_COUNTER_KEYS, 0, keys[ADV_HUB_N_SANITY_BEACH]);
	AdventureRules_AddClause(AdventureRules_HubAccess(rules, ADV_HUB_GLACIER_PARK), ADV_COUNTER_KEYS, 0, keys[ADV_HUB_THE_LOST_RUINS]);
	AdventureRules_AddClause(AdventureRules_HubAccess(rules, ADV_HUB_CITADEL_CITY), ADV_COUNTER_KEYS, 0, keys[ADV_HUB_GLACIER_PARK]);

	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		int keysNeeded = keys[hub];
		for (int portal = 0; portal < ADV_RULES_HUB_PORTAL_COUNT; portal++)
		{
			int trophy = AdventureRules_FindEvent(rules, ADV_EVENT_TROPHY_RACE, hub, portal);
			AdventureRules_AddClause(&rules->eventRequirement[trophy], ADV_COUNTER_TROPHIES, 0,
			                         source->trophiesToOpenByLevel[rules->events[trophy].level]);
			// The token and relic selection needs the trophy and the hub's keys.
			const int selectionKinds[] = {ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE};
			for (int i = 0; i < 2; i++)
			{
				struct AdventureRequirement *requirement = AdventureRules_EventRequirement(rules, selectionKinds[i], hub, portal);
				AdventureRules_AddClause(requirement, ADV_COUNTER_EVENT_WON, trophy, 1);
				AdventureRules_AddClause(requirement, ADV_COUNTER_KEYS, 0, keysNeeded);
			}
		}
		AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL), ADV_COUNTER_HUB_TROPHIES, hub,
		                         ADV_RULES_HUB_PORTAL_COUNT);
		AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_ARENA_PORTAL), ADV_COUNTER_KEYS, 0,
		                         source->trophiesToOpenByLevel[source->arenaLevels[hub]]);
	}

	// Slide Coliseum asks for relics and Turbo Track for every gem.
	AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE), ADV_COUNTER_RELICS, 0,
	                         source->trophiesToOpenByLevel[source->relicOnlyLevels[ADV_RULES_RELIC_ONLY_SLIDE]]);
	AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_TURBO), ADV_COUNTER_GEMS, 0,
	                         ADV_REWARD_GEM_COUNT);

	// The cups sit behind a door; each asks for four tokens of its color.
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		struct AdventureRequirement *requirement = AdventureRules_EventRequirement(rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, cup);
		AdventureRules_AddClause(requirement, ADV_COUNTER_KEYS, 0, keys[ADV_HUB_GEM_STONE_VALLEY]);
		AdventureRules_AddClause(requirement, ADV_COUNTER_TOKEN_COLOR, cup, ADV_RULES_CUP_TOKENS_NEEDED);
	}

	// Oxide opens with every key; the final challenge needs the first win and every relic.
	int oxide = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	AdventureRules_AddClause(&rules->eventRequirement[oxide], ADV_COUNTER_KEYS, 0, ADV_REWARD_BOSS_KEY_COUNT);
	struct AdventureRequirement *finale = AdventureRules_EventRequirement(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0);
	AdventureRules_AddClause(finale, ADV_COUNTER_EVENT_WON, oxide, 1);
	AdventureRules_AddClause(finale, ADV_COUNTER_RELICS, 0, ADV_OXIDE_FINAL_RELIC_COUNT);
}

void AdventureRules_InitRetail(struct AdventureRules *rules, const struct AdventureRetailSource *source)
{
	memset(rules, 0, sizeof(*rules));
	memset(rules->lookup, -1, sizeof(rules->lookup));
	memset(rules->padLookup, -1, sizeof(rules->padLookup));

	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		int hub = ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT;
		int portal = slot % ADV_RULES_HUB_PORTAL_COUNT;
		int level = source->hubTrackIDs[slot];

		struct AdventureEvent *trophy = AdventureRules_Add(rules, ADV_EVENT_TROPHY_RACE, hub, portal, level);
		struct AdventureEvent *token = AdventureRules_Add(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal, level);
		struct AdventureEvent *relic = AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, hub, portal, level);
		AdventureRules_SetSingle(trophy, ADV_REWARD_KIND_TROPHY, 0);
		AdventureRules_SetSingle(token, ADV_REWARD_KIND_TOKEN, source->tokenColorByLevel[level]);
		AdventureRules_InitRetailRelic(relic);
		// Retail numbers each pad after the track it plays.
		AdventureRules_BindPad(rules, trophy, level);
		AdventureRules_BindPad(rules, token, level);
		AdventureRules_BindPad(rules, relic, level);
	}

	// Relic-only portals sit outside the four hubs; the portal index continues after them.
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		struct AdventureEvent *relic = AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, i, source->relicOnlyLevels[i]);
		AdventureRules_InitRetailRelic(relic);
		AdventureRules_BindPad(rules, relic, source->relicOnlyLevels[i]);
	}

	// Each hub's boss grants its key; the arena grants the purple (fifth color) token.
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL, -1), ADV_REWARD_KIND_KEY, hub);
		struct AdventureEvent *arena = AdventureRules_Add(rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_ARENA_PORTAL, source->arenaLevels[hub]);
		AdventureRules_SetSingle(arena, ADV_REWARD_KIND_TOKEN, ADV_RULES_TOKEN_COLOR_COUNT - 1);
		AdventureRules_BindPad(rules, arena, source->arenaLevels[hub]);
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		struct AdventureEvent *gemCup = AdventureRules_Add(rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, cup, -1);
		AdventureRules_SetSingle(gemCup, ADV_REWARD_KIND_GEM, cup);
		AdventureRules_BindPad(rules, gemCup, ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + cup);
	}
	// Oxide's first race sits at Gem Stone Valley; the final challenge follows it.
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL, -1), ADV_REWARD_KIND_FINALE, 0);
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0, -1), ADV_REWARD_KIND_FINALE, 1);
	AdventureRules_InitRetailRequirements(rules, source);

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

int AdventureRules_FindEvent(const struct AdventureRules *rules, int kind, int hub, int portal)
{
	if (kind < 0 || kind >= ADV_EVENT_KIND_COUNT || hub < 0 || hub >= ADV_RULES_HUB_LOOKUP_COUNT || portal < 0 ||
	    portal >= ADV_RULES_PORTAL_LOOKUP_COUNT)
	{
		return -1;
	}
	return rules->lookup[kind][hub][portal];
}

bool AdventureRules_UnlockClause(const struct AdventureRequirement *requirement, struct AdventureClause *unlock)
{
	for (int i = requirement->clauseCount - 1; i >= 0; i--)
	{
		if (requirement->clauses[i].counter != ADV_COUNTER_EVENT_WON)
		{
			*unlock = requirement->clauses[i];
			return true;
		}
	}
	return false;
}

int AdventureRules_FindEventByPad(const struct AdventureRules *rules, int kind, int pad)
{
	if (kind < 0 || kind >= ADV_EVENT_KIND_COUNT || pad < 0 || pad >= ADV_RULES_PAD_COUNT)
	{
		return -1;
	}
	return rules->padLookup[kind][pad];
}

struct AdventureRequirement *AdventureRules_HubAccess(struct AdventureRules *rules, int hub)
{
	return hub >= 0 && hub < LOAD_ADV_HUB_COUNT ? &rules->hubAccess[hub] : NULL;
}

bool AdventureRules_AddClause(struct AdventureRequirement *requirement, int counter, int arg, int amount)
{
	if (requirement == NULL)
	{
		return false;
	}
	if (requirement->clauseCount >= ADV_RULES_MAX_CLAUSES)
	{
		return false;
	}
	struct AdventureClause *clause = &requirement->clauses[requirement->clauseCount++];
	clause->counter = (uint8_t)counter;
	clause->arg = (int8_t)arg;
	clause->amount = (int16_t)amount;
	return true;
}
