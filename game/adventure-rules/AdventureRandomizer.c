#include "AdventureRandomizer.h"

#include "AdventureSession.h"
#include "AdventureValidation.h"

#include <platform/custom-tracks/native_track_library.h>

enum
{
	// Every reward position that is not the end of the adventure: 99 in the original campaign.
	ADV_RANDOMIZER_MAX_SLOTS = ADV_RULES_MAX_EVENTS * ADV_RULES_MAX_POSITIONS,
	// The game's generator needs both words of its state, which a seed fills only one of.
	ADV_RANDOMIZER_SEED_SALT = 0x493583fe,
	// The retail race tracks come before the arenas.
	ADV_RANDOMIZER_RETAIL_TRACK_COUNT = NITRO_COURT,
	// The level of a portal whose destination is still to be decided; -1 is a missing portal.
	ADV_RANDOMIZER_UNASSIGNED = -2,
};

// The battle levels with a crystal challenge.
static const int s_randomizerArenas[] = {SKULL_ROCK, RAMPAGE_RUINS, ROCKY_ROAD, NITRO_COURT};

// The order the bosses come in.
static const int s_randomizerBossHubs[LOAD_ADV_HUB_COUNT] = {
	ADV_HUB_N_SANITY_BEACH, ADV_HUB_THE_LOST_RUINS, ADV_HUB_GLACIER_PARK, ADV_HUB_CITADEL_CITY, ADV_HUB_GEM_STONE_VALLEY,
};

// Destinations to draw from, each once. Nothing needs more than the portals do, so a pool keeps
// that many of those offered to it, picked at random.
struct AdventureRandomizerPool
{
	int count;
	int offered;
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

// Every level offered has the same chance to be kept.
static void AdventureRandomizer_Offer(struct RngDeadCoedState *rng, struct AdventureRandomizerPool *pool, int level)
{
	pool->offered++;
	if (pool->count < ADV_RULES_PORTAL_COUNT)
	{
		pool->levels[pool->count++] = (int16_t)level;
		return;
	}
	const int replaced = AdventureRandomizer_Draw(rng, pool->offered);
	if (replaced < ADV_RULES_PORTAL_COUNT)
	{
		pool->levels[replaced] = (int16_t)level;
	}
}

static bool AdventureRandomizer_AllowsCustom(const struct NativeTrackMetadata *track, int customTracks)
{
	if (!NativeTrackLibrary_IsOffered(track, NATIVE_TRACK_DETECTED_ARCADE))
	{
		return false;
	}
	return customTracks == ADV_RANDOMIZER_CUSTOM_WITH_BOTS || (NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_CTR) &&
	                                                           NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_RELIC));
}

static int AdventureRandomizer_FindExcluded(const struct AdventureRandomizerExclusions *excluded, const char *identity)
{
	for (int i = 0; i < excluded->count; i++)
	{
		if (strcmp(excluded->identities[i], identity) == 0)
		{
			return i;
		}
	}
	return -1;
}

static bool AdventureRandomizer_Exclude(struct AdventureRandomizerExclusions *excluded, const char *identity)
{
	const size_t size = strlen(identity) + 1;
	char *copy = malloc(size);
	char **identities = copy != NULL ? realloc(excluded->identities, (size_t)(excluded->count + 1) * sizeof(*identities)) : NULL;
	if (identities == NULL)
	{
		free(copy);
		return false;
	}
	memcpy(copy, identity, size);
	identities[excluded->count++] = copy;
	excluded->identities = identities;
	return true;
}

void AdventureRandomizer_ToggleExcluded(struct AdventureRandomizerOptions *options, struct AdventureRandomizerTrack *row)
{
	struct AdventureRandomizerExclusions *excluded = &options->excluded;
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), row->level);
	if (track == NULL)
	{
		return;
	}
	const int found = AdventureRandomizer_FindExcluded(excluded, track->identity);
	if (found < 0)
	{
		row->excluded = AdventureRandomizer_Exclude(excluded, track->identity);
		return;
	}
	free(excluded->identities[found]);
	excluded->identities[found] = excluded->identities[--excluded->count];
	row->excluded = false;
}

