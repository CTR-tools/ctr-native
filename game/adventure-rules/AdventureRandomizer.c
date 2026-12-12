#include "AdventureRandomizer.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

enum
{
	// Every reward position that is not the end of the adventure: 99 in the original campaign.
	ADV_RANDOMIZER_MAX_SLOTS = ADV_RULES_MAX_EVENTS * ADV_RULES_MAX_POSITIONS,
	// The game's generator needs both words of its state, which a seed fills only one of.
	ADV_RANDOMIZER_SEED_SALT = 0x493583fe,
};

// Destinations to draw from, each once.
struct AdventureRandomizerPool
{
	int count;
	int16_t levels[ADV_RULES_PORTAL_COUNT];
};

struct AdventureRandomizerSlot
{
	int event;
	int position;
};

static int AdventureRandomizer_Draw(struct RngDeadCoedState *rng, int count)
{
	return (int)(((uint64_t)(uint32_t)RngDeadCoed(rng) * (uint32_t)count) >> 32);
}

static bool AdventureRandomizer_HasDestination(const struct AdventureRules *rules, int hub, int portal)
{
	return portal != ADV_RULES_OXIDE_PORTAL && rules->portals[hub][portal].level >= 0;
}

// What an adventure can play: the tracks, arenas and gem cups of the portals, garages aside.
// Bosses and the races of the cups take only the tracks that are raced on.
static struct AdventureRandomizerPool AdventureRandomizer_Pool(const struct AdventureRules *rules, bool racesOnly)
{
	struct AdventureRandomizerPool pool = {0};
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int i = 0; i < ADV_RULES_PORTAL_LOOKUP_COUNT; i++)
		{
			const int16_t level = rules->portals[hub][i].level;
			if (AdventureRandomizer_HasDestination(rules, hub, i) && (!racesOnly || AdventureRules_Hosts(ADV_EVENT_TROPHY_RACE, level)))
			{
				pool.levels[pool.count++] = level;
			}
		}
	}
	return pool;
}

static int16_t AdventureRandomizer_Take(struct AdventureRandomizerPool *pool, int index)
{
	const int16_t level = pool->levels[index];
	pool->levels[index] = pool->levels[--pool->count];
	return level;
}

static int16_t AdventureRandomizer_DrawTrack(struct RngDeadCoedState *rng, struct AdventureRandomizerPool *pool)
{
	return AdventureRandomizer_Take(pool, AdventureRandomizer_Draw(rng, pool->count));
}

// The event that opens a portal with this destination.
static int AdventureRandomizer_OpeningKind(int level)
{
	if (AdventureRules_Hosts(ADV_EVENT_GEM_CUP, level))
	{
		return ADV_EVENT_GEM_CUP;
	}
	return AdventureRules_Hosts(ADV_EVENT_CRYSTAL_ARENA, level) ? ADV_EVENT_CRYSTAL_ARENA : ADV_EVENT_TROPHY_RACE;
}

// A destination that does not host the event opening a portal turns it into the one it does
// host, and takes the portal's other events away. A relic-only portal has no trophy race to
// turn, so its relic race is the one that becomes the challenge or the cup.
static void AdventureRandomizer_Withdraw(struct AdventureRules *rules)
{
	for (int event = rules->eventCount - 1; event >= 0; event--)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		int level = rules->portals[entry->hub][entry->portal].level;
		const bool hosted = level < 0 || AdventureRules_Hosts(entry->kind, level);
		const bool relicOnly = entry->kind == ADV_EVENT_RELIC_RACE && entry->hub == ADV_HUB_GEM_STONE_VALLEY;
		const bool opening = entry->kind == ADV_EVENT_TROPHY_RACE || entry->kind == ADV_EVENT_CRYSTAL_ARENA || entry->kind == ADV_EVENT_GEM_CUP;
		if (opening || (relicOnly && !hosted))
		{
			// A cup that only changes portal still brings its own gem.
			AdventureRules_ChangeKind(rules, event, AdventureRandomizer_OpeningKind(level));
		}
		else if (!hosted)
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
	struct AdventureRandomizerPool pool = AdventureRandomizer_Pool(rules, false);
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int i = 0; i < ADV_RULES_PORTAL_LOOKUP_COUNT; i++)
		{
			if (AdventureRandomizer_HasDestination(rules, hub, i))
			{
				rules->portals[hub][i].level = AdventureRandomizer_DrawTrack(&rng, &pool);
			}
		}
	}
	AdventureRandomizer_Adapt(rules);
}

