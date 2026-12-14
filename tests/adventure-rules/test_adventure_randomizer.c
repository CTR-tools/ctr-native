#include <shared/ctr_test.h>
#include <string.h>
#include "retail_fixture.h"
#include <common.h>
#include <game/MixRNG/RngDeadCoed.c>
#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>

// Stand-ins for the session, which Apply reaches through the active rules.
static struct AdventureRules s_active;
static int s_begun;

static struct AdventureRules s_retail;
static const struct RetailFixture *s_fixture;

int AdventureSession_TokenColor(int level)
{
	return s_fixture->source.tokenColorByLevel[level];
}

const struct AdventureRules *AdventureSession_RetailRules(void)
{
	return &s_retail;
}

void AdventureSession_BeginRandomized(const struct AdventureRules *rules)
{
	s_active = *rules;
	s_begun++;
}

static const char *s_disabledTrack = "";
int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track) { return strcmp(track->identity, s_disabledTrack) != 0; }

#include <game/adventure-rules/AdventureRandomizer.c>

static bool IsArena(int level)
{
	return level >= NITRO_COURT && level <= LAB_BASEMENT;
}

#define ALL_REQUIREMENTS .portalRequirements = true, .bossRequirements = true, .gateRequirements = true
#define RETAIL_POOL .retailTracks = true, .ensureCups = true, .ensureArenas = true
static const struct AdventureRandomizerOptions destinationsOnly = {RETAIL_POOL, .destinations = true};

// Keeps the original requirements as far as they can be met.
static bool Fit(struct AdventureRules *rules)
{
	const struct AdventureRandomizerOptions keepRequirements = {0};
	AdventureRandomizer_PrepareRequirements(rules, &keepRequirements);
	return AdventureValidation_LowerThresholds(rules);
}

static int Count(const struct AdventureRules *rules, int rewardKind)
{
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < rules->events[event].positionCount; position++)
		{
			count += rules->events[event].positions[position] == rewardKind;
		}
	}
	return count;
}

static bool KeepsKeys(const struct AdventureRequirement *requirement, const struct AdventureRequirement *original)
{
	for (int i = 0; i < original->clauseCount; i++)
	{
		if (original->clauses[i].counter == ADV_COUNTER_KEYS && memcmp(&requirement->clauses[i], &original->clauses[i], sizeof(original->clauses[i])) != 0)
		{
			return false;
		}
	}
	return true;
}

static bool KeepsKeyClauses(const struct AdventureRules *rules, const struct AdventureRules *original)
{
	bool kept = true;
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		kept &= KeepsKeys(&rules->doors[door].requirement, &original->doors[door].requirement);
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			for (int phase = 0; phase < ADV_ACTIVATION_COUNT; phase++)
			{
				kept &= KeepsKeys(&rules->portals[hub][portal].access[phase], &original->portals[hub][portal].access[phase]);
			}
		}
	}
	return kept;
}

// The trophies of the hubs up to a boss's own. The portal that held its arena opens with the boss's key.
static int TrophiesUpTo(const struct AdventureRules *rules, int hub)
{
	int trophies = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		const struct AdventureEvent *entry = &rules->events[event];
		const bool before = entry->hub >= ADV_HUB_N_SANITY_BEACH && (entry->hub < hub || (entry->hub == hub && entry->portal != ADV_RULES_ARENA_PORTAL));
		trophies += before && entry->kind == ADV_EVENT_TROPHY_RACE;
	}
	return trophies;
}

static bool BossesAskForTrophiesSoFar(const struct AdventureRules *rules)
{
	int last = 0;
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		const int boss = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL);
		const struct AdventureClause *clause = &AdventureRules_Access(rules, boss)->clauses[0];
		const int trophies = TrophiesUpTo(rules, hub);
		if (trophies == 0 ? clause->amount == 0 : clause->counter != ADV_COUNTER_TROPHIES || clause->amount < trophies || clause->amount < last)
		{
			return false;
		}
		last = trophies == 0 ? 0 : clause->amount;
	}
	return true;
}

static int KeysOnBosses(const struct AdventureRules *rules)
{
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		for (int position = 0; position < rules->events[event].positionCount; position++)
		{
			count += rules->events[event].kind == ADV_EVENT_BOSS && rules->events[event].positions[position] == ADV_REWARD_KIND_KEY;
		}
	}
	return count;
}

static bool AsksForSomething(const struct AdventureRequirement *requirement)
{
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		if (requirement->clauses[i].amount > 0)
		{
			return true;
		}
	}
	return false;
}

// Doors and bosses that would open without asking for anything.
static int FreeOpenings(const struct AdventureRules *rules)
{
	int count = 0;
	for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
	{
		count += !AsksForSomething(&rules->doors[door].requirement);
	}
	for (int event = 0; event < rules->eventCount; event++)
	{
		const int kind = rules->events[event].kind;
		count += (kind == ADV_EVENT_BOSS || kind == ADV_EVENT_FINAL_BOSS) && !AsksForSomething(AdventureRules_Access(rules, event));
	}
	return count;
}

// Whether a requirement asks for all that another does, and for more of something.
static bool AsksForMore(const struct AdventureRequirement *harder, const struct AdventureRequirement *easier)
{
	bool more = harder->clauseCount > easier->clauseCount;
	for (int i = 0; i < easier->clauseCount; i++)
	{
		const struct AdventureClause *clause = &easier->clauses[i];
		int amount = 0;
		for (int j = 0; j < harder->clauseCount; j++)
		{
			const struct AdventureClause *other = &harder->clauses[j];
			amount = other->counter == clause->counter && other->arg == clause->arg ? other->amount : amount;
		}
		if (amount < clause->amount)
		{
			return false;
		}
		more |= amount > clause->amount;
	}
	return more;
}

