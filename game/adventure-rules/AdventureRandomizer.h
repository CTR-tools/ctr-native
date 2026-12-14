#ifndef ADVENTURE_RANDOMIZER_H
#define ADVENTURE_RANDOMIZER_H

// Shuffles an adventure's rules into another one that can still be completed.

#include "AdventureRules.h"

// Which of the enabled custom tracks can be drawn. Complete ones also host the CTR challenge and
// the relic race.
enum AdventureRandomizerCustomTracks
{
	ADV_RANDOMIZER_CUSTOM_NONE,
	ADV_RANDOMIZER_CUSTOM_WITH_BOTS,
	ADV_RANDOMIZER_CUSTOM_COMPLETE,
	ADV_RANDOMIZER_CUSTOM_COUNT,
};

// Custom tracks left out of the pool, by identity: level IDs change when the library does.
struct AdventureRandomizerExclusions
{
	char **identities;
	int count;
};

// What to randomize. Keys move only when asked, whether or not the other rewards do.
struct AdventureRandomizerOptions
{
	bool destinations;
	bool cupTracks;
	// Not drawn: the gem cups of the new adventure race a single lap.
	bool oneLapCups;
	bool rewards;
	bool keys;
	bool bossCharacters;
	bool bossWeapons;
	bool bossTracks;
	// The requirements of portals, of boss garages with the final challenge, and of hub doors.
	bool portalRequirements;
	bool bossRequirements;
	bool gateRequirements;

	// The tracks that portals, gem cups and bosses draw from. It must not be empty for those.
	bool retailTracks;
	int customTracks;
	struct AdventureRandomizerExclusions excluded;
	// Gem cups and crystal challenges always get a portal, however many tracks there are.
	bool ensureCups;
	bool ensureArenas;
};

// The levels of the custom tracks the options can draw from, those left out included. The caller
// frees the list, which can be NULL when it is empty.
int16_t *AdventureRandomizer_ListCustomTracks(const struct AdventureRandomizerOptions *options, int *count);

// Whether a custom track is left out of the pool, and the change from one to the other.
bool AdventureRandomizer_IsExcluded(const struct AdventureRandomizerOptions *options, int level);
void AdventureRandomizer_ToggleExcluded(struct AdventureRandomizerOptions *options, int level);

// Deals the tracks of the pool, the gem cups and the crystal arenas out among the portals, garages
// aside, any one to any portal. Tracks repeat only once everything is used. Events a destination
// does not host turn into ones it does or are dropped, which can leave thresholds nothing meets.
void AdventureRandomizer_Destinations(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Deals the original bosses and their weapons out among the garages, each on its own, and gives
// each garage a different track of the pool while it has enough.
void AdventureRandomizer_Bosses(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Gives every gem cup four different tracks of the pool while it has enough, using all of them
// before any comes back in another cup.
void AdventureRandomizer_CupTracks(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Deals the rewards of the positions that hold one out among all the positions, the keys
// staying where they are unless the options move them. Positions can end up with nothing.
// What the requirements ask for goes where it can be won before them, as far as possible.
void AdventureRandomizer_Rewards(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Build the gates to randomize, which must ask for nothing yet, from a simulated playthrough after
// destinations and rewards are fixed. Doors and bosses always ask for something, and each boss for
// more than the one of the hub before, unless the other requirements leave nothing more to ask for.
// False when the adventure cannot be completed.
bool AdventureRandomizer_Requirements(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Whether the options ask to deal out tracks with none in the pool.
bool AdventureRandomizer_LacksTracks(const struct AdventureRandomizerOptions *options);

// False, changing nothing, when no adventure that can be completed comes out.
// Requirements that are not randomized stay, with the trophies of bosses coming from any hub: four
// for the first and four more for each of the next three. Only thresholds out of reach are lowered.
bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed);

#endif