// A permutation of the original bosses, by hub.
static void AdventureRandomizer_ShuffleBosses(struct RngDeadCoedState *rng, uint8_t bosses[LOAD_ADV_HUB_COUNT])
{
	for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
	{
		const int drawn = AdventureRandomizer_Draw(rng, i + 1);
		bosses[i] = bosses[drawn];
		bosses[drawn] = (uint8_t)i;
	}
}

static void AdventureRandomizer_BossTracks(struct RngDeadCoedState *rng, struct AdventureRules *rules)
{
	struct AdventureRandomizerPool pool = AdventureRandomizer_Pool(rules, true);
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		rules->portals[hub][ADV_RULES_OXIDE_PORTAL].level = AdventureRandomizer_DrawTrack(rng, &pool);
	}
}

void AdventureRandomizer_Bosses(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	uint8_t characters[LOAD_ADV_HUB_COUNT] = {0};
	uint8_t weapons[LOAD_ADV_HUB_COUNT] = {0};
	AdventureRandomizer_ShuffleBosses(&rng, characters);
	AdventureRandomizer_ShuffleBosses(&rng, weapons);
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		struct AdventureBoss *boss = &rules->bosses[hub];
		boss->character = options->bossCharacters ? characters[hub] : boss->character;
		boss->weapons = options->bossWeapons ? weapons[hub] : boss->weapons;
	}
	if (options->bossTracks)
	{
		AdventureRandomizer_BossTracks(&rng, rules);
	}
}

// Every race track again, but the ones this cup has already drawn.
static struct AdventureRandomizerPool AdventureRandomizer_RefillForCup(const struct AdventureRules *rules, const int16_t *drawn, int drawnCount)
{
	struct AdventureRandomizerPool pool = AdventureRandomizer_Pool(rules, true);
	for (int i = pool.count - 1; i >= 0; i--)
	{
		for (int race = 0; race < drawnCount; race++)
		{
			if (pool.levels[i] == drawn[race])
			{
				AdventureRandomizer_Take(&pool, i);
				break;
			}
		}
	}
	return pool;
}

void AdventureRandomizer_CupTracks(struct AdventureRules *rules, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureRandomizerPool pool = AdventureRandomizer_Pool(rules, true);
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		int16_t *tracks = rules->cupTracks[cup];
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			if (pool.count == 0)
			{
				pool = AdventureRandomizer_RefillForCup(rules, tracks, race);
			}
			tracks[race] = AdventureRandomizer_DrawTrack(&rng, &pool);
		}
	}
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

static bool AdventureRandomizer_HoldsAny(const struct AdventureRewardTotals *totals)
{
	return totals->trophies || totals->sapphireRelics || totals->goldRelics || totals->platinumRelics || totals->keys || totals->gems || totals->tokensTotal;
}

// Everything owned that a gate can ask for, with the owned amounts. Returns how many.
// Tokens are only asked for by color, drawn from the owned ones. The color occupies one
// candidate regardless of how many are already available.
static int AdventureRandomizer_Choices(struct RngDeadCoedState *rng, const struct AdventureProgress *sim,
                                       struct AdventureClause choices[ADV_COUNTER_COUNT])
{
	static const int counters[] = {
		ADV_COUNTER_TROPHIES, ADV_COUNTER_RELICS, ADV_COUNTER_GOLD_RELICS, ADV_COUNTER_PLATINUM_RELICS,
		ADV_COUNTER_KEYS, ADV_COUNTER_GEMS, ADV_COUNTER_TOKEN_COLOR,
	};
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
	return count;
}

// An amount from `low` to `high`, and at least about half of `high`.
static int AdventureRandomizer_Amount(struct RngDeadCoedState *rng, int low, int high)
{
	const int spread = high / 2 < high - low ? high / 2 : high - low;
	return high - AdventureRandomizer_Draw(rng, spread + 1);
}