static int BossesNotRising(const struct AdventureRules *rules)
{
	static const int hubs[LOAD_ADV_HUB_COUNT] = {ADV_HUB_N_SANITY_BEACH, ADV_HUB_THE_LOST_RUINS, ADV_HUB_GLACIER_PARK, ADV_HUB_CITADEL_CITY, ADV_HUB_GEM_STONE_VALLEY};
	int count = 0;
	for (int i = 1; i < LOAD_ADV_HUB_COUNT; i++)
	{
		const int boss = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, hubs[i], ADV_RULES_OXIDE_PORTAL);
		const int before = AdventureRules_FindEvent(rules, ADV_EVENT_BOSS, hubs[i - 1], ADV_RULES_OXIDE_PORTAL);
		count += !AsksForMore(AdventureRules_Access(rules, boss), AdventureRules_Access(rules, before));
	}
	return count;
}

static bool CheckGate(const struct AdventureRequirement *gate, bool seen[ADV_COUNTER_COUNT])
{
	if (gate->clauseCount >= ADV_RULES_MAX_CLAUSES)
	{
		return false;
	}
	bool used[ADV_COUNTER_COUNT] = {0};
	for (int i = 0; i < gate->clauseCount; i++)
	{
		const struct AdventureClause *clause = &gate->clauses[i];
		const int counter = clause->counter;
		if (counter >= ADV_COUNTER_COUNT || counter == ADV_COUNTER_HUB_TROPHIES || counter == ADV_COUNTER_EVENT_WON ||
		    used[counter] || clause->amount <= 0)
		{
			return false;
		}
		used[counter] = true;
		seen[counter] = true;
	}
	return true;
}

static void TestRequirements(const struct AdventureRules *original)
{
	CTR_TEST_SECTION("Generated progression");
	s_retail = *original;
	const struct AdventureRandomizerOptions all = {RETAIL_POOL, ALL_REQUIREMENTS, .destinations = true, .rewards = true, .keys = true};
	bool seen[ADV_COUNTER_COUNT] = {0};
	int invalid = 0, changed = 0, blocked = 0, badFinales = 0, freeOpenings = 0, notRising = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		struct AdventureRules rules = *original;
		AdventureRandomizer_Destinations(&rules, &destinationsOnly, seed);
		AdventureRandomizer_PrepareRequirements(&rules, &all);
		AdventureRandomizer_Rewards(&rules, &all, seed);
		blocked += !AdventureRandomizer_Requirements(&rules, &all, seed) || !AdventureValidation_Playable(&rules);
		changed += !AdventureRandomizer_Apply(&all, seed) || memcmp(&rules, &s_active, sizeof(rules)) != 0;
		const int finale = AdventureRules_FindEvent(&rules, ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
		const struct AdventureRequirement *last = AdventureRules_Access(&rules, finale);
		badFinales += last->clauseCount != 1 || last->clauses[0].counter != ADV_COUNTER_RELICS ||
		              last->clauses[0].amount != Count(&rules, ADV_REWARD_KIND_RELIC_SAPPHIRE);
		for (int door = 0; door < ADV_RULES_DOOR_COUNT; door++)
		{
			invalid += !CheckGate(&rules.doors[door].requirement, seen);
		}
		freeOpenings += FreeOpenings(&rules);
		notRising += BossesNotRising(&rules);
		struct AdventureProgress full = {0};
		for (int event = 0; event < rules.eventCount; event++)
		{
			invalid += !CheckGate(AdventureRules_Access(&rules, event), seen);
			AdventureProgress_GrantThrough(&full, &rules, event, rules.events[event].positionCount - 1, NULL);
		}
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			const int prior = AdventureRules_Predecessor(&rules.portals[entry->hub][entry->portal], entry->kind);
			if (prior >= 0)
			{
				full.granted[prior][0] = false;
				invalid += AdventureValidation_EventOpen(&rules, &full, event);
				full.granted[prior][0] = true;
			}
		}
	}
	CTR_TEST_CHECK_EQ(blocked, 0, "all 1000 seeds work without repairs");
	CTR_TEST_CHECK_EQ(changed, 0, "Apply uses the exact three phases with the supplied seed");
	CTR_TEST_CHECK_EQ(invalid, 0, "distinct positive collectible gates retain structural prerequisites");
	CTR_TEST_CHECK_EQ(badFinales, 0, "the rematch requires every obtainable sapphire");
	CTR_TEST_CHECK_EQ(freeOpenings, 0, "every door and boss asks for something");
	CTR_TEST_CHECK_EQ(notRising, 0, "every boss asks for more than the one before");
	CTR_TEST_CHECK(seen[ADV_COUNTER_TOKEN_COLOR] && seen[ADV_COUNTER_GOLD_RELICS] &&
	               seen[ADV_COUNTER_PLATINUM_RELICS], "colors and individual relic grades participate");
	CTR_TEST_CHECK(!seen[ADV_COUNTER_TOKENS], "tokens are only asked for by color");
	const struct AdventureRandomizerOptions only = {RETAIL_POOL, ALL_REQUIREMENTS};
	CTR_TEST_CHECK(AdventureRandomizer_Apply(&only, 42) && memcmp(original->events, s_active.events, sizeof(original->events)) == 0 &&
	               memcmp(original, &s_active, sizeof(s_active)) != 0, "requirements can be shuffled alone");
	int failed = 0;
	notRising = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		failed += !AdventureRandomizer_Apply(&only, seed);
		notRising += BossesNotRising(&s_active);
	}
	CTR_TEST_CHECK(failed == 0 && notRising == 0, "and the bosses still rise with the original rewards");
}

