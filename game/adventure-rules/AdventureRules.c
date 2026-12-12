#include "AdventureRules.h"

#include <ovr_232.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <string.h>


static void AdventureRules_PlaceDoors(struct AdventureRules *rules);

void AdventureRules_Clear(struct AdventureRules *rules)
{
	memset(rules, 0, sizeof(*rules));
	memset(rules->lookup, -1, sizeof(rules->lookup));
	AdventureRules_PlaceDoors(rules);
}

void AdventureRules_RecountPositions(struct AdventureRules *rules)
{
	rules->positionTotal = 0;
	for (int i = 0; i < rules->eventCount; i++)
	{
		rules->positionTotal += rules->events[i].positionCount;
	}
}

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
	event->hub = (int8_t)hub;
	event->portal = (int8_t)portal;
	event->level = (int16_t)level;
	rules->lookup[kind][hub][portal] = (int8_t)index;
	return event;
}

static void AdventureRules_SetSingle(struct AdventureEvent *event, int rewardKind)
{
	if (event == NULL)
	{
		return;
	}
	event->positionCount = 1;
	event->positions[0] = (uint8_t)rewardKind;
}

// Retail counts a relic once, at the sapphire grade; the gold and platinum ones only upgrade it.
static void AdventureRules_InitRetailRelic(struct AdventureEvent *relic)
{
	if (relic == NULL)
	{
		return;
	}
	relic->positionCount = ADV_RULES_RELIC_GRADE_COUNT;
	relic->positions[ADV_RELIC_SAPPHIRE] = ADV_REWARD_KIND_RELIC_SAPPHIRE;
	relic->positions[ADV_RELIC_GOLD] = ADV_REWARD_KIND_RELIC_GOLD;
	relic->positions[ADV_RELIC_PLATINUM] = ADV_REWARD_KIND_RELIC_PLATINUM;
}

static int AdventureRules_OtherChallenge(const struct AdventureRules *rules, int event)
{
	const struct AdventureEvent *entry = &rules->events[event];
	if (entry->kind != ADV_EVENT_CTR_CHALLENGE && entry->kind != ADV_EVENT_RELIC_RACE)
	{
		return -1;
	}
	int other = entry->kind == ADV_EVENT_CTR_CHALLENGE ? ADV_EVENT_RELIC_RACE : ADV_EVENT_CTR_CHALLENGE;
	return AdventureRules_FindEvent(rules, other, entry->hub, entry->portal);
}

// The first event of an activation supplies its storage, regardless of file order.
int AdventureRules_Activation(const struct AdventureRules *rules, int event)
{
	int other = AdventureRules_OtherChallenge(rules, event);
	return other >= 0 && other < event ? other : event;
}

void AdventureRules_OfferChallenges(struct AdventureRules *rules, int trophy, int color, int keys)
{
	const struct AdventureEvent *entry = &rules->events[trophy];
	const int hub = entry->hub, portal = entry->portal, level = entry->level;
	int first = rules->eventCount;
	bool token = AdventureRules_FindEvent(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal) >= 0;
	bool relic = AdventureRules_FindEvent(rules, ADV_EVENT_RELIC_RACE, hub, portal) >= 0;
	if (!token && AdventureRules_Hosts(ADV_EVENT_CTR_CHALLENGE, level))
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal, level), AdventureRules_TokenKind(color));
	}
	if (!relic && AdventureRules_Hosts(ADV_EVENT_RELIC_RACE, level))
	{
		AdventureRules_InitRetailRelic(AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, hub, portal, level));
	}
	if (!token && !relic && first < rules->eventCount)
	{
		AdventureRules_AddClause(&rules->eventRequirement[first], ADV_COUNTER_KEYS, 0, keys);
	}
}

static struct AdventureRequirement *AdventureRules_EventRequirement(struct AdventureRules *rules, int kind, int hub, int portal)
{
	int event = AdventureRules_FindEvent(rules, kind, hub, portal);
	return event >= 0 ? &rules->eventRequirement[AdventureRules_Activation(rules, event)] : NULL;
}

