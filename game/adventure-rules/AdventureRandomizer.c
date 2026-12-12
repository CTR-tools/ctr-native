#include "AdventureRandomizer.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

enum
{
	// Every portal that plays a track: four hubs of five, and the two relic-only ones.
	ADV_RANDOMIZER_MAX_PORTALS = ADV_REWARD_HUB_COUNT * (ADV_RULES_HUB_PORTAL_COUNT + 1) + 2,
	// Every reward position that is not the end of the adventure: 99 in the original campaign.
	ADV_RANDOMIZER_MAX_SLOTS = ADV_RULES_MAX_EVENTS * ADV_RULES_MAX_POSITIONS,
	ADV_RANDOMIZER_ATTEMPTS = 8,
	// The game's generator needs both words of its state, which a seed fills only one of.
	ADV_RANDOMIZER_SEED_SALT = 0x493583fe,
};

struct AdventureRandomizerSlot
{
	int event;
	int position;
};

struct AdventureRandomizerPortal
{
	int8_t hub;
	int8_t portal;
	int16_t level;
};

static void AdventureRandomizer_Shuffle(struct RngDeadCoedState *rng, struct AdventureRandomizerPortal *portals, int count)
{
	for (int i = count - 1; i > 0; i--)
	{
		const int j = (int)((uint32_t)RngDeadCoed(rng) % (uint32_t)(i + 1));
		const int16_t level = portals[i].level;
		portals[i].level = portals[j].level;
		portals[j].level = level;
	}
}

static int AdventureRandomizer_Collect(const struct AdventureRules *rules, struct AdventureRandomizerPortal portals[ADV_RANDOMIZER_MAX_PORTALS])
{
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		bool known = entry->level < 0;
		for (int i = 0; i < count && !known; i++)
		{
			known = portals[i].hub == entry->hub && portals[i].portal == entry->portal;
		}
		if (!known)
		{
			portals[count++] = (struct AdventureRandomizerPortal){entry->hub, entry->portal, entry->level};
		}
	}
	return count;
}

// The track decides what it hosts: battle levels a crystal challenge and nothing else, and
// the two tracks without CTR letters no CTR challenge.
static bool AdventureRandomizer_Hosts(int kind, int level)
{
	const bool arena = level >= NITRO_COURT && level <= LAB_BASEMENT;
	const bool lettersMissing = level == SLIDE_COLISEUM || level == TURBO_TRACK;
	return (kind == ADV_EVENT_CRYSTAL_ARENA) == arena && !(kind == ADV_EVENT_CTR_CHALLENGE && lettersMissing);
}

// A track that does not host an event turns a race into the crystal challenge it hosts, or
// the challenge into a race, and otherwise takes the event away. A relic-only portal has no
// trophy race to turn, so its relic race is the one that becomes the challenge.
static void AdventureRandomizer_Withdraw(struct AdventureRules *rules)
{
	for (int event = rules->eventCount - 1; event >= 0; event--)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->level < 0 || AdventureRandomizer_Hosts(entry->kind, entry->level))
		{
			continue;
		}
		const int kind = entry->kind == ADV_EVENT_CRYSTAL_ARENA ? ADV_EVENT_TROPHY_RACE : ADV_EVENT_CRYSTAL_ARENA;
		const bool relicOnly = entry->kind == ADV_EVENT_RELIC_RACE && entry->hub == ADV_HUB_GEM_STONE_VALLEY;
		if ((entry->kind == ADV_EVENT_TROPHY_RACE || entry->kind == ADV_EVENT_CRYSTAL_ARENA || relicOnly) && AdventureRandomizer_Hosts(kind, entry->level))
		{
			AdventureRules_ChangeKind(rules, event, kind);
		}
		else
		{
			AdventureRules_RemoveEvent(rules, event);
		}
	}
}

// A track a portal plays brings the challenges it hosts, which follow the portal's trophy race
// the way the campaign has them.
static void AdventureRandomizer_Offer(struct AdventureRules *rules, int kind, int hub, int portal, int trophy)
{
	const int level = rules->events[trophy].level;
	if (!AdventureRandomizer_Hosts(kind, level) || AdventureRules_FindEvent(rules, kind, hub, portal) >= 0)
	{
		return;
	}
	struct AdventureEvent added = {.kind = (uint8_t)kind, .hub = (int8_t)hub, .portal = (int8_t)portal, .level = (int16_t)level};
	if (kind == ADV_EVENT_CTR_CHALLENGE)
	{
		added.positionCount = 1;
		added.positions[0] = (uint8_t)AdventureRules_TokenKind(AdventureSession_TokenColor(level));
	}
	else
	{
		added.positionCount = ADV_RULES_RELIC_GRADE_COUNT;
		added.positions[ADV_RELIC_SAPPHIRE] = ADV_REWARD_KIND_RELIC_SAPPHIRE;
		added.positions[ADV_RELIC_GOLD] = ADV_REWARD_KIND_RELIC_GOLD;
		added.positions[ADV_RELIC_PLATINUM] = ADV_REWARD_KIND_RELIC_PLATINUM;
	}
	const int event = AdventureRules_AddEvent(rules, &added);
	if (event >= 0)
	{
		AdventureRules_AddClause(&rules->eventRequirement[event], ADV_COUNTER_EVENT_WON, trophy, 1);
		AdventureRules_AddClause(&rules->eventRequirement[event], ADV_COUNTER_KEYS, 0, AdventureSession_ChallengeKeys(hub));
	}
}