// Whether a kept requirement asks for less than originally although the adventure has enough to give.
static bool IsLowered(const struct AdventureRequirement *kept, const struct AdventureRequirement *active, const struct AdventureProgress *full)
{
	return AdventureValidation_RequirementSatisfied(&s_active, full, kept) && memcmp(kept, active, sizeof(*kept)) != 0;
}

static int NeedlesslyLowered(const struct AdventureRandomizerOptions *options)
{
	struct AdventureRules kept = s_retail;
	struct AdventureProgress full = {0};
	AdventureRandomizer_PrepareRequirements(&kept, options);
	for (int event = 0; event < s_active.eventCount; event++)
	{
		AdventureProgress_GrantThrough(&full, &s_active, event, s_active.events[event].positionCount - 1, NULL);
	}
	int count = 0;
	for (int door = 0; !options->gateRequirements && door < ADV_RULES_DOOR_COUNT; door++)
	{
		count += IsLowered(&kept.doors[door].requirement, &s_active.doors[door].requirement, &full);
	}
	for (int event = 0; event < s_active.eventCount; event++)
	{
		const struct AdventureEvent *entry = &s_active.events[event];
		const int phase = AdventureRules_Activation(&s_active.portals[entry->hub][entry->portal], entry->kind);
		count += !AdventureRandomizer_IsRandomized(options, entry->portal) &&
		         IsLowered(&kept.portals[entry->hub][entry->portal].access[phase], AdventureRules_Access(&s_active, event), &full);
	}
	return count;
}

static void TestKeptRequirements(const struct AdventureRules *original)
{
	CTR_TEST_SECTION("Requirements that stay");
	s_retail = *original;
	int failed = 0, freeOpenings = 0, lowered = 0, loweredElsewhere = 0;
	for (int combination = 0; combination < 1 << 6; combination++)
	{
		const struct AdventureRandomizerOptions some = {RETAIL_POOL,
			.portalRequirements = combination & 1, .bossRequirements = combination & 2, .gateRequirements = combination & 4,
			.rewards = combination & 8, .keys = combination & 16, .destinations = combination & 32};
		for (uint32_t seed = 0; seed < 100; seed++)
		{
			failed += !AdventureRandomizer_Apply(&some, seed) || !AdventureValidation_Playable(&s_active);
			freeOpenings += FreeOpenings(&s_active);
			const bool isLowered = NeedlesslyLowered(&some) > 0;
			lowered += some.rewards && !some.destinations && isLowered;
			loweredElsewhere += some.rewards && some.destinations && isLowered;
		}
	}
	CTR_TEST_CHECK_EQ(failed, 0, "any mix of kept and randomized requirements is completable");
	CTR_TEST_CHECK_EQ(freeOpenings, 0, "with every door and boss asking for something");
	CTR_TEST_CHECK_EQ(lowered, 0, "the rewards are dealt out around the requirements that stay");
	CTR_TEST_CHECK(loweredElsewhere < 16, "and 99 times in 100 wherever the portals lead, if there are enough rewards");

	// What the menu starts from keeps the gates.
	const struct AdventureRandomizerOptions usual = {RETAIL_POOL, .portalRequirements = true, .bossRequirements = true, .rewards = true, .keys = true, .destinations = true};
	int notRising = 0, otherGates = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		failed += !AdventureRandomizer_Apply(&usual, seed);
		notRising += BossesNotRising(&s_active) > 0;
		otherGates += memcmp(s_active.doors, original->doors, sizeof(original->doors)) != 0;
	}
	CTR_TEST_CHECK(failed == 0 && otherGates == 0, "the original gates stay with everything else randomized");
	CTR_TEST_CHECK_EQ(notRising, 0, "and the bosses still rise");
}

// Whether every original boss appears once.
static bool IsPermutation(const uint8_t bosses[LOAD_ADV_HUB_COUNT])
{
	bool seen[LOAD_ADV_HUB_COUNT] = {0};
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		if (bosses[hub] >= LOAD_ADV_HUB_COUNT || seen[bosses[hub]])
		{
			return false;
		}
		seen[bosses[hub]] = true;
	}
	return true;
}

static void TestBosses(const struct AdventureRules *original)
{
	CTR_TEST_SECTION("Bosses");
	s_retail = *original;
	int failed = 0, notDealt = 0, unsuited = 0, repeated = 0, leaked = 0;
	int charactersMoved = 0, weaponsMoved = 0, apart = 0;
	bool raced[GEM_STONE_VALLEY] = {0};
	for (int combination = 1; combination < 1 << 4; combination++)
	{
		const struct AdventureRandomizerOptions some = {RETAIL_POOL,
			.bossCharacters = combination & 1, .bossWeapons = combination & 2, .bossTracks = combination & 4, .destinations = combination & 8};
		for (uint32_t seed = 0; seed < 200; seed++)
		{
			failed += !AdventureRandomizer_Apply(&some, seed);
			uint8_t characters[LOAD_ADV_HUB_COUNT];
			uint8_t weapons[LOAD_ADV_HUB_COUNT];
			bool used[GEM_STONE_VALLEY] = {0};
			for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
			{
				characters[hub] = (uint8_t)AdventureRules_OriginalBoss(&s_active.bosses[hub]);
				weapons[hub] = s_active.bosses[hub].weapons;
				const int track = s_active.portals[hub][ADV_RULES_OXIDE_PORTAL].level;
				if (!AdventureRules_Hosts(ADV_EVENT_BOSS, track))
				{
					unsuited++;
					continue;
				}
				repeated += used[track];
				used[track] = raced[track] = true;
				leaked += !some.bossTracks && track != original->portals[hub][ADV_RULES_OXIDE_PORTAL].level;
				leaked += !some.bossCharacters && characters[hub] != hub;
				leaked += !some.bossWeapons && weapons[hub] != hub;
				charactersMoved += characters[hub] != hub;
				weaponsMoved += weapons[hub] != hub;
				apart += some.bossCharacters && some.bossWeapons && characters[hub] != weapons[hub];
			}
			notDealt += !IsPermutation(characters) || !IsPermutation(weapons);
		}
	}
	int tracks = 0;
	for (int level = 0; level < NITRO_COURT; level++)
	{
		tracks += raced[level];
	}
	CTR_TEST_CHECK_EQ(failed, 0, "any mix of the boss options is completable");
	CTR_TEST_CHECK_EQ(leaked, 0, "each option moves only its own part");
	CTR_TEST_CHECK_EQ(notDealt, 0, "every boss and every set of weapons guards one garage");
	CTR_TEST_CHECK_EQ(unsuited, 0, "bosses race on race tracks");
	CTR_TEST_CHECK_EQ(repeated, 0, "and no two on the same one");
	CTR_TEST_CHECK_EQ(tracks, ADV_REWARD_RELIC_TRACK_COUNT, "any race track can be drawn");
	CTR_TEST_CHECK(charactersMoved > 1000 && weaponsMoved > 1000 && apart > 1000, "bosses and weapons move, apart from each other");
}