// Retail requirements: portal locks, token/relic selection, doors and boss garages.
// Where each door stands is a fact of the hub geometry, not a rule.
static void AdventureRules_PlaceDoors(struct AdventureRules *rules)
{
	static const struct
	{
		int hub;
		int id;
	} places[ADV_RULES_DOOR_COUNT] = {
	    [ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY] = {ADV_HUB_N_SANITY_BEACH, AH_DOOR_BEACH_TO_GEMSTONE_VALLEY},
	    [ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS] = {ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_ANY_DOOR_ID},
	    [ADV_DOOR_BEACH_TO_GLACIER_PARK] = {ADV_HUB_N_SANITY_BEACH, AH_DOOR_BEACH_TO_GLACIER_PARK},
	    [ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK] = {ADV_HUB_THE_LOST_RUINS, ADV_RULES_ANY_DOOR_ID},
	    [ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY] = {ADV_HUB_GLACIER_PARK, ADV_RULES_ANY_DOOR_ID},
	};
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		rules->doors[door].hub = (int8_t)places[door].hub;
		rules->doors[door].id = (int16_t)places[door].id;
	}
}

static void AdventureRules_SetDoor(struct AdventureRules *rules, int door, int keysNeeded)
{
	AdventureRules_AddClause(&rules->doors[door].requirement, ADV_COUNTER_KEYS, 0, keysNeeded);
}

static void AdventureRules_InitRetailDoors(struct AdventureRules *rules, const int16_t *keys)
{
	AdventureRules_SetDoor(rules, ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY, keys[ADV_HUB_N_SANITY_BEACH]);
	AdventureRules_SetDoor(rules, ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS, keys[ADV_HUB_GEM_STONE_VALLEY]);
	AdventureRules_SetDoor(rules, ADV_DOOR_BEACH_TO_GLACIER_PARK, ADV_RULES_BEACH_GLACIER_DOOR_KEYS);
	AdventureRules_SetDoor(rules, ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK, keys[ADV_HUB_THE_LOST_RUINS]);
	AdventureRules_SetDoor(rules, ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY, keys[ADV_HUB_GLACIER_PARK]);
}

static void AdventureRules_InitRetailRequirements(struct AdventureRules *rules, const struct AdventureRetailSource *source)
{
	const int16_t *keys = source->keysNeededByHubID;
	AdventureRules_InitRetailDoors(rules, keys);

	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL), ADV_COUNTER_HUB_TROPHIES, hub,
		                         ADV_RULES_HUB_PORTAL_COUNT);
		AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_ARENA_PORTAL), ADV_COUNTER_KEYS, 0,
		                         source->trophiesToOpenByLevel[source->arenaLevels[hub]]);
	}

	// Slide Coliseum asks for relics and Turbo Track for every gem.
	AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE), ADV_COUNTER_RELICS, 0,
	                         source->trophiesToOpenByLevel[source->relicOnlyLevels[0]]);
	AdventureRules_AddClause(AdventureRules_EventRequirement(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_TURBO), ADV_COUNTER_GEMS, 0,
	                         ADV_REWARD_GEM_COUNT);

	// The cups sit behind a door; each asks for four tokens of its color.
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		struct AdventureRequirement *requirement = AdventureRules_EventRequirement(rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, cup);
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
	AdventureRules_Clear(rules);

	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		int hub = ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT;
		int portal = slot % ADV_RULES_HUB_PORTAL_COUNT;
		int level = source->hubTrackIDs[slot];

		int trophy = rules->eventCount;
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_TROPHY_RACE, hub, portal, level), ADV_REWARD_KIND_TROPHY);
		AdventureRules_AddClause(&rules->eventRequirement[trophy], ADV_COUNTER_TROPHIES, 0, source->trophiesToOpenByLevel[level]);
		AdventureRules_OfferChallenges(rules, trophy, source->tokenColorByLevel[level], source->keysNeededByHubID[hub]);
	}

	// The relic-only portals sit at Gem Stone Valley, after Oxide's garage.
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		struct AdventureEvent *relic =
		    AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE + i, source->relicOnlyLevels[i]);
		AdventureRules_InitRetailRelic(relic);
	}

	// Each hub's boss grants its key; the arena grants the purple (fifth color) token.
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL, -1), ADV_REWARD_KIND_KEY);
		struct AdventureEvent *arena = AdventureRules_Add(rules, ADV_EVENT_CRYSTAL_ARENA, hub, ADV_RULES_ARENA_PORTAL, source->arenaLevels[hub]);
		AdventureRules_SetSingle(arena, ADV_REWARD_KIND_TOKEN_PURPLE);
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		struct AdventureEvent *gemCup = AdventureRules_Add(rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, cup, -1);
		AdventureRules_SetSingle(gemCup, AdventureRules_GemKind(cup));
	}
	// Oxide's first race sits at Gem Stone Valley; the final challenge follows it.
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL, -1), ADV_REWARD_KIND_FINALE);
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0, -1), ADV_REWARD_KIND_FINALE);
	AdventureRules_InitRetailRequirements(rules, source);
	AdventureRules_RecountPositions(rules);
}