static const struct NativeTrackRegistry *AdventureRandomizer_CustomRegistry(const struct AdventureRandomizerOptions *options)
{
	return options->customTracks == ADV_RANDOMIZER_CUSTOM_NONE ? NULL : NativeTrackLibrary_Current();
}

struct AdventureRandomizerTrack *AdventureRandomizer_ListCustomTracks(const struct AdventureRandomizerOptions *options, int *count)
{
	const struct NativeTrackRegistry *registry = AdventureRandomizer_CustomRegistry(options);
	const int installed = (int)NativeTrackRegistry_Count(registry);
	struct AdventureRandomizerTrack *rows = installed > 0 ? malloc((size_t)installed * sizeof(*rows)) : NULL;
	*count = 0;
	for (int level = NATIVE_TRACK_CUSTOM_ID_BASE; rows != NULL && level < NATIVE_TRACK_CUSTOM_ID_BASE + installed; level++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, level);
		if (AdventureRandomizer_AllowsCustom(track, options->customTracks))
		{
			rows[(*count)++] = (struct AdventureRandomizerTrack){
				.level = (int16_t)level, .excluded = AdventureRandomizer_FindExcluded(&options->excluded, track->identity) >= 0,
			};
		}
	}
	return rows;
}

// The menu also lists excluded tracks. Only draw from those still in the pool.
static int AdventureRandomizer_NextIncluded(const struct AdventureRandomizerOptions *options, int level)
{
	const struct NativeTrackRegistry *registry = AdventureRandomizer_CustomRegistry(options);
	const struct NativeTrackMetadata *track;
	while ((track = NativeTrackRegistry_Get(registry, level)) != NULL)
	{
		if (AdventureRandomizer_AllowsCustom(track, options->customTracks) &&
		    AdventureRandomizer_FindExcluded(&options->excluded, track->identity) < 0)
		{
			return level;
		}
		level++;
	}
	return -1;
}

// The tracks to race on, for portals, bosses and cups alike.
static struct AdventureRandomizerPool AdventureRandomizer_Tracks(struct RngDeadCoedState *rng, const struct AdventureRandomizerOptions *options)
{
	struct AdventureRandomizerPool pool = {0};
	for (int level = 0; options->retailTracks && level < ADV_RANDOMIZER_RETAIL_TRACK_COUNT; level++)
	{
		AdventureRandomizer_Offer(rng, &pool, level);
	}
	for (int level = AdventureRandomizer_NextIncluded(options, NATIVE_TRACK_CUSTOM_ID_BASE); level >= 0;
	     level = AdventureRandomizer_NextIncluded(options, level + 1))
	{
		AdventureRandomizer_Offer(rng, &pool, level);
	}
	return pool;
}

bool AdventureRandomizer_LacksTracks(const struct AdventureRandomizerOptions *options)
{
	return (options->destinations || options->cupTracks || options->bossTracks) && !options->retailTracks &&
	       AdventureRandomizer_NextIncluded(options, NATIVE_TRACK_CUSTOM_ID_BASE) < 0;
}

static int16_t AdventureRandomizer_Take(struct AdventureRandomizerPool *pool, int index)
{
	const int16_t level = pool->levels[index];
	pool->levels[index] = pool->levels[--pool->count];
	return level;
}

// Starts over from `refill` once the pool is used up.
static int16_t AdventureRandomizer_DrawTrack(struct RngDeadCoedState *rng, struct AdventureRandomizerPool *pool, const struct AdventureRandomizerPool *refill)
{
	if (pool->count == 0)
	{
		*pool = *refill;
	}
	return AdventureRandomizer_Take(pool, AdventureRandomizer_Draw(rng, pool->count));
}

