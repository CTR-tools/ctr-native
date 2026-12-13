#include "AdventureRules.h"

#include <ovr_232.h>
#include <platform/custom-tracks/native_track_library.h>
#include <string.h>

static void AdventureRules_PlaceDoors(struct AdventureRules *rules);

int AdventureRules_BossCharacter(int boss)
{
	static const uint8_t characters[LOAD_ADV_HUB_COUNT] = {
		[ADV_BOSS_NITROS_OXIDE] = NITROS_OXIDE, [ADV_BOSS_RIPPER_ROO] = RIPPER_ROO, [ADV_BOSS_PAPU_PAPU] = PAPU_PAPU,
		[ADV_BOSS_KOMODO_JOE] = KOMODO_JOE,     [ADV_BOSS_PINSTRIPE] = PINSTRIPE,
	};
	return characters[boss];
}

int AdventureRules_OriginalBoss(const struct AdventureBoss *boss)
{
	for (int original = 0; original < LOAD_ADV_HUB_COUNT; original++)
	{
		if (boss->custom[0] == '\0' && boss->character == AdventureRules_BossCharacter(original))
		{
			return original;
		}
	}
	return ADV_BOSS_NONE;
}

void AdventureRules_Clear(struct AdventureRules *rules)
{
	memset(rules, 0, sizeof(*rules));
	memset(rules->cupTracks, -1, sizeof(rules->cupTracks));
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		rules->bosses[hub] = (struct AdventureBoss){.character = (uint8_t)AdventureRules_BossCharacter(hub), .weapons = (uint8_t)hub};
		for (int i = 0; i < ADV_RULES_PORTAL_LOOKUP_COUNT; i++)
		{
			struct AdventurePortal *portal = &rules->portals[hub][i];
			portal->level = -1;
			memset(portal->events, -1, sizeof(portal->events));
		}
	}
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

static struct AdventureEvent *AdventureRules_Add(struct AdventureRules *rules, int kind, int hub, int portal)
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
	rules->portals[hub][portal].events[kind] = (int8_t)index;
	return event;
}