static void AdventureRules_ForgetEvent(struct AdventureRequirement *requirement, int event)
{
	int kept = 0;
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		struct AdventureClause clause = requirement->clauses[i];
		if (clause.counter == ADV_COUNTER_EVENT_WON)
		{
			if (clause.arg == event)
			{
				continue;
			}
			if (clause.arg > event)
			{
				clause.arg--;
			}
		}
		requirement->clauses[kept++] = clause;
	}
	memset(&requirement->clauses[kept], 0, (size_t)(requirement->clauseCount - kept) * sizeof(requirement->clauses[0]));
	requirement->clauseCount = kept;
}

void AdventureRules_RemoveEvent(struct AdventureRules *rules, int event)
{
	if (event < 0 || event >= rules->eventCount)
	{
		return;
	}
	int other = AdventureRules_OtherChallenge(rules, event);
	if (other > event)
	{
		rules->eventRequirement[other] = rules->eventRequirement[event];
	}
	int last = --rules->eventCount;
	memmove(&rules->events[event], &rules->events[event + 1], (size_t)(last - event) * sizeof(rules->events[0]));
	memmove(&rules->eventRequirement[event], &rules->eventRequirement[event + 1], (size_t)(last - event) * sizeof(rules->eventRequirement[0]));
	memset(&rules->events[last], 0, sizeof(rules->events[0]));
	memset(&rules->eventRequirement[last], 0, sizeof(rules->eventRequirement[0]));

	memset(rules->lookup, -1, sizeof(rules->lookup));
	for (int i = 0; i < rules->eventCount; i++)
	{
		const struct AdventureEvent *entry = &rules->events[i];
		rules->lookup[entry->kind][entry->hub][entry->portal] = (int8_t)i;
		AdventureRules_ForgetEvent(&rules->eventRequirement[i], event);
	}
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		AdventureRules_ForgetEvent(&rules->doors[door].requirement, event);
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		AdventureRules_ForgetEvent(&rules->hubAccess[hub], event);
	}
	AdventureRules_RecountPositions(rules);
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

