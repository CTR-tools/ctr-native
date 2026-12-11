#include "AdventureRandomizer.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

enum
{
	// Every portal that plays a track holds a track; race portals and the arenas are the most there are.
	ADV_RANDOMIZER_MAX_PORTALS = ADV_REWARD_RELIC_TRACK_COUNT + ADV_REWARD_HUB_COUNT,
	// The game's generator needs both words of its state, which a seed fills only one of.
	ADV_RANDOMIZER_SEED_SALT = 0x493583fe,
};

struct AdventureRandomizerPortal
{
	int8_t hub;
	int8_t portal;
	// The events that play this portal's track.
	int events[ADV_EVENT_KIND_COUNT];
	int eventCount;
};

struct AdventureRandomizer
{
	struct RngDeadCoedState rng;
	struct AdventureRandomizerPortal portals[ADV_RANDOMIZER_MAX_PORTALS];
	int portalCount;
	// The tracks to hand out, one per portal, tried in this order.
	int16_t tracks[ADV_RANDOMIZER_MAX_PORTALS];
	int order[ADV_RANDOMIZER_MAX_PORTALS];
	// The portal each track has gone to, or -1.
	int owner[ADV_RANDOMIZER_MAX_PORTALS];
	bool visited[ADV_RANDOMIZER_MAX_PORTALS];
};

static void AdventureRandomizer_Shuffle(struct AdventureRandomizer *randomizer, int *values, int count)
{
	for (int i = count - 1; i > 0; i--)
	{
		int j = (int)((uint32_t)RngDeadCoed(&randomizer->rng) % (uint32_t)(i + 1));
		int swapped = values[i];
		values[i] = values[j];
		values[j] = swapped;
	}
}

static bool AdventureRandomizer_PlaysTrack(const struct AdventureEvent *event)
{
	return event->level >= 0;
}

static void AdventureRandomizer_Collect(struct AdventureRandomizer *randomizer, const struct AdventureRules *rules)
{
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (!AdventureRandomizer_PlaysTrack(entry))
		{
			continue;
		}
		struct AdventureRandomizerPortal *portal = NULL;
		for (int i = 0; i < randomizer->portalCount && portal == NULL; i++)
		{
			struct AdventureRandomizerPortal *known = &randomizer->portals[i];
			portal = known->hub == entry->hub && known->portal == entry->portal ? known : NULL;
		}
		if (portal == NULL)
		{
			portal = &randomizer->portals[randomizer->portalCount];
			*portal = (struct AdventureRandomizerPortal){.hub = entry->hub, .portal = entry->portal};
			randomizer->tracks[randomizer->portalCount++] = entry->level;
		}
		portal->events[portal->eventCount++] = event;
	}
}

static bool AdventureRandomizer_TrackFits(const struct AdventureRandomizer *randomizer, const struct AdventureRules *rules, int portal, int track)
{
	const struct AdventureRandomizerPortal *entry = &randomizer->portals[portal];
	for (int i = 0; i < entry->eventCount; i++)
	{
		if (!AdventureRules_LevelFits(rules->events[entry->events[i]].kind, randomizer->tracks[track]))
		{
			return false;
		}
	}
	return true;
}

// Finds a track for the portal, moving tracks already given when that frees a fitting one.
static bool AdventureRandomizer_Place(struct AdventureRandomizer *randomizer, const struct AdventureRules *rules, int portal)
{
	for (int i = 0; i < randomizer->portalCount; i++)
	{
		const int track = randomizer->order[i];
		if (randomizer->visited[track] || !AdventureRandomizer_TrackFits(randomizer, rules, portal, track))
		{
			continue;
		}
		randomizer->visited[track] = true;
		if (randomizer->owner[track] < 0 || AdventureRandomizer_Place(randomizer, rules, randomizer->owner[track]))
		{
			randomizer->owner[track] = portal;
			return true;
		}
	}
	return false;
}

bool AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed)
{
	struct AdventureRandomizer randomizer = {.rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT}};
	AdventureRandomizer_Collect(&randomizer, rules);
	int portalOrder[ADV_RANDOMIZER_MAX_PORTALS];
	for (int i = 0; i < randomizer.portalCount; i++)
	{
		portalOrder[i] = i;
		randomizer.order[i] = i;
		randomizer.owner[i] = -1;
	}
	AdventureRandomizer_Shuffle(&randomizer, portalOrder, randomizer.portalCount);
	AdventureRandomizer_Shuffle(&randomizer, randomizer.order, randomizer.portalCount);
	for (int i = 0; i < randomizer.portalCount; i++)
	{
		memset(randomizer.visited, 0, sizeof(randomizer.visited));
		if (!AdventureRandomizer_Place(&randomizer, rules, portalOrder[i]))
		{
			return false;
		}
	}
	for (int track = 0; track < randomizer.portalCount; track++)
	{
		const struct AdventureRandomizerPortal *portal = &randomizer.portals[randomizer.owner[track]];
		for (int i = 0; i < portal->eventCount; i++)
		{
			rules->events[portal->events[i]].level = randomizer.tracks[track];
		}
	}
	return true;
}

bool AdventureRandomizer_Apply(uint32_t seed)
{
	struct AdventureRules rules = *AdventureSession_Rules();
	if (!AdventureRandomizer_Destinations(&rules, seed) || !AdventureValidation_Playable(&rules))
	{
		return false;
	}
	AdventureSession_BeginCustom(&rules);
	return true;
}