static void AdventureRules_SetSingle(struct AdventureEvent *event, int rewardKind)
{
	if (event == NULL)
	{
		return;
	}
	event->positionCount = 1;
	memset(event->positions, 0, sizeof(event->positions));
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

int AdventureRules_Predecessor(const struct AdventurePortal *portal, int kind)
{
	switch (kind)
	{
	case ADV_EVENT_FINAL_BOSS: return portal->events[ADV_EVENT_BOSS];
	case ADV_EVENT_CTR_CHALLENGE:
	case ADV_EVENT_RELIC_RACE: return portal->events[ADV_EVENT_TROPHY_RACE];
	default: return -1;
	}
}

static enum AdventureActivation AdventureRules_Activation(const struct AdventurePortal *portal, int kind)
{
	return AdventureRules_Predecessor(portal, kind) < 0 ? ADV_ACTIVATION_MAIN : ADV_ACTIVATION_CHALLENGE;
}

const struct AdventureRequirement *AdventureRules_Access(const struct AdventureRules *rules, int event)
{
	const struct AdventureEvent *entry = &rules->events[event];
	const struct AdventurePortal *portal = &rules->portals[entry->hub][entry->portal];
	return &portal->access[AdventureRules_Activation(portal, entry->kind)];
}

struct AdventureRequirement *AdventureRules_EditAccess(struct AdventureRules *rules, int event)
{
	const struct AdventureEvent *entry = &rules->events[event];
	struct AdventurePortal *portal = &rules->portals[entry->hub][entry->portal];
	return &portal->access[AdventureRules_Activation(portal, entry->kind)];
}

// What the original campaign gives for an event of this kind on a level.
static void AdventureRules_SetRetailReward(struct AdventureEvent *event, int level, int color)
{
	switch (event->kind)
	{
	case ADV_EVENT_TROPHY_RACE: AdventureRules_SetSingle(event, ADV_REWARD_KIND_TROPHY); break;
	case ADV_EVENT_CTR_CHALLENGE: AdventureRules_SetSingle(event, AdventureRules_TokenKind(color)); break;
	case ADV_EVENT_RELIC_RACE: AdventureRules_InitRetailRelic(event); break;
	case ADV_EVENT_CRYSTAL_ARENA: AdventureRules_SetSingle(event, ADV_REWARD_KIND_TOKEN_PURPLE); break;
	case ADV_EVENT_GEM_CUP: AdventureRules_SetSingle(event, AdventureRules_GemKind(AdventureRules_CupOfLevel(level))); break;
	default: break;
	}
}

void AdventureRules_OfferEvent(struct AdventureRules *rules, int kind, int hub, int portal, int color)
{
	const struct AdventurePortal *place = &rules->portals[hub][portal];
	if (place->events[kind] >= 0 || !AdventureRules_Hosts(kind, place->level))
	{
		return;
	}
	struct AdventureEvent *event = AdventureRules_Add(rules, kind, hub, portal);
	if (event != NULL)
	{
		AdventureRules_SetRetailReward(event, place->level, color);
		AdventureRules_RecountPositions(rules);
	}
}

int AdventureRules_OpeningKind(int level)
{
	if (AdventureRules_Hosts(ADV_EVENT_GEM_CUP, level))
	{
		return ADV_EVENT_GEM_CUP;
	}
	return AdventureRules_Hosts(ADV_EVENT_CRYSTAL_ARENA, level) ? ADV_EVENT_CRYSTAL_ARENA : ADV_EVENT_TROPHY_RACE;
}

void AdventureRules_SetDestination(struct AdventureRules *rules, int hub, int portal, int level, int color)
{
	struct AdventurePortal *place = &rules->portals[hub][portal];
	const int opening = AdventureRules_OpeningKind(level);
	place->level = (int16_t)level;
	for (int kind = 0; kind < ADV_EVENT_KIND_COUNT; kind++)
	{
		if (place->events[kind] >= 0 && place->events[opening] < 0)
		{
			AdventureRules_ChangeKind(rules, place->events[kind], opening);
		}
		else if (place->events[kind] >= 0 && !AdventureRules_Hosts(kind, level))
		{
			AdventureRules_RemoveEvent(rules, place->events[kind]);
		}
	}
	AdventureRules_OfferEvent(rules, opening, hub, portal, color);
	if (opening == ADV_EVENT_GEM_CUP)
	{
		// A cup brings its own gem even in place of another cup.
		AdventureRules_SetRetailReward(&rules->events[place->events[opening]], level, color);
	}
	else if (opening == ADV_EVENT_TROPHY_RACE)
	{
		AdventureRules_OfferEvent(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal, color);
		AdventureRules_OfferEvent(rules, ADV_EVENT_RELIC_RACE, hub, portal, color);
	}
}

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
		// An arena portal may host a race after destinations are shuffled.
		for (int id = 0; id <= ADV_RULES_ARENA_PORTAL; id++)
		{
			AdventureRules_AddClause(&rules->portals[hub][id].access[ADV_ACTIVATION_CHALLENGE], ADV_COUNTER_KEYS, 0, keys[hub]);
		}
		AdventureRules_AddClause(&rules->portals[hub][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_HUB_TROPHIES, hub,
		                         ADV_RULES_HUB_PORTAL_COUNT);
		AdventureRules_AddClause(&rules->portals[hub][ADV_RULES_ARENA_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_KEYS, 0,
		                         source->trophiesToOpenByLevel[source->arenaLevels[hub]]);
	}

	struct AdventurePortal *valley = rules->portals[ADV_HUB_GEM_STONE_VALLEY];
	// Slide Coliseum asks for relics and Turbo Track for every gem.
	AdventureRules_AddClause(&valley[ADV_RULES_SLIDE_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_RELICS, 0,
	                         source->trophiesToOpenByLevel[source->relicOnlyLevels[0]]);
	AdventureRules_AddClause(&valley[ADV_RULES_TURBO_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_GEMS, 0,
	                         ADV_REWARD_GEM_COUNT);

	// The cups sit behind a door; each asks for four tokens of its color.
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		struct AdventureRequirement *requirement = &valley[cup].access[ADV_ACTIVATION_MAIN];
		AdventureRules_AddClause(requirement, ADV_COUNTER_TOKEN_COLOR, cup, ADV_RULES_CUP_TOKENS_NEEDED);
	}

	// Oxide opens with every key; the final challenge needs the first win and every relic.
	struct AdventurePortal *garage = &valley[ADV_RULES_OXIDE_PORTAL];
	AdventureRules_AddClause(&garage->access[ADV_ACTIVATION_MAIN], ADV_COUNTER_KEYS, 0, ADV_REWARD_BOSS_KEY_COUNT);
	AdventureRules_AddClause(&garage->access[ADV_ACTIVATION_CHALLENGE], ADV_COUNTER_RELICS, 0, ADV_OXIDE_FINAL_RELIC_COUNT);
}

void AdventureRules_InitRetail(struct AdventureRules *rules, const struct AdventureRetailSource *source)
{
	AdventureRules_Clear(rules);

	for (int slot = 0; slot < ADV_REWARD_RACE_TRACK_COUNT; slot++)
	{
		int hub = ADV_HUB_N_SANITY_BEACH + slot / ADV_RULES_HUB_PORTAL_COUNT;
		int portal = slot % ADV_RULES_HUB_PORTAL_COUNT;
		int level = source->hubTrackIDs[slot];

		AdventureRules_AddClause(&rules->portals[hub][portal].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_TROPHIES, 0, source->trophiesToOpenByLevel[level]);
		AdventureRules_SetDestination(rules, hub, portal, level, source->tokenColorByLevel[level]);
	}

	// The relic-only portals sit at Gem Stone Valley, after Oxide's garage.
	for (int i = 0; i < ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		int portal = ADV_RULES_SLIDE_PORTAL + i;
		rules->portals[ADV_HUB_GEM_STONE_VALLEY][portal].level = source->relicOnlyLevels[i];
		struct AdventureEvent *relic = AdventureRules_Add(rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, portal);
		AdventureRules_InitRetailRelic(relic);
	}

	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		rules->portals[hub][ADV_RULES_OXIDE_PORTAL].level = source->bossLevels[hub];
	}
	// Each hub's boss grants its key; the arena grants the purple (fifth color) token.
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL), ADV_REWARD_KIND_KEY);
		AdventureRules_SetDestination(rules, hub, ADV_RULES_ARENA_PORTAL, source->arenaLevels[hub], 0);
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		AdventureRules_SetDestination(rules, ADV_HUB_GEM_STONE_VALLEY, cup, AdventureRules_CupLevel(cup), 0);
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			rules->cupTracks[cup][race] = (int16_t)source->cupTrackIDs[cup * ADV_RULES_CUP_RACE_COUNT + race];
		}
	}
	// Oxide's first race sits at Gem Stone Valley; the final challenge follows it.
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL), ADV_REWARD_KIND_FINALE);
	AdventureRules_SetSingle(AdventureRules_Add(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL), ADV_REWARD_KIND_FINALE);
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
	int last = --rules->eventCount;
	memmove(&rules->events[event], &rules->events[event + 1], (size_t)(last - event) * sizeof(rules->events[0]));
	memset(&rules->events[last], 0, sizeof(rules->events[0]));

	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		AdventureRules_ForgetEvent(&rules->doors[door].requirement, event);
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int i = 0; i < ADV_RULES_PORTAL_LOOKUP_COUNT; i++)
		{
			struct AdventurePortal *portal = &rules->portals[hub][i];
			for (int kind = 0; kind < ADV_EVENT_KIND_COUNT; kind++)
			{
				int index = portal->events[kind];
				portal->events[kind] = index == event ? -1 : index - (index > event);
			}
			for (int stage = 0; stage < ADV_ACTIVATION_COUNT; stage++)
			{
				AdventureRules_ForgetEvent(&portal->access[stage], event);
			}
		}
	}
	AdventureRules_RecountPositions(rules);
}