bool AdventureRules_Hosts(int kind, int level)
{
	if (kind == ADV_EVENT_CRYSTAL_ARENA)
	{
		return level >= NITRO_COURT && level <= LAB_BASEMENT;
	}
	if (kind == ADV_EVENT_BOSS || kind == ADV_EVENT_FINAL_BOSS || kind == ADV_EVENT_GEM_CUP)
	{
		return level == -1;
	}
	const bool race = (level >= 0 && level < NITRO_COURT) || (level >= NATIVE_TRACK_CUSTOM_ID_BASE && level <= NATIVE_TRACK_CUSTOM_ID_MAX);
	return race &&
	       (kind != ADV_EVENT_CTR_CHALLENGE || (level != SLIDE_COLISEUM && level != TURBO_TRACK));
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

int AdventureRules_FindDoor(const struct AdventureRules *rules, int hub, int id)
{
	for (int i = 0; i < ADV_RULES_DOOR_COUNT; i++)
	{
		if (rules->doors[i].hub == hub && (rules->doors[i].id == ADV_RULES_ANY_DOOR_ID || rules->doors[i].id == id))
		{
			return i;
		}
	}
	return -1;
}

int AdventureRules_HubOfLevel(int level)
{
	int hub = level - GEM_STONE_VALLEY;
	return hub >= 0 && hub < LOAD_ADV_HUB_COUNT ? hub : -1;
}

bool AdventureRules_PortalExists(int kind, int hub, int portal)
{
	switch (kind)
	{
	case ADV_EVENT_TROPHY_RACE:
	case ADV_EVENT_CTR_CHALLENGE:
	case ADV_EVENT_RELIC_RACE:
	case ADV_EVENT_CRYSTAL_ARENA:
		return (hub >= ADV_HUB_N_SANITY_BEACH && hub <= ADV_HUB_CITADEL_CITY && portal >= 0 && portal <= ADV_RULES_ARENA_PORTAL) ||
		       (hub == ADV_HUB_GEM_STONE_VALLEY && (portal == ADV_RULES_RELIC_ONLY_SLIDE || portal == ADV_RULES_RELIC_ONLY_TURBO));
	case ADV_EVENT_BOSS: return hub >= 0 && hub < LOAD_ADV_HUB_COUNT && portal == ADV_RULES_OXIDE_PORTAL;
	case ADV_EVENT_GEM_CUP: return hub == ADV_HUB_GEM_STONE_VALLEY && portal >= 0 && portal < ADV_REWARD_GEM_COUNT;
	case ADV_EVENT_FINAL_BOSS: return hub == ADV_HUB_FINAL && portal == 0;
	default: return false;
	}
}

static const uint8_t s_tokenKinds[ADV_RULES_TOKEN_COLOR_COUNT] = {ADV_REWARD_KIND_TOKEN_RED, ADV_REWARD_KIND_TOKEN_GREEN, ADV_REWARD_KIND_TOKEN_BLUE,
                                                                   ADV_REWARD_KIND_TOKEN_YELLOW, ADV_REWARD_KIND_TOKEN_PURPLE};
static const uint8_t s_gemKinds[ADV_RULES_TOKEN_COLOR_COUNT] = {ADV_REWARD_KIND_GEM_RED, ADV_REWARD_KIND_GEM_GREEN, ADV_REWARD_KIND_GEM_BLUE,
                                                                 ADV_REWARD_KIND_GEM_YELLOW, ADV_REWARD_KIND_GEM_PURPLE};

static int AdventureRules_ColorOf(const uint8_t *kinds, int rewardKind)
{
	for (int color = 0; color < ADV_RULES_TOKEN_COLOR_COUNT; color++)
	{
		if (kinds[color] == rewardKind)
		{
			return color;
		}
	}
	return -1;
}

static int AdventureRules_KindOf(const uint8_t *kinds, int color)
{
	return color >= 0 && color < ADV_RULES_TOKEN_COLOR_COUNT ? kinds[color] : ADV_REWARD_KIND_NONE;
}

int AdventureRules_TokenColor(int rewardKind)
{
	return AdventureRules_ColorOf(s_tokenKinds, rewardKind);
}

int AdventureRules_TokenKind(int color)
{
	return AdventureRules_KindOf(s_tokenKinds, color);
}

int AdventureRules_GemColor(int rewardKind)
{
	return AdventureRules_ColorOf(s_gemKinds, rewardKind);
}

int AdventureRules_GemKind(int color)
{
	return AdventureRules_KindOf(s_gemKinds, color);
}

int AdventureRules_AddEvent(struct AdventureRules *rules, const struct AdventureEvent *event)
{
	if (event->kind >= ADV_EVENT_KIND_COUNT || !AdventureRules_PortalExists(event->kind, event->hub, event->portal) ||
	    event->positionCount > ADV_RULES_MAX_POSITIONS || rules->eventCount >= ADV_RULES_MAX_EVENTS ||
	    AdventureRules_FindEvent(rules, event->kind, event->hub, event->portal) >= 0)
	{
		return -1;
	}
	struct AdventureEvent *added = AdventureRules_Add(rules, event->kind, event->hub, event->portal, event->level);
	added->positionCount = event->positionCount;
	memcpy(added->positions, event->positions, sizeof(added->positions));
	return (int)(added - rules->events);
}

void AdventureRules_ChangeKind(struct AdventureRules *rules, int event, int kind)
{
	struct AdventureEvent *entry = &rules->events[event];
	rules->lookup[entry->kind][entry->hub][entry->portal] = -1;
	entry->kind = (uint8_t)kind;
	rules->lookup[kind][entry->hub][entry->portal] = (int8_t)event;
	if (kind == ADV_EVENT_TROPHY_RACE)
	{
		AdventureRules_SetSingle(entry, ADV_REWARD_KIND_TROPHY);
	}
	else if (kind == ADV_EVENT_CRYSTAL_ARENA)
	{
		AdventureRules_SetSingle(entry, ADV_REWARD_KIND_TOKEN_PURPLE);
	}
	AdventureRules_RecountPositions(rules);
}

void AdventureRules_InitPads(struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT], const struct AdventureRetailSource *source)
{
	for (int pad = 0; pad < ADV_RULES_PAD_COUNT; pad++)
	{
		pads[pad] = (struct AdventureRetailPad){.hub = -1};
	}
	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		pads[source->hubTrackIDs[slot]] = (struct AdventureRetailPad){ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT, slot % ADV_RULES_HUB_PORTAL_COUNT};
	}
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		pads[source->arenaLevels[hub]] = (struct AdventureRetailPad){hub, ADV_RULES_ARENA_PORTAL};
	}
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		pads[source->relicOnlyLevels[i]] = (struct AdventureRetailPad){ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_RELIC_ONLY_SLIDE + i};
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		pads[ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + cup] = (struct AdventureRetailPad){ADV_HUB_GEM_STONE_VALLEY, cup};
	}
}
