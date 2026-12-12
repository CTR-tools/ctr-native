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

// A track that does not host an event turns a race into the crystal challenge it hosts, or
// the challenge into a race, and otherwise takes the event away. A relic-only portal has no
// trophy race to turn, so its relic race is the one that becomes the challenge.
static void AdventureRandomizer_Withdraw(struct AdventureRules *rules)
{
	for (int event = rules->eventCount - 1; event >= 0; event--)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		int level = rules->portals[entry->hub][entry->portal].level;
		if (level < 0 || AdventureRules_Hosts(entry->kind, level))
		{
			continue;
		}
		const int kind = entry->kind == ADV_EVENT_CRYSTAL_ARENA ? ADV_EVENT_TROPHY_RACE : ADV_EVENT_CRYSTAL_ARENA;
		const bool relicOnly = entry->kind == ADV_EVENT_RELIC_RACE && entry->hub == ADV_HUB_GEM_STONE_VALLEY;
		if ((entry->kind == ADV_EVENT_TROPHY_RACE || entry->kind == ADV_EVENT_CRYSTAL_ARENA || relicOnly) && AdventureRules_Hosts(kind, level))
		{
			AdventureRules_ChangeKind(rules, event, kind);
		}
		else
		{
			AdventureRules_RemoveEvent(rules, event);
		}
	}
}

static void AdventureRandomizer_Adapt(struct AdventureRules *rules)
{
	AdventureRandomizer_Withdraw(rules);
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->kind == ADV_EVENT_TROPHY_RACE)
		{
			int level = rules->portals[entry->hub][entry->portal].level;
			AdventureRules_OfferChallenges(rules, event, AdventureSession_TokenColor(level));
		}
	}
	AdventureRules_RecountPositions(rules);
}

void AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	int16_t *levels[ADV_RANDOMIZER_MAX_PORTALS];
	int count = 0;
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int i = 0; i < ADV_RULES_PORTAL_LOOKUP_COUNT; i++)
		{
			struct AdventurePortal *portal = &rules->portals[hub][i];
			if (portal->level >= 0)
			{
				levels[count++] = &portal->level;
			}
		}
	}
	for (int i = count - 1; i > 0; i--)
	{
		int j = (int)((uint32_t)RngDeadCoed(&rng) % (uint32_t)(i + 1));
		int16_t level = *levels[i];
		*levels[i] = *levels[j];
		*levels[j] = level;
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

static int AdventureRandomizer_Draw(struct RngDeadCoedState *rng, int count)
{
	return (int)(((uint64_t)(uint32_t)RngDeadCoed(rng) * (uint32_t)count) >> 32);
}

static bool AdventureRandomizer_HoldsAny(const struct AdventureRewardTotals *totals)
{
	return totals->trophies || totals->sapphireRelics || totals->goldRelics || totals->platinumRelics || totals->keys || totals->gems || totals->tokensTotal;
}

// Asks for at least `minimum` of what is owned, which must not be nothing then.
// Tokens are only asked for by color, drawn from the owned ones. The color occupies one
// candidate regardless of how many are already available.
static void AdventureRandomizer_Gate(struct RngDeadCoedState *rng, const struct AdventureProgress *sim,
                                     struct AdventureRequirement *gate, int minimum)
{
	static const int counters[] = {
		ADV_COUNTER_TROPHIES, ADV_COUNTER_RELICS, ADV_COUNTER_GOLD_RELICS, ADV_COUNTER_PLATINUM_RELICS,
		ADV_COUNTER_KEYS, ADV_COUNTER_GEMS, ADV_COUNTER_TOKEN_COLOR,
	};
	struct AdventureClause choices[ADV_COUNTER_COUNT];
	int count = 0;
	for (size_t i = 0; i < sizeof(counters) / sizeof(counters[0]); i++)
	{
		struct AdventureClause choice = {.counter = counters[i]};
		if (choice.counter == ADV_COUNTER_TOKEN_COLOR)
		{
			int colors[ADV_RULES_TOKEN_COLOR_COUNT];
			int available = 0;
			for (int color = 0; color < ADV_RULES_TOKEN_COLOR_COUNT; color++)
			{
				if (AdventureRewardTotals_TokensOfColor(&sim->totals, color))
				{
					colors[available++] = color;
				}
			}
			if (!available)
			{
				continue;
			}
			choice.arg = colors[AdventureRandomizer_Draw(rng, available)];
		}
		choice.amount = AdventureValidation_ClauseHave(sim, &choice);
		if (choice.amount > 0)
		{
			choices[count++] = choice;
		}
	}

	*gate = (struct AdventureRequirement){0};
	// Reserve room for a structural prerequisite. The portal already enforces it.
	const int limit = count < ADV_RULES_MAX_CLAUSES ? count : ADV_RULES_MAX_CLAUSES - 1;
	const int clauses = minimum + AdventureRandomizer_Draw(rng, limit + 1 - minimum);
	for (int i = 0; i < clauses; i++)
	{
		const int pick = AdventureRandomizer_Draw(rng, count);
		const struct AdventureClause choice = choices[pick];
		choices[pick] = choices[--count];
		const int amount = choice.amount - AdventureRandomizer_Draw(rng, choice.amount / 2 + 1);
		AdventureRules_AddClause(gate, choice.counter, choice.arg, amount);
	}
}

bool AdventureRandomizer_Requirements(struct AdventureRules *rules, uint32_t seed)
{
	const int finale = AdventureRules_FindEvent(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	if (finale < 0)
	{
		return false;
	}
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureProgress sim = {0};
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int pad = 0; pad < ADV_RULES_PORTAL_LOOKUP_COUNT; pad++)
		{
			struct AdventurePortal *portal = &rules->portals[hub][pad];
			for (int phase = 0; phase < ADV_ACTIVATION_COUNT; phase++)
			{
				portal->access[phase] = (struct AdventureRequirement){0};
			}
		}
	}

	// Until drawn, a route cannot supply rewards. Use the still unplayed finale
	// to keep it closed so the validator owns all route and predecessor checks.
	struct AdventureRequirement pending = {0};
	AdventureRules_AddClause(&pending, ADV_COUNTER_EVENT_WON, finale, 1);
	struct AdventureRequirement *route[] = {
		&rules->doors[ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY].requirement,
		&rules->doors[ADV_DOOR_BEACH_TO_GLACIER_PARK].requirement,
		&rules->doors[ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK].requirement,
		&rules->doors[ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY].requirement,
		&rules->doors[ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS].requirement,
	};
	const int routes = sizeof(route) / sizeof(route[0]);
	for (int i = 0; i < routes; i++)
	{
		*route[i] = pending;
	}

	int next = 0;
	for (;;)
	{
		int frontier[ADV_RULES_MAX_EVENTS];
		int count = 0;
		// Doors and bosses wait until there is something to ask for.
		const bool canAsk = AdventureRandomizer_HoldsAny(&sim.totals);
		for (int event = 0; event < rules->eventCount; event++)
		{
			const bool canGate = event != finale && (canAsk || rules->events[event].kind != ADV_EVENT_BOSS);
			if (canGate && rules->events[event].positionCount && !AdventureProgress_IsGranted(&sim, event, 0) &&
			    AdventureValidation_EventOpen(rules, &sim, event))
			{
				frontier[count++] = event;
			}
		}
		if (count == 0 && next == routes)
		{
			break;
		}
		if (count == 0 && !canAsk)
		{
			return false;
		}
		const int pick = AdventureRandomizer_Draw(&rng, count + (canAsk && next < routes));
		if (pick == count)
		{
			AdventureRandomizer_Gate(&rng, &sim, route[next++], 1);
			continue;
		}
		// Commit one activation. CTR and relic share the exact same gate and
		// must never finance their own requirements.
		struct AdventureRequirement *gate = AdventureRules_EditAccess(rules, frontier[pick]);
		AdventureRandomizer_Gate(&rng, &sim, gate, rules->events[frontier[pick]].kind == ADV_EVENT_BOSS);
		for (int i = 0; i < count; i++)
		{
			const int event = frontier[i];
			if (AdventureRules_Access(rules, event) == gate)
			{
				AdventureProgress_GrantThrough(&sim, rules, event, rules->events[event].positionCount - 1, NULL);
			}
		}
	}
	// A shuffle can remove relic positions. Ask only for the available set.
	if (sim.totals.sapphireRelics)
	{
		AdventureRules_AddClause(AdventureRules_EditAccess(rules, finale), ADV_COUNTER_RELICS, 0, sim.totals.sapphireRelics);
	}
	return AdventureValidation_Playable(rules);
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
		if (options->requirements)
		{
			if (!AdventureRandomizer_Requirements(&rules, seed))
			{
				return false;
			}
			AdventureSession_BeginCustom(&rules);
			return true;
		}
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