int AdventureRules_PositionTotal(const struct AdventureRules *rules)
{
	return rules->positionTotal;
}

int AdventureRules_FindEvent(const struct AdventureRules *rules, int kind, int hub, int portal)
{
	if (kind < 0 || kind >= ADV_EVENT_KIND_COUNT || hub < 0 || hub >= LOAD_ADV_HUB_COUNT || portal < 0 ||
	    portal >= ADV_RULES_PORTAL_LOOKUP_COUNT)
	{
		return -1;
	}
	return rules->portals[hub][portal].events[kind];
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

int AdventureRules_CupOfLevel(int level)
{
	const int cup = level - ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE;
	return cup >= 0 && cup < ADV_REWARD_GEM_COUNT ? cup : -1;
}

int AdventureRules_CupLevel(int cup)
{
	return ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + cup;
}

bool AdventureRules_InCupRoom(int hub, int portal)
{
	return hub == ADV_HUB_GEM_STONE_VALLEY && portal >= 0 && portal < ADV_REWARD_GEM_COUNT;
}

// What a custom track holds decides its challenges; any of them can be raced on.
static bool AdventureRules_CustomHosts(int kind, int level)
{
	if (kind != ADV_EVENT_CTR_CHALLENGE && kind != ADV_EVENT_RELIC_RACE)
	{
		return true;
	}
	return NativeTrackLibrary_AllowsDetectedMode(NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level),
	                                             kind == ADV_EVENT_CTR_CHALLENGE ? NATIVE_TRACK_DETECTED_CTR : NATIVE_TRACK_DETECTED_RELIC) != 0;
}