static void TestCupTracks(const struct AdventureRules *original)
{
	CTR_TEST_SECTION("Gem cup tracks");
	s_retail = *original;
	const struct AdventureRandomizerOptions cupsOnly = {RETAIL_POOL, .cupTracks = true};
	struct AdventureRules fitted = *original;
	Fit(&fitted);
	int failed = 0, leaked = 0, unsuited = 0, repeatedInCup = 0, unused = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		const struct AdventureRandomizerOptions options = {RETAIL_POOL, .cupTracks = true, .destinations = seed % 2 != 0};
		failed += !AdventureRandomizer_Apply(&options, seed);
		int raced[GEM_STONE_VALLEY] = {0};
		for (int cup = 0; cup < ADV_REWARD_GEM_COUNT; cup++)
		{
			bool inCup[GEM_STONE_VALLEY] = {0};
			for (int race = 0; race < ADV_RULES_CUP_RACE_COUNT; race++)
			{
				const int level = s_active.cupTracks[cup][race];
				if (!AdventureRules_Hosts(ADV_EVENT_TROPHY_RACE, level))
				{
					unsuited++;
					continue;
				}
				repeatedInCup += inCup[level];
				inCup[level] = true;
				raced[level]++;
			}
		}
		for (int level = 0; level < NITRO_COURT; level++)
		{
			unused += raced[level] == 0;
		}
		AdventureRandomizer_Apply(&cupsOnly, seed);
		memcpy(s_active.cupTracks, original->cupTracks, sizeof(s_active.cupTracks));
		leaked += memcmp(&s_active, &fitted, sizeof(s_active)) != 0;
	}
	CTR_TEST_CHECK_EQ(failed, 0, "cups with other tracks are completable");
	CTR_TEST_CHECK_EQ(unsuited, 0, "cups race on race tracks");
	CTR_TEST_CHECK_EQ(repeatedInCup, 0, "a cup never has the same track twice");
	CTR_TEST_CHECK_EQ(unused, 0, "every race track is used before any repeats");
	CTR_TEST_CHECK_EQ(leaked, 0, "only the cups' tracks change");
	const struct AdventureRandomizerOptions oneLap = {.oneLapCups = true};
	CTR_TEST_CHECK(AdventureRandomizer_Apply(&oneLap, 3) && s_active.oneLapCups, "cups can race a single lap");
	AdventureRandomizer_Apply(&destinationsOnly, 3);
	CTR_TEST_CHECK(!s_active.oneLapCups, "only when asked to");
	CTR_TEST_CHECK(memcmp(s_active.cupTracks, original->cupTracks, sizeof(s_active.cupTracks)) == 0, "and they stay unless asked to change");
}

// Installs custom tracks by what they hold: complete, with bots alone, and without bots.
static void InstallTracks(int complete, int withBots, int without)
{
	NativeTrackRegistry_Destroy(s_fixtureTracks);
	s_fixtureTracks = NativeTrackRegistry_Create();
	for (int i = 0; i < complete + withBots + without; i++)
	{
		char identity[16];
		snprintf(identity, sizeof(identity), "track-%d", i);
		const unsigned int all = NATIVE_TRACK_DETECTED_ARCADE | NATIVE_TRACK_DETECTED_CTR | NATIVE_TRACK_DETECTED_RELIC;
		const struct NativeTrackMetadata track = {.identity = identity, .title = identity, .levPath = "track.lev", .vrmPath = "track.vrm",
		                                          .detectedModes = i < complete ? all : i < complete + withBots ? NATIVE_TRACK_DETECTED_ARCADE : 0};
		NativeTrackRegistry_Add(s_fixtureTracks, &track, NULL);
	}
}

static int CountEvents(const struct AdventureRules *rules, int kind)
{
	int count = 0;
	for (int event = 0; event < rules->eventCount; event++)
	{
		count += rules->events[event].kind == kind;
	}
	return count;
}

// Tracks of the active adventure outside a range of levels, wherever they are raced on.
static int TracksOutside(int first, int last)
{
	int outside = 0;
	for (int event = 0; event < s_active.eventCount; event++)
	{
		const struct AdventureEvent *entry = &s_active.events[event];
		const int level = s_active.portals[entry->hub][entry->portal].level;
		outside += entry->kind != ADV_EVENT_GEM_CUP && entry->kind != ADV_EVENT_CRYSTAL_ARENA && (level < first || level > last);
		outside += !AdventureRules_Hosts(entry->kind, level);
	}
	for (int race = 0; race < ADV_REWARD_GEM_COUNT * ADV_RULES_CUP_RACE_COUNT; race++)
	{
		const int level = s_active.cupTracks[race / ADV_RULES_CUP_RACE_COUNT][race % ADV_RULES_CUP_RACE_COUNT];
		outside += level < first || level > last;
	}
	return outside;
}