static void AdventureRandomizer_Adapt(struct AdventureRules *rules)
{
	AdventureRandomizer_Withdraw(rules);
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		for (int portal = 0; portal <= ADV_RULES_ARENA_PORTAL; portal++)
		{
			const int trophy = AdventureRules_FindEvent(rules, ADV_EVENT_TROPHY_RACE, hub, portal);
			if (trophy >= 0)
			{
				AdventureRandomizer_Offer(rules, ADV_EVENT_CTR_CHALLENGE, hub, portal, trophy);
				AdventureRandomizer_Offer(rules, ADV_EVENT_RELIC_RACE, hub, portal, trophy);
			}
		}
	}
	AdventureRules_RecountPositions(rules);
}

void AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureRandomizerPortal portals[ADV_RANDOMIZER_MAX_PORTALS];
	const int count = AdventureRandomizer_Collect(rules, portals);
	AdventureRandomizer_Shuffle(&rng, portals, count);
	for (int event = 0; event < rules->eventCount; event++)
	{
		struct AdventureEvent *entry = &rules->events[event];
		for (int i = 0; i < count && entry->level >= 0; i++)
		{
			if (portals[i].hub == entry->hub && portals[i].portal == entry->portal)
			{
				entry->level = portals[i].level;
				break;
			}
		}
	}
	AdventureRandomizer_Adapt(rules);
}

static uint8_t *AdventureRandomizer_Reward(struct AdventureRules *rules, struct AdventureRandomizerSlot slot)
{
	return &rules->events[slot.event].positions[slot.position];
}

// The positions that can hold any reward, with or without the keys' own; the finale is not one.
static int AdventureRandomizer_Slots(struct AdventureRules *rules, bool keys, struct AdventureRandomizerSlot slots[ADV_RANDOMIZER_MAX_SLOTS])
{
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < rules->events[event].positionCount; position++)
		{
			const int kind = rules->events[event].positions[position];
			if (kind != ADV_REWARD_KIND_FINALE && (keys || kind != ADV_REWARD_KIND_KEY))
			{
				slots[count++] = (struct AdventureRandomizerSlot){event, position};
			}
		}
	}
	return count;
}

static void AdventureRandomizer_ShuffleRewards(struct RngDeadCoedState *rng, struct AdventureRules *rules, const struct AdventureRandomizerSlot *slots, int count)
{
	for (int i = count - 1; i > 0; i--)
	{
		uint8_t *first = AdventureRandomizer_Reward(rules, slots[i]);
		uint8_t *second = AdventureRandomizer_Reward(rules, slots[(uint32_t)RngDeadCoed(rng) % (uint32_t)(i + 1)]);
		const uint8_t swapped = *first;
		*first = *second;
		*second = swapped;
	}
}

// The positions whose rewards trade places. Randomizing rewards deals out all of them, the
// keys' own only when they may move too. Moving only the keys trades each with the reward of
// another position drawn for it.
static int AdventureRandomizer_Group(struct RngDeadCoedState *rng, struct AdventureRules *rules, const struct AdventureRandomizerOptions *options,
                                     struct AdventureRandomizerSlot group[ADV_RANDOMIZER_MAX_SLOTS])
{
	if (options->rewards || !options->keys)
	{
		return options->rewards ? AdventureRandomizer_Slots(rules, options->keys, group) : 0;
	}
	struct AdventureRandomizerSlot others[ADV_RANDOMIZER_MAX_SLOTS];
	const int available = AdventureRandomizer_Slots(rules, false, others);
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < rules->events[event].positionCount; position++)
		{
			if (rules->events[event].positions[position] == ADV_REWARD_KIND_KEY)
			{
				group[count++] = (struct AdventureRandomizerSlot){event, position};
			}
		}
	}
	const int keys = count;
	for (int i = 0; i < keys && i < available; i++)
	{
		const int drawn = i + (int)((uint32_t)RngDeadCoed(rng) % (uint32_t)(available - i));
		const struct AdventureRandomizerSlot slot = others[drawn];
		others[drawn] = others[i];
		group[count++] = slot;
	}
	return count;
}

void AdventureRandomizer_Rewards(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureRandomizerSlot group[ADV_RANDOMIZER_MAX_SLOTS];
	const int count = AdventureRandomizer_Group(&rng, rules, options, group);
	AdventureRandomizer_ShuffleRewards(&rng, rules, group, count);
}

bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	for (int attempt = 0; attempt < ADV_RANDOMIZER_ATTEMPTS; attempt++)
	{
		struct AdventureRules rules = *AdventureSession_RetailRules();
		if (options->destinations)
		{
			AdventureRandomizer_Destinations(&rules, seed + (uint32_t)attempt);
		}
		AdventureRandomizer_Rewards(&rules, options, seed + (uint32_t)attempt);
		// Thresholds are only lowered when no attempt came out completable as it was.
		const bool lastAttempt = attempt == ADV_RANDOMIZER_ATTEMPTS - 1;
		if (AdventureValidation_Playable(&rules) || (lastAttempt && AdventureValidation_LowerThresholds(&rules)))
		{
			AdventureSession_BeginCustom(&rules);
			return true;
		}
	}
	return false;
}