bool AdventureRules_Hosts(int kind, int level)
{
	if (kind == ADV_EVENT_CRYSTAL_ARENA)
	{
		return level >= NITRO_COURT && level <= LAB_BASEMENT;
	}
	if (kind == ADV_EVENT_GEM_CUP)
	{
		return AdventureRules_CupOfLevel(level) >= 0;
	}
	if (level >= NATIVE_TRACK_CUSTOM_ID_BASE)
	{
		return AdventureRules_CustomHosts(kind, level);
	}
	return level >= 0 && level < NITRO_COURT &&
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

int AdventureRules_Amount(const struct AdventureRequirement *requirement, int counter, int arg)
{
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		const struct AdventureClause *clause = &requirement->clauses[i];
		if (clause->counter == counter && clause->arg == arg)
		{
			return clause->amount;
		}
	}
	return 0;
}

bool AdventureRules_SetAmount(struct AdventureRequirement *requirement, int counter, int arg, int amount)
{
	struct AdventureRequirement changed = {0};
	bool found = false;
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		struct AdventureClause clause = requirement->clauses[i];
		if (clause.counter == counter && clause.arg == arg)
		{
			// A file may ask twice for the same thing.
			clause.amount = (int16_t)(found ? 0 : amount);
			found = true;
		}
		if (clause.amount > 0)
		{
			changed.clauses[changed.clauseCount++] = clause;
		}
	}
	if (!found && amount > 0 && !AdventureRules_AddClause(&changed, counter, arg, amount))
	{
		return false;
	}
	*requirement = changed;
	return true;
}

void AdventureRules_CountBossTrophiesAnywhere(struct AdventureRules *rules)
{
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		struct AdventureRequirement *gate = &rules->portals[hub][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN];
		const int amount = AdventureRules_Amount(gate, ADV_COUNTER_HUB_TROPHIES, hub);
		if (amount > 0)
		{
			AdventureRules_SetAmount(gate, ADV_COUNTER_HUB_TROPHIES, hub, 0);
			AdventureRules_SetAmount(gate, ADV_COUNTER_TROPHIES, 0, (hub - ADV_HUB_N_SANITY_BEACH) * ADV_RULES_HUB_PORTAL_COUNT + amount);
		}
	}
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
	case ADV_EVENT_GEM_CUP:
		return (hub >= ADV_HUB_N_SANITY_BEACH && hub <= ADV_HUB_CITADEL_CITY && portal >= 0 && portal <= ADV_RULES_ARENA_PORTAL) ||
		       AdventureRules_InCupRoom(hub, portal) ||
		       (hub == ADV_HUB_GEM_STONE_VALLEY && (portal == ADV_RULES_SLIDE_PORTAL || portal == ADV_RULES_TURBO_PORTAL));
	case ADV_EVENT_BOSS: return hub >= 0 && hub < LOAD_ADV_HUB_COUNT && portal == ADV_RULES_OXIDE_PORTAL;
	case ADV_EVENT_FINAL_BOSS: return hub == ADV_HUB_GEM_STONE_VALLEY && portal == ADV_RULES_OXIDE_PORTAL;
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
	struct AdventureEvent *added = AdventureRules_Add(rules, event->kind, event->hub, event->portal);
	added->positionCount = event->positionCount;
	memcpy(added->positions, event->positions, sizeof(added->positions));
	return (int)(added - rules->events);
}

void AdventureRules_ChangeKind(struct AdventureRules *rules, int event, int kind)
{
	struct AdventureEvent *entry = &rules->events[event];
	rules->portals[entry->hub][entry->portal].events[entry->kind] = -1;
	entry->kind = (uint8_t)kind;
	rules->portals[entry->hub][entry->portal].events[kind] = (int8_t)event;
	if (kind == AdventureRules_OpeningKind(rules->portals[entry->hub][entry->portal].level))
	{
		AdventureRules_SetRetailReward(entry, rules->portals[entry->hub][entry->portal].level, 0);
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
		pads[source->relicOnlyLevels[i]] = (struct AdventureRetailPad){ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_SLIDE_PORTAL + i};
	}
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		pads[AdventureRules_CupLevel(cup)] = (struct AdventureRetailPad){ADV_HUB_GEM_STONE_VALLEY, cup};
	}
}