// Asks for at least `minimum` of what is owned, which must not be nothing then.
static void AdventureRandomizer_Gate(struct RngDeadCoedState *rng, const struct AdventureProgress *sim,
                                     struct AdventureRequirement *gate, int minimum)
{
	struct AdventureClause choices[ADV_COUNTER_COUNT];
	int count = AdventureRandomizer_Choices(rng, sim, choices);
	*gate = (struct AdventureRequirement){0};
	// Reserve room for a structural prerequisite. The portal already enforces it.
	const int limit = count < ADV_RULES_MAX_CLAUSES ? count : ADV_RULES_MAX_CLAUSES - 1;
	const int clauses = minimum + AdventureRandomizer_Draw(rng, limit + 1 - minimum);
	for (int i = 0; i < clauses; i++)
	{
		const int pick = AdventureRandomizer_Draw(rng, count);
		const struct AdventureClause choice = choices[pick];
		choices[pick] = choices[--count];
		AdventureRules_AddClause(gate, choice.counter, choice.arg, AdventureRandomizer_Amount(rng, 1, choice.amount));
	}
}

// Bosses in the order of their hubs, each asking for all the previous one did and more. The
// first clause leads: it always rises, and leaves enough for the bosses still to come.
struct AdventureRandomizerBosses
{
	int events[LOAD_ADV_HUB_COUNT];
	int count;
	int next;
	struct AdventureRequirement last;
	// How much of the leading reward can be had without beating any boss.
	int leadSupply;
};

// False when no reward is plentiful enough to rise from the first boss to the last.
static bool AdventureRandomizer_InitBosses(struct RngDeadCoedState *rng, const struct AdventureRules *rules, struct AdventureRandomizerBosses *bosses)
{
	static const int hubs[LOAD_ADV_HUB_COUNT] = {
		ADV_HUB_N_SANITY_BEACH, ADV_HUB_THE_LOST_RUINS, ADV_HUB_GLACIER_PARK, ADV_HUB_CITADEL_CITY, ADV_HUB_GEM_STONE_VALLEY,
	};
	*bosses = (struct AdventureRandomizerBosses){0};
	for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
	{
		const int boss = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, hubs[i], ADV_RULES_OXIDE_PORTAL);
		if (boss >= 0 && rules->events[boss].positionCount)
		{
			bosses->events[bosses->count++] = boss;
		}
	}
	struct AdventureProgress supply = {0};
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->kind != ADV_EVENT_BOSS && entry->kind != ADV_EVENT_FINAL_BOSS && entry->positionCount)
		{
			AdventureProgress_GrantThrough(&supply, rules, event, entry->positionCount - 1, NULL);
		}
	}
	struct AdventureClause choices[ADV_COUNTER_COUNT];
	const int count = AdventureRandomizer_Choices(rng, &supply, choices);
	int leads = 0;
	for (int i = 0; i < count; i++)
	{
		if (choices[i].amount >= bosses->count)
		{
			choices[leads++] = choices[i];
		}
	}
	if (leads == 0)
	{
		return false;
	}
	const struct AdventureClause lead = choices[AdventureRandomizer_Draw(rng, leads)];
	bosses->leadSupply = lead.amount;
	return AdventureRules_AddClause(&bosses->last, lead.counter, lead.arg, 0);
}

// The most the next boss can ask for of the leading reward.
static int AdventureRandomizer_LeadLimit(const struct AdventureRandomizerBosses *bosses, const struct AdventureProgress *sim)
{
	const int owned = AdventureValidation_ClauseHave(sim, &bosses->last.clauses[0]);
	const int spared = bosses->leadSupply - (bosses->count - bosses->next - 1);
	return owned < spared ? owned : spared;
}

static bool AdventureRandomizer_BossReady(const struct AdventureRandomizerBosses *bosses, const struct AdventureProgress *sim, int event)
{
	return bosses->next < bosses->count && bosses->events[bosses->next] == event &&
	       AdventureRandomizer_LeadLimit(bosses, sim) > bosses->last.clauses[0].amount;
}

