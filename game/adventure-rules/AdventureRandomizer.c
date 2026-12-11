#include "AdventureRandomizer.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

enum
{
	// Every portal that plays a track: four hubs of five, and the two relic-only ones.
	ADV_RANDOMIZER_MAX_PORTALS = ADV_REWARD_HUB_COUNT * (ADV_RULES_HUB_PORTAL_COUNT + 1) + 2,
	// The game's generator needs both words of its state, which a seed fills only one of.
	ADV_RANDOMIZER_SEED_SALT = 0x493583fe,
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
// the challenge into a race, and otherwise takes the event away.
static void AdventureRandomizer_Adapt(struct AdventureRules *rules)
{
	for (int event = rules->eventCount - 1; event >= 0; event--)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->level < 0 || AdventureRandomizer_Hosts(entry->kind, entry->level))
		{
			continue;
		}
		const int kind = entry->kind == ADV_EVENT_CRYSTAL_ARENA ? ADV_EVENT_TROPHY_RACE : ADV_EVENT_CRYSTAL_ARENA;
		if ((entry->kind == ADV_EVENT_TROPHY_RACE || entry->kind == ADV_EVENT_CRYSTAL_ARENA) && AdventureRandomizer_Hosts(kind, entry->level))
		{
			AdventureRules_ChangeKind(rules, event, kind);
		}
		else
		{
			AdventureRules_RemoveEvent(rules, event);
		}
	}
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

bool AdventureRandomizer_Apply(uint32_t seed)
{
	struct AdventureRules rules = *AdventureSession_RetailRules();
	AdventureRandomizer_Destinations(&rules, seed);
	if (!AdventureValidation_LowerThresholds(&rules))
	{
		return false;
	}
	AdventureSession_BeginCustom(&rules);
	return true;
}