static void TestPool(const struct AdventureRules *original)
{
	CTR_TEST_SECTION("Track pool");
	enum { COMPLETE = 40, WITH_BOTS = 30, WITHOUT = 5, FIRST = NATIVE_TRACK_CUSTOM_ID_BASE };
	s_retail = *original;
	struct AdventureRandomizerOptions options = {.destinations = true, .cupTracks = true, .bossTracks = true};
	CTR_TEST_CHECK(AdventureRandomizer_LacksTracks(&options) && !AdventureRandomizer_Apply(&options, 1), "an empty pool deals nothing out");
	InstallTracks(COMPLETE, WITH_BOTS, WITHOUT);
	int count = 0;
	struct AdventureRandomizerTrack *listed = AdventureRandomizer_ListCustomTracks(&options, &count);
	CTR_TEST_CHECK(listed == NULL && count == 0 && AdventureRandomizer_LacksTracks(&options), "custom tracks off skips the installed library");
	free(listed);
	int failed = 0, outside = 0, lost = 0, arenas = 0, dropped = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		const bool complete = seed % 2 != 0;
		options.customTracks = complete ? ADV_RANDOMIZER_CUSTOM_COMPLETE : ADV_RANDOMIZER_CUSTOM_WITH_BOTS;
		options.portalRequirements = options.bossRequirements = options.gateRequirements = seed % 4 < 2;
		options.ensureCups = options.ensureArenas = true;
		failed += !AdventureRandomizer_Apply(&options, seed);
		outside += TracksOutside(FIRST, FIRST + COMPLETE + (complete ? 0 : WITH_BOTS) - 1);
		lost += CountEvents(&s_active, ADV_EVENT_GEM_CUP) != ADV_REWARD_GEM_COUNT || CountEvents(&s_active, ADV_EVENT_CRYSTAL_ARENA) != ADV_REWARD_HUB_COUNT;
		options.ensureCups = options.ensureArenas = false;
		failed += !AdventureRandomizer_Apply(&options, seed);
		arenas += CountEvents(&s_active, ADV_EVENT_CRYSTAL_ARENA);
		dropped += CountEvents(&s_active, ADV_EVENT_GEM_CUP) < ADV_REWARD_GEM_COUNT;
	}
	CTR_TEST_CHECK_EQ(failed, 0, "custom tracks make adventures that can be completed");
	CTR_TEST_CHECK_EQ(outside, 0, "only tracks of the asked kind are used, for events they host");
	CTR_TEST_CHECK_EQ(lost, 0, "ensured cups and crystal challenges are always there");
	CTR_TEST_CHECK(arenas == 0 && dropped > 500, "otherwise arenas go with the retail tracks and cups take their chance");

	// What the menu starts from.
	const struct AdventureRandomizerOptions everything = {RETAIL_POOL,
	                                                      .customTracks = ADV_RANDOMIZER_CUSTOM_WITH_BOTS,
	                                                      .destinations = true,
	                                                      .cupTracks = true,
	                                                      .rewards = true,
	                                                      .keys = true,
	                                                      .bossCharacters = true,
	                                                      .bossWeapons = true,
	                                                      .bossTracks = true,
	                                                      .portalRequirements = true,
	                                                      .bossRequirements = true};
	int unplayable = 0;
	for (uint32_t seed = 0; seed < 1000; seed++)
	{
		unplayable += !AdventureRandomizer_Apply(&everything, seed) || !AdventureValidation_Playable(&s_active);
	}
	CTR_TEST_CHECK_EQ(unplayable, 0, "every option at once makes adventures that can be completed");

	InstallTracks(2, 0, 0);
	s_disabledTrack = "track-1";
	options.ensureCups = true;
	CTR_TEST_CHECK(AdventureRandomizer_Apply(&options, 3) && TracksOutside(FIRST, FIRST) == 0, "a disabled track is never drawn, and one track can fill every place");
	s_disabledTrack = "";

	InstallTracks(2, 1, 1);
	listed = AdventureRandomizer_ListCustomTracks(&options, &count);
	CTR_TEST_CHECK(options.customTracks == ADV_RANDOMIZER_CUSTOM_COMPLETE && count == 2 && listed[0].level == FIRST && listed[1].level == FIRST + 1,
	               "the tracks to choose from are those of the asked kind");
	AdventureRandomizer_ToggleExcluded(&options, &listed[0]);
	CTR_TEST_CHECK(listed[0].excluded && !listed[1].excluded, "a track can be left out on its own");
	CTR_TEST_CHECK(AdventureRandomizer_Apply(&options, 3) && TracksOutside(FIRST + 1, FIRST + 1) == 0, "and is never drawn");
	free(listed);
	listed = AdventureRandomizer_ListCustomTracks(&options, &count);
	CTR_TEST_CHECK(count == 2 && listed[0].excluded && !listed[1].excluded, "reopening the list keeps excluded tracks selectable");
	AdventureRandomizer_ToggleExcluded(&options, &listed[1]);
	const int begun = s_begun;
	CTR_TEST_CHECK(AdventureRandomizer_LacksTracks(&options) && !AdventureRandomizer_Apply(&options, 3) && s_begun == begun,
	               "excluding every eligible track leaves the current session untouched");
	AdventureRandomizer_ToggleExcluded(&options, &listed[0]);
	CTR_TEST_CHECK(!listed[0].excluded && listed[1].excluded, "putting one back keeps the others out");
	free(listed);
	// The second track takes the first level of another library.
	NativeTrackRegistry_Destroy(s_fixtureTracks);
	s_fixtureTracks = NativeTrackRegistry_Create();
	NativeTrackRegistry_Add(s_fixtureTracks, &(struct NativeTrackMetadata){.identity = "track-1", .title = "track-1", .levPath = "track.lev",
	                                                                      .vrmPath = "track.vrm", .detectedModes = NATIVE_TRACK_DETECTED_ARCADE}, NULL);
	options.customTracks = ADV_RANDOMIZER_CUSTOM_WITH_BOTS;
	listed = AdventureRandomizer_ListCustomTracks(&options, &count);
	CTR_TEST_CHECK(count == 1 && listed[0].level == FIRST && listed[0].excluded, "a track stays out when its level changes");
	AdventureRandomizer_ToggleExcluded(&options, &listed[0]);
	free(listed);
	free(options.excluded.identities);
	NativeTrackRegistry_Destroy(s_fixtureTracks);
	s_fixtureTracks = NULL;
}