static bool AdventureRandomizer_AsksFor(const struct AdventureRequirement *gate, int counter)
{
	for (int i = 0; i < gate->clauseCount; i++)
	{
		if (gate->clauses[i].counter == counter)
		{
			return true;
		}
	}
	return false;
}

// Asks for something the gate does not yet, if there is room and anything else is owned.
static void AdventureRandomizer_AskForOneMore(struct RngDeadCoedState *rng, const struct AdventureProgress *sim, struct AdventureRequirement *gate)
{
	struct AdventureClause choices[ADV_COUNTER_COUNT];
	const int count = AdventureRandomizer_Choices(rng, sim, choices);
	int others = 0;
	for (int i = 0; i < count; i++)
	{
		if (!AdventureRandomizer_AsksFor(gate, choices[i].counter))
		{
			choices[others++] = choices[i];
		}
	}
	if (others > 0 && gate->clauseCount < ADV_RULES_MAX_CLAUSES - 1)
	{
		const struct AdventureClause choice = choices[AdventureRandomizer_Draw(rng, others)];
		AdventureRules_AddClause(gate, choice.counter, choice.arg, AdventureRandomizer_Amount(rng, 1, choice.amount));
	}
}

static void AdventureRandomizer_BossGate(struct RngDeadCoedState *rng, const struct AdventureProgress *sim,
                                         struct AdventureRandomizerBosses *bosses, struct AdventureRequirement *gate)
{
	*gate = bosses->last;
	struct AdventureClause *lead = &gate->clauses[0];
	lead->amount = (int16_t)AdventureRandomizer_Amount(rng, lead->amount + 1, AdventureRandomizer_LeadLimit(bosses, sim));
	for (int i = 1; i < gate->clauseCount; i++)
	{
		struct AdventureClause *clause = &gate->clauses[i];
		clause->amount = (int16_t)AdventureRandomizer_Amount(rng, clause->amount, AdventureValidation_ClauseHave(sim, clause));
	}
	if (AdventureRandomizer_Draw(rng, 2))
	{
		AdventureRandomizer_AskForOneMore(rng, sim, gate);
	}
	bosses->last = *gate;
	bosses->next++;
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

	struct AdventureRandomizerBosses bosses;
	if (!AdventureRandomizer_InitBosses(&rng, rules, &bosses))
	{
		return false;
	}
	int next = 0;
	for (;;)
	{
		int frontier[ADV_RULES_MAX_EVENTS];
		int count = 0;
		// Doors wait until there is something to ask for, bosses until they can ask for more.
		const bool canAsk = AdventureRandomizer_HoldsAny(&sim.totals);
		for (int event = 0; event < rules->eventCount; event++)
		{
			const bool canGate = event != finale && (rules->events[event].kind != ADV_EVENT_BOSS || AdventureRandomizer_BossReady(&bosses, &sim, event));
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
		if (rules->events[frontier[pick]].kind == ADV_EVENT_BOSS)
		{
			AdventureRandomizer_BossGate(&rng, &sim, &bosses, gate);
		}
		else
		{
			AdventureRandomizer_Gate(&rng, &sim, gate, 0);
		}
		for (int i = 0; i < count; i++)
		{
			const int event = frontier[i];
			if (AdventureRules_Access(rules, event) == gate)
			{
				AdventureProgress_GrantThrough(&sim, rules, event, rules->events[event].positionCount - 1, NULL);
			}
		}
	}
	if (bosses.next < bosses.count)
	{
		return false;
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
	struct AdventureRules rules = *AdventureSession_RetailRules();
	if (options->destinations)
	{
		AdventureRandomizer_Destinations(&rules, seed);
	}
	if (options->cupTracks)
	{
		AdventureRandomizer_CupTracks(&rules, seed);
	}
	AdventureRandomizer_Bosses(&rules, options, seed);
	AdventureRandomizer_Rewards(&rules, options, seed);
	const bool playable = options->requirements ? AdventureRandomizer_Requirements(&rules, seed) : AdventureValidation_LowerThresholds(&rules);
	if (playable)
	{
		AdventureSession_BeginCustom(&rules);
	}
	return playable;
}