static void AdventureRandomizer_ClearDestinations(struct AdventureRules *rules)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			if (portal != ADV_RULES_OXIDE_PORTAL && rules->portals[hub][portal].level >= 0)
			{
				rules->portals[hub][portal].level = ADV_RANDOMIZER_UNASSIGNED;
			}
		}
	}
}

// Gives the level a portal picked at random among the unassigned ones.
static void AdventureRandomizer_AssignAnywhere(struct RngDeadCoedState *rng, struct AdventureRules *rules, int level)
{
	struct AdventurePortal *portal;
	do
	{
		const int hub = AdventureRandomizer_Draw(rng, LOAD_ADV_HUB_COUNT);
		portal = &rules->portals[hub][AdventureRandomizer_Draw(rng, ADV_RULES_PORTAL_LOOKUP_COUNT)];
	} while (portal->level != ADV_RANDOMIZER_UNASSIGNED);
	portal->level = (int16_t)level;
}

void AdventureRandomizer_Destinations(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	const struct AdventureRandomizerPool tracks = AdventureRandomizer_Tracks(&rng, options);
	struct AdventureRandomizerPool pool = tracks;
	AdventureRandomizer_ClearDestinations(rules);

	// Ensured cups and arenas get their portals first, the others join the pool.
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		if (options->ensureCups)
		{
			AdventureRandomizer_AssignAnywhere(&rng, rules, AdventureRules_CupLevel(cup));
		}
		else
		{
			AdventureRandomizer_Offer(&rng, &pool, AdventureRules_CupLevel(cup));
		}
	}
	for (size_t i = 0; i < sizeof(s_randomizerArenas) / sizeof(s_randomizerArenas[0]); i++)
	{
		if (options->ensureArenas)
		{
			AdventureRandomizer_AssignAnywhere(&rng, rules, s_randomizerArenas[i]);
		}
		else if (options->retailTracks)
		{
			AdventureRandomizer_Offer(&rng, &pool, s_randomizerArenas[i]);
		}
	}

	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			const int assigned = rules->portals[hub][portal].level;
			if (portal != ADV_RULES_OXIDE_PORTAL && assigned != -1)
			{
				const int level = assigned == ADV_RANDOMIZER_UNASSIGNED ? AdventureRandomizer_DrawTrack(&rng, &pool, &tracks) : assigned;
				AdventureRules_SetDestination(rules, hub, portal, level, AdventureSession_TokenColor(level));
			}
		}
	}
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

static void AdventureRandomizer_BossTracks(struct RngDeadCoedState *rng, struct AdventureRules *rules, const struct AdventureRandomizerOptions *options)
{
	const struct AdventureRandomizerPool tracks = AdventureRandomizer_Tracks(rng, options);
	struct AdventureRandomizerPool pool = tracks;
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		rules->portals[hub][ADV_RULES_OXIDE_PORTAL].level = AdventureRandomizer_DrawTrack(rng, &pool, &tracks);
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
		if (options->bossCharacters)
		{
			*boss = (struct AdventureBoss){.character = (uint8_t)AdventureRules_BossCharacter(characters[hub]), .weapons = boss->weapons};
		}
		boss->weapons = options->bossWeapons ? weapons[hub] : boss->weapons;
	}
	if (options->bossTracks)
	{
		AdventureRandomizer_BossTracks(&rng, rules, options);
	}
}

// Every track again, but the ones this cup has already drawn unless there are no others.
static struct AdventureRandomizerPool AdventureRandomizer_RefillForCup(const struct AdventureRandomizerPool *tracks, const int16_t *drawn, int drawnCount)
{
	struct AdventureRandomizerPool pool = *tracks;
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
	return pool.count > 0 ? pool : *tracks;
}