static bool LostAChallenge(const struct AdventureRules *rules, const struct AdventureRules *original)
{
	for (int event = 0; event < original->eventCount; event++)
	{
		const struct AdventureEvent *entry = &original->events[event];
		if (entry->kind == ADV_EVENT_CTR_CHALLENGE && AdventureRules_FindEvent(rules, entry->kind, entry->hub, entry->portal) < 0)
		{
			return true;
		}
	}
	return false;
}

int main(void)
{
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	s_fixture = &retail;
	struct AdventureRules original;
	AdventureRules_InitRetail(&original, &retail.source);

	CTR_TEST_SECTION("Destinations");
	int unsuited = 0;
	int duplicates = 0;
	int changedGates = 0;
	int arenaAtRacePortal = 0;
	int raceAtArenaPortal = 0;
	int relicOnlyOpenings = 0;
	int dropped = 0;
	int bare = 0;
	int cupsLost = 0;
	int cupsMoved = 0;
	int wrongGems = 0;
	int racesInCupRoom = 0;
	for (uint32_t seed = 1; seed <= 500; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, &destinationsOnly, seed);
		bool played[ADV_RULES_PAD_COUNT] = {0};
		for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
		{
			for (int id = 0; id < ADV_RULES_PORTAL_LOOKUP_COUNT; id++)
			{
				const struct AdventurePortal *portal = &rules.portals[hub][id];
				changedGates += memcmp(portal->access, original.portals[hub][id].access, sizeof(portal->access)) != 0;
				if (id != ADV_RULES_OXIDE_PORTAL && portal->level >= 0)
				{
					duplicates += played[portal->level];
					played[portal->level] = true;
				}
			}
		}
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			int level = rules.portals[entry->hub][entry->portal].level;
			unsuited += level >= 0 && !AdventureRules_Hosts(entry->kind, level);
			if (entry->kind == ADV_EVENT_TROPHY_RACE)
			{
				const struct AdventurePortal *portal = &rules.portals[entry->hub][entry->portal];
				bare += portal->events[ADV_EVENT_RELIC_RACE] < 0 ||
				        (AdventureRules_Hosts(ADV_EVENT_CTR_CHALLENGE, level) && portal->events[ADV_EVENT_CTR_CHALLENGE] < 0);
			}
			arenaAtRacePortal += entry->kind == ADV_EVENT_CRYSTAL_ARENA && entry->portal != ADV_RULES_ARENA_PORTAL;
		}
		int cups = 0;
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			if (entry->kind == ADV_EVENT_GEM_CUP)
			{
				cups++;
				cupsMoved += !AdventureRules_InCupRoom(entry->hub, entry->portal);
				wrongGems += entry->positions[0] != AdventureRules_GemKind(AdventureRules_CupOfLevel(rules.portals[entry->hub][entry->portal].level));
			}
			racesInCupRoom += entry->kind == ADV_EVENT_TROPHY_RACE && AdventureRules_InCupRoom(entry->hub, entry->portal);
		}
		cupsLost += cups != ADV_REWARD_GEM_COUNT;
		raceAtArenaPortal += AdventureRules_FindEvent(&rules, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL) >= 0;
		for (int portal = ADV_RULES_SLIDE_PORTAL; portal <= ADV_RULES_TURBO_PORTAL; portal++)
		{
			const int level = rules.portals[ADV_HUB_GEM_STONE_VALLEY][portal].level;
			relicOnlyOpenings += AdventureRules_FindEvent(&rules, AdventureRules_OpeningKind(level), ADV_HUB_GEM_STONE_VALLEY, portal) >= 0;
		}
		dropped += LostAChallenge(&rules, &original);
	}
	CTR_TEST_CHECK_EQ(unsuited, 0, "every event plays a track that hosts it");
	CTR_TEST_CHECK_EQ(changedGates, 0, "shuffling destinations leaves both portal gates untouched");
	CTR_TEST_CHECK_EQ(duplicates, 0, "no two portals play the same thing");
	CTR_TEST_CHECK(arenaAtRacePortal > 100, "a race portal can come to host a crystal challenge");
	CTR_TEST_CHECK(raceAtArenaPortal > 100, "an arena portal can come to host a race");
	CTR_TEST_CHECK_EQ(cupsLost, 0, "all five gem cups are always somewhere");
	CTR_TEST_CHECK_EQ(wrongGems, 0, "each still granting its own gem");
	CTR_TEST_CHECK(cupsMoved > 1000 && racesInCupRoom > 500, "cups leave their room and races enter it");
	CTR_TEST_CHECK_EQ(bare, 0, "a trophy race comes with the challenges its track hosts");
	CTR_TEST_CHECK_EQ(relicOnlyOpenings, 2 * 500, "a relic-only portal opens with what its destination does, a trophy race for a track");
	CTR_TEST_CHECK(dropped > 100, "events a track does not host are dropped");

	struct AdventureRules first = original;
	struct AdventureRules again = original;
	AdventureRandomizer_Destinations(&first, &destinationsOnly, 77);
	AdventureRandomizer_Destinations(&again, &destinationsOnly, 77);
	CTR_TEST_CHECK(memcmp(&first, &again, sizeof(first)) == 0, "a seed gives one arrangement");

	CTR_TEST_SECTION("Adapting events to the track");
	struct AdventureRules two;
	AdventureRules_Clear(&two);
	struct AdventureEvent trophy = {.kind = ADV_EVENT_TROPHY_RACE, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0};
	struct AdventureEvent challenge = {.kind = ADV_EVENT_CTR_CHALLENGE, .hub = ADV_HUB_N_SANITY_BEACH, .portal = 0};
	AdventureRules_AddEvent(&two, &trophy);
	AdventureRules_AddEvent(&two, &challenge);
	AdventureRules_SetDestination(&two, trophy.hub, trophy.portal, SKULL_ROCK, 0);
	CTR_TEST_CHECK(two.eventCount == 1 && AdventureRules_FindEvent(&two, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_N_SANITY_BEACH, 0) == 0 && IsArena(two.portals[trophy.hub][trophy.portal].level),
	               "a trophy race on a battle level becomes a crystal challenge and the CTR challenge goes");

	struct AdventureRules arena;
	AdventureRules_Clear(&arena);
	struct AdventureEvent crystals = {.kind = ADV_EVENT_CRYSTAL_ARENA, .hub = ADV_HUB_N_SANITY_BEACH, .portal = ADV_RULES_ARENA_PORTAL};
	AdventureRules_AddClause(&arena.portals[crystals.hub][crystals.portal].access[ADV_ACTIVATION_CHALLENGE], ADV_COUNTER_GEMS, 0, 3);
	AdventureRules_AddEvent(&arena, &crystals);
	AdventureRules_SetDestination(&arena, crystals.hub, crystals.portal, BLIZZARD_BLUFF, AdventureSession_TokenColor(BLIZZARD_BLUFF));
	const int gained = AdventureRules_FindEvent(&arena, ADV_EVENT_CTR_CHALLENGE, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL);
	const int gainedRelic = AdventureRules_FindEvent(&arena, ADV_EVENT_RELIC_RACE, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL);
	CTR_TEST_CHECK(arena.eventCount == 3 && AdventureRules_FindEvent(&arena, ADV_EVENT_TROPHY_RACE, ADV_HUB_N_SANITY_BEACH, ADV_RULES_ARENA_PORTAL) == 0 && gained >= 0 && gainedRelic >= 0,
	               "a crystal challenge on a race track becomes the trophy race with its token and relic challenges");
	CTR_TEST_CHECK(arena.events[gained].positions[0] == AdventureRules_TokenKind(retail.source.tokenColorByLevel[BLIZZARD_BLUFF]) &&
	                   arena.events[gainedRelic].positions[ADV_RELIC_SAPPHIRE] == ADV_REWARD_KIND_RELIC_SAPPHIRE,
	               "the challenges give what the track's own would");
	CTR_TEST_CHECK(AdventureRules_Access(&arena, gainedRelic) == AdventureRules_Access(&arena, gained) && AdventureRules_Access(&arena, gained)->clauseCount == 1 &&
	                   AdventureRules_Access(&arena, gained)->clauses[0].counter == ADV_COUNTER_GEMS,
	               "both challenges inherit the portal gate even when it asks for gems");

	int emptied = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, &destinationsOnly, seed);
		for (int portal = ADV_RULES_SLIDE_PORTAL; portal <= ADV_RULES_TURBO_PORTAL; portal++)
		{
			emptied += AdventureRules_FindEvent(&rules, ADV_EVENT_RELIC_RACE, ADV_HUB_GEM_STONE_VALLEY, portal) < 0 &&
			           AdventureRules_FindEvent(&rules, ADV_EVENT_CRYSTAL_ARENA, ADV_HUB_GEM_STONE_VALLEY, portal) < 0 &&
			           AdventureRules_FindEvent(&rules, ADV_EVENT_GEM_CUP, ADV_HUB_GEM_STONE_VALLEY, portal) < 0;
		}
	}
	CTR_TEST_CHECK_EQ(emptied, 0, "a relic-only portal always has something to play");

	CTR_TEST_SECTION("Lowering thresholds");
	int completable = 0;
	int withDrops = 0;
	int keysChanged = 0;
	int bossesChanged = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, &destinationsOnly, seed);
		completable += Fit(&rules);
		withDrops += LostAChallenge(&rules, &original);
		keysChanged += !KeepsKeyClauses(&rules, &original);
		bossesChanged += !BossesAskForTrophiesSoFar(&rules);
	}
	CTR_TEST_CHECK_EQ(keysChanged, 0, "doors and portals that ask for keys still do, as the bosses still give them");
	CTR_TEST_CHECK_EQ(bossesChanged, 0, "a boss asks for all the trophies so far, from any hub, and never for fewer than the one before");
	CTR_TEST_CHECK_EQ(completable, 200, "what the dropped events leave is always completable once the thresholds follow");
	CTR_TEST_CHECK(withDrops > 100, "even though events were dropped");
	struct AdventureRules fresh = original;
	CTR_TEST_CHECK(AdventureValidation_LowerThresholds(&fresh) && memcmp(&fresh, &original, sizeof(fresh)) == 0, "a completable adventure keeps its thresholds");
	CTR_TEST_CHECK(Fit(&fresh), "the original campaign stays completable with its bosses asking for any trophy");
	for (int hub = ADV_HUB_N_SANITY_BEACH; hub <= ADV_HUB_CITADEL_CITY; hub++)
	{
		const struct AdventureClause *clause = &fresh.portals[hub][ADV_RULES_OXIDE_PORTAL].access[ADV_ACTIVATION_MAIN].clauses[0];
		CTR_TEST_CHECK(clause->counter == ADV_COUNTER_TROPHIES && clause->amount == hub * ADV_RULES_HUB_PORTAL_COUNT, "each boss wants the four of every hub so far");
	}

	CTR_TEST_SECTION("Rewards follow the role");
	int traded = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Destinations(&rules, &destinationsOnly, seed);
		for (int event = 0; event < rules.eventCount; event++)
		{
			const struct AdventureEvent *entry = &rules.events[event];
			traded += entry->kind == ADV_EVENT_CRYSTAL_ARENA && entry->positions[0] != ADV_REWARD_KIND_TOKEN_PURPLE;
			traded += entry->kind == ADV_EVENT_TROPHY_RACE && entry->positions[0] != ADV_REWARD_KIND_TROPHY;
		}
	}
	CTR_TEST_CHECK_EQ(traded, 0, "a crystal challenge always gives a token and a trophy race a trophy");
	CTR_TEST_SECTION("Rewards");
	const struct AdventureRandomizerOptions rewardsOnly = {RETAIL_POOL, .rewards = true};
	const struct AdventureRandomizerOptions keysOnly = {RETAIL_POOL, .keys = true};
	const struct AdventureRandomizerOptions both = {RETAIL_POOL, .rewards = true, .keys = true};
	int changed = 0, countsKept = 0, keysStayed = 0, keysLeft = 0, keysMoved = 0, keysAlone = 0;
	for (uint32_t seed = 1; seed <= 200; seed++)
	{
		struct AdventureRules rules = original;
		AdventureRandomizer_Rewards(&rules, &rewardsOnly, seed);
		changed += memcmp(&rules, &original, sizeof(rules)) != 0;
		for (int kind = ADV_REWARD_KIND_NONE; kind <= ADV_REWARD_KIND_FINALE; kind++)
		{
			countsKept += Count(&rules, kind) != Count(&original, kind);
		}
		keysStayed += KeysOnBosses(&rules) != ADV_REWARD_BOSS_KEY_COUNT;
		struct AdventureRules moved = original;
		AdventureRandomizer_Rewards(&moved, &both, seed);
		keysLeft += KeysOnBosses(&moved) < ADV_REWARD_BOSS_KEY_COUNT;
		struct AdventureRules only = original;
		AdventureRandomizer_Rewards(&only, &keysOnly, seed);
		keysMoved += KeysOnBosses(&only) < ADV_REWARD_BOSS_KEY_COUNT;
		keysAlone += Count(&only, ADV_REWARD_KIND_KEY) != ADV_REWARD_BOSS_KEY_COUNT || Count(&only, ADV_REWARD_KIND_TROPHY) != Count(&original, ADV_REWARD_KIND_TROPHY);
	}
	CTR_TEST_CHECK_EQ(changed, 200, "randomizing rewards moves them");
	CTR_TEST_CHECK_EQ(countsKept, 0, "every kind of reward keeps its count");
	CTR_TEST_CHECK_EQ(keysStayed, 0, "the keys stay on their bosses unless asked to move");
	CTR_TEST_CHECK(keysLeft > 150 && keysMoved > 150, "asked to move, they leave the bosses, with the other rewards or alone");
	CTR_TEST_CHECK_EQ(keysAlone, 0, "moving only the keys keeps every count");
	struct AdventureRules finale = original;
	AdventureRandomizer_Rewards(&finale, &both, 9);
	CTR_TEST_CHECK_EQ(Count(&finale, ADV_REWARD_KIND_FINALE), Count(&original, ADV_REWARD_KIND_FINALE), "the finale is not dealt out");
	int failed = 0;
	int freeOpenings = 0;
	s_retail = original;
	for (int combination = 1; combination < 1 << 3; combination++)
	{
		const struct AdventureRandomizerOptions some = {RETAIL_POOL, .destinations = combination & 1, .rewards = combination & 2, .keys = combination & 4};
		for (uint32_t seed = 0; seed < 1000; seed++)
		{
			failed += !AdventureRandomizer_Apply(&some, seed) || !AdventureValidation_Playable(&s_active);
			freeOpenings += FreeOpenings(&s_active);
		}
	}
	CTR_TEST_CHECK_EQ(failed, 0, "any mix of destinations, rewards and keys is completable with the original requirements");
	CTR_TEST_CHECK_EQ(freeOpenings, 0, "lowered thresholds leave every door and boss asking for something");

	TestBosses(&original);
	TestCupTracks(&original);
	TestRequirements(&original);
	TestKeptRequirements(&original);
	TestPool(&original);
	CTR_TEST_SECTION("Active adventure");
	s_retail = original;
	memset(&s_active, 0, sizeof(s_active));
	s_begun = 0;
	CTR_TEST_CHECK(AdventureRandomizer_Apply(&destinationsOnly, 5) && s_begun == 1, "the active adventure becomes the randomized one");
	CTR_TEST_CHECK(memcmp(&s_active, &original, sizeof(original)) != 0 && AdventureValidation_Playable(&s_active), "which can still be completed");
	struct AdventureRules clean = s_active;
	AdventureRules_RemoveEvent(&s_active, 0);
	AdventureRandomizer_Apply(&destinationsOnly, 5);
	CTR_TEST_CHECK(memcmp(&s_active, &clean, sizeof(clean)) == 0, "the active adventure does not matter, the original campaign is what is shuffled");
	return CtrTest_Summary();
}