void AdventureRandomizer_CupTracks(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	const struct AdventureRandomizerPool all = AdventureRandomizer_Tracks(&rng, options);
	struct AdventureRandomizerPool pool = all;
	for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
	{
		int16_t *tracks = rules->cupTracks[cup];
		for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
		{
			const struct AdventureRandomizerPool refill = AdventureRandomizer_RefillForCup(&all, tracks, race);
			tracks[race] = AdventureRandomizer_DrawTrack(&rng, &pool, &refill);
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

// The positions still to be given a reward and as many rewards to give them.
struct AdventureRandomizerFill
{
	int count;
	struct AdventureRandomizerSlot slots[ADV_RANDOMIZER_MAX_SLOTS];
	uint8_t rewards[ADV_RANDOMIZER_MAX_SLOTS];
};

static struct AdventureRandomizerFill AdventureRandomizer_TakeRewards(struct AdventureRules *rules, const struct AdventureRandomizerSlot *group, int count)
{
	struct AdventureRandomizerFill fill = {.count = count};
	for (int i = 0; i < count; i++)
	{
		uint8_t *reward = AdventureRandomizer_Reward(rules, group[i]);
		fill.slots[i] = group[i];
		fill.rewards[i] = *reward;
		*reward = ADV_REWARD_KIND_NONE;
	}
	return fill;
}

static void AdventureRandomizer_Place(struct AdventureRules *rules, struct AdventureRandomizerFill *fill, int slot, int reward)
{
	*AdventureRandomizer_Reward(rules, fill->slots[slot]) = fill->rewards[reward];
	fill->count--;
	fill->slots[slot] = fill->slots[fill->count];
	fill->rewards[reward] = fill->rewards[fill->count];
}

static bool AdventureRandomizer_CountsFor(int reward, const struct AdventureClause *clause)
{
	switch (clause->counter)
	{
	case ADV_COUNTER_TROPHIES: return reward == ADV_REWARD_KIND_TROPHY;
	case ADV_COUNTER_RELICS: return reward == ADV_REWARD_KIND_RELIC_SAPPHIRE;
	case ADV_COUNTER_KEYS: return reward == ADV_REWARD_KIND_KEY;
	case ADV_COUNTER_GEMS: return AdventureRules_GemColor(reward) >= 0;
	case ADV_COUNTER_TOKEN_COLOR: return AdventureRules_TokenColor(reward) == clause->arg;
	default: return false;
	}
}

static bool AdventureRandomizer_IsReached(const struct AdventureValidation *validation, int event)
{
	for (int i = 0; i < validation->blockCount; i++)
	{
		if (validation->blocks[i].event == event)
		{
			return false;
		}
	}
	return true;
}

// The positions left that the player can get to, by index. Returns how many.
static int AdventureRandomizer_ReachedSlots(const struct AdventureRandomizerFill *fill, const struct AdventureValidation *validation,
                                            int reached[ADV_RANDOMIZER_MAX_SLOTS])
{
	int count = 0;
	for (int i = 0; i < fill->count; i++)
	{
		if (AdventureRandomizer_IsReached(validation, fill->slots[i].event))
		{
			reached[count++] = i;
		}
	}
	return count;
}

// Puts what the block is missing within reach. False when rewards or positions are too few.
static bool AdventureRandomizer_Supply(struct RngDeadCoedState *rng, struct AdventureRules *rules, struct AdventureRandomizerFill *fill,
                                       const struct AdventureValidation *validation, const struct AdventureBlock *block)
{
	for (int missing = block->clause.amount - block->obtainable; missing > 0; missing--)
	{
		int slots[ADV_RANDOMIZER_MAX_SLOTS];
		int rewards[ADV_RANDOMIZER_MAX_SLOTS];
		const int slotCount = AdventureRandomizer_ReachedSlots(fill, validation, slots);
		int rewardCount = 0;
		for (int i = 0; i < fill->count; i++)
		{
			if (AdventureRandomizer_CountsFor(fill->rewards[i], &block->clause))
			{
				rewards[rewardCount++] = i;
			}
		}
		if (slotCount == 0 || rewardCount == 0)
		{
			return false;
		}
		AdventureRandomizer_Place(rules, fill, slots[AdventureRandomizer_Draw(rng, slotCount)], rewards[AdventureRandomizer_Draw(rng, rewardCount)]);
	}
	return true;
}

// The blocks that ask for different things: a door counts once, however much is behind it.
static int AdventureRandomizer_Needs(const struct AdventureValidation *validation, const struct AdventureBlock *needs[ADV_RULES_MAX_EVENTS])
{
	int count = 0;
	for (int i = 0; i < validation->blockCount; i++)
	{
		const struct AdventureBlock *block = &validation->blocks[i];
		bool repeated = block->clause.counter == ADV_COUNTER_EVENT_WON;
		for (int j = 0; j < count; j++)
		{
			repeated |= memcmp(&needs[j]->clause, &block->clause, sizeof(block->clause)) == 0;
		}
		if (!repeated)
		{
			needs[count++] = block;
		}
	}
	return count;
}

// Places what one of the blocks is missing, drawn among those it opens the way for. With
// `keepRoom` there must be a position left for what comes next. False when no block will do.
static bool AdventureRandomizer_Unblock(struct RngDeadCoedState *rng, struct AdventureRules *rules, struct AdventureRandomizerFill *fill, bool keepRoom)
{
	struct AdventureValidation before;
	const struct AdventureBlock *needs[ADV_RULES_MAX_EVENTS];
	AdventureValidation_Run(rules, NULL, &before);
	for (int count = AdventureRandomizer_Needs(&before, needs); count > 0;)
	{
		const int pick = AdventureRandomizer_Draw(rng, count);
		const struct AdventureBlock *block = needs[pick];
		needs[pick] = needs[--count];
		struct AdventureRules trialRules = *rules;
		struct AdventureRandomizerFill trialFill = *fill;
		if (!AdventureRandomizer_Supply(rng, &trialRules, &trialFill, &before, block))
		{
			continue;
		}
		struct AdventureValidation after;
		int reached[ADV_RANDOMIZER_MAX_SLOTS];
		AdventureValidation_Run(&trialRules, NULL, &after);
		const bool hasRoom = after.everythingReachable || AdventureRandomizer_ReachedSlots(&trialFill, &after, reached) > 0;
		if (after.unreachableCount < before.unreachableCount && (hasRoom || !keepRoom))
		{
			*rules = trialRules;
			*fill = trialFill;
			return true;
		}
	}
	return false;
}

void AdventureRandomizer_Rewards(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureRandomizerSlot group[ADV_RANDOMIZER_MAX_SLOTS];
	const int count = AdventureRandomizer_Group(&rng, rules, options, group);
	struct AdventureRandomizerFill fill = AdventureRandomizer_TakeRewards(rules, group, count);
	while (AdventureRandomizer_Unblock(&rng, rules, &fill, true) || AdventureRandomizer_Unblock(&rng, rules, &fill, false))
	{
	}
	while (fill.count > 0)
	{
		AdventureRandomizer_Place(rules, &fill, fill.count - 1, AdventureRandomizer_Draw(&rng, fill.count));
	}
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
	// What can be had without beating any boss.
	struct AdventureProgress supply;
};

static void AdventureRandomizer_InitBosses(const struct AdventureRules *rules, struct AdventureRandomizerBosses *bosses)
{
	*bosses = (struct AdventureRandomizerBosses){0};
	for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
	{
		const int boss = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, s_randomizerBossHubs[i], ADV_RULES_OXIDE_PORTAL);
		if (boss >= 0 && rules->events[boss].positionCount)
		{
			bosses->events[bosses->count++] = boss;
		}
	}
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		if (entry->kind != ADV_EVENT_BOSS && entry->kind != ADV_EVENT_FINAL_BOSS && entry->positionCount)
		{
			AdventureProgress_GrantThrough(&bosses->supply, rules, event, entry->positionCount - 1, NULL);
		}
	}
}

// What is owned and plentiful enough to rise from the first boss to the last. Returns how many.
static int AdventureRandomizer_Leads(struct RngDeadCoedState *rng, const struct AdventureRandomizerBosses *bosses, const struct AdventureProgress *sim,
                                     struct AdventureClause leads[ADV_COUNTER_COUNT])
{
	const int owned = AdventureRandomizer_Choices(rng, sim, leads);
	int count = 0;
	for (int i = 0; i < owned; i++)
	{
		if (AdventureValidation_ClauseHave(&bosses->supply, &leads[i]) >= bosses->count)
		{
			leads[count++] = leads[i];
		}
	}
	return count;
}

// The most the next boss can ask for of the leading reward.
static int AdventureRandomizer_LeadLimit(const struct AdventureRandomizerBosses *bosses, const struct AdventureProgress *sim)
{
	const struct AdventureClause *lead = &bosses->last.clauses[0];
	const int owned = AdventureValidation_ClauseHave(sim, lead);
	const int spared = AdventureValidation_ClauseHave(&bosses->supply, lead) - (bosses->count - bosses->next - 1);
	return owned < spared ? owned : spared;
}

static bool AdventureRandomizer_BossReady(struct RngDeadCoedState *rng, const struct AdventureRandomizerBosses *bosses, const struct AdventureProgress *sim,
                                          int event)
{
	if (bosses->next == bosses->count || bosses->events[bosses->next] != event)
	{
		return false;
	}
	struct AdventureClause leads[ADV_COUNTER_COUNT];
	return bosses->next == 0 ? AdventureRandomizer_Leads(rng, bosses, sim, leads) > 0
	                         : AdventureRandomizer_LeadLimit(bosses, sim) > bosses->last.clauses[0].amount;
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

// Something must be owned. A boss that came before it was ready asks for as much as it can.
static void AdventureRandomizer_BossGate(struct RngDeadCoedState *rng, const struct AdventureProgress *sim,
                                         struct AdventureRandomizerBosses *bosses, struct AdventureRequirement *gate)
{
	if (bosses->next == 0)
	{
		struct AdventureClause leads[ADV_COUNTER_COUNT];
		int count = AdventureRandomizer_Leads(rng, bosses, sim, leads);
		count = count > 0 ? count : AdventureRandomizer_Choices(rng, sim, leads);
		const struct AdventureClause drawn = leads[AdventureRandomizer_Draw(rng, count)];
		AdventureRules_AddClause(&bosses->last, drawn.counter, drawn.arg, 0);
	}
	*gate = bosses->last;
	struct AdventureClause *lead = &gate->clauses[0];
	const int previous = lead->amount;
	const int limit = AdventureRandomizer_LeadLimit(bosses, sim);
	const int high = limit > previous ? limit : AdventureValidation_ClauseHave(sim, lead);
	const bool rises = high > previous;
	lead->amount = (int16_t)AdventureRandomizer_Amount(rng, rises ? previous + 1 : previous, high);
	for (int i = 1; i < gate->clauseCount; i++)
	{
		struct AdventureClause *clause = &gate->clauses[i];
		clause->amount = (int16_t)AdventureRandomizer_Amount(rng, clause->amount, AdventureValidation_ClauseHave(sim, clause));
	}
	if (!rises || AdventureRandomizer_Draw(rng, 2))
	{
		AdventureRandomizer_AskForOneMore(rng, sim, gate);
	}
	bosses->last = *gate;
	bosses->next++;
}

// Whether the options move the requirements of a portal, or of the garage.
static bool AdventureRandomizer_IsRandomized(const struct AdventureRandomizerOptions *options, int portal)
{
	return portal == ADV_RULES_OXIDE_PORTAL ? options->bossRequirements : options->portalRequirements;
}

// Sets what the requirements are while the rewards are dealt out. Those to randomize will only ask
// for what is already owned, so they ask for nothing yet, except that bosses come one after the
// other. The others are the original ones, but trophies count from any hub.
static void AdventureRandomizer_PrepareRequirements(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			if (AdventureRandomizer_IsRandomized(options, portal))
			{
				memset(rules->portals[hub][portal].access, 0, sizeof(rules->portals[hub][portal].access));
			}
		}
	}
	for (int i = 1; options->bossRequirements && i < LOAD_ADV_HUB_COUNT; i++)
	{
		const int previous = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, s_randomizerBossHubs[i - 1], ADV_RULES_OXIDE_PORTAL);
		AdventureRules_AddClause(&rules->portals[s_randomizerBossHubs[i]][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN], ADV_COUNTER_EVENT_WON, previous, 1);
	}
	AdventureRules_CountBossTrophiesAnywhere(rules);
	for (int door = 0; options->gateRequirements && door < ADV_RULES_DOOR_COUNT; door++)
	{
		rules->doors[door].requirement = (struct AdventureRequirement){0};
	}
}

bool AdventureRandomizer_Requirements(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	const int finale = AdventureRules_FindEvent(rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
	if (finale < 0)
	{
		return false;
	}
	struct RngDeadCoedState rng = {.state0 = seed, .state1 = ADV_RANDOMIZER_SEED_SALT};
	struct AdventureProgress sim = {0};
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
	const int routes = options->gateRequirements ? sizeof(route) / sizeof(route[0]) : 0;
	for (int i = 0; i < routes; i++)
	{
		*route[i] = pending;
	}

	struct AdventureRandomizerBosses bosses = {0};
	if (options->bossRequirements)
	{
		AdventureRandomizer_InitBosses(rules, &bosses);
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
			const bool waits = options->bossRequirements && rules->events[event].kind == ADV_EVENT_BOSS && !AdventureRandomizer_BossReady(&rng, &bosses, &sim, event);
			if (event != finale && !waits && rules->events[event].positionCount && !AdventureProgress_IsGranted(&sim, event, 0) &&
			    AdventureValidation_EventOpen(rules, &sim, event))
			{
				frontier[count++] = event;
			}
		}
		if (count == 0 && next == routes)
		{
			// The requirements that stay can leave nothing to do but the next boss.
			if (bosses.next == bosses.count || !canAsk || !AdventureValidation_EventOpen(rules, &sim, bosses.events[bosses.next]))
			{
				break;
			}
			frontier[count++] = bosses.events[bosses.next];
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
		if (!AdventureRandomizer_IsRandomized(options, rules->events[frontier[pick]].portal))
		{
			AdventureProgress_GrantThrough(&sim, rules, frontier[pick], rules->events[frontier[pick]].positionCount - 1, NULL);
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
	if (options->bossRequirements && sim.totals.sapphireRelics)
	{
		AdventureRules_AddClause(AdventureRules_EditAccess(rules, finale), ADV_COUNTER_RELICS, 0, sim.totals.sapphireRelics);
	}
	return AdventureValidation_Playable(rules);
}

bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	if (AdventureRandomizer_LacksTracks(options))
	{
		return false;
	}
	struct AdventureRules rules = *AdventureSession_RetailRules();
	rules.oneLapCups = options->oneLapCups;
	if (options->destinations)
	{
		AdventureRandomizer_Destinations(&rules, options, seed);
	}
	if (options->cupTracks)
	{
		AdventureRandomizer_CupTracks(&rules, options, seed);
	}
	AdventureRandomizer_Bosses(&rules, options, seed);
	AdventureRandomizer_PrepareRequirements(&rules, options);
	AdventureRandomizer_Rewards(&rules, options, seed);
	const bool playable = AdventureValidation_LowerThresholds(&rules) && AdventureRandomizer_Requirements(&rules, options, seed);
	if (playable)
	{
		AdventureSession_BeginRandomized(&rules);
	}
	return playable;
}
