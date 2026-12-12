#ifndef ADVENTURE_RANDOMIZER_H
#define ADVENTURE_RANDOMIZER_H

// Shuffles an adventure's rules into another one that can still be completed.

#include "AdventureRules.h"

// Deals the tracks, arenas and gem cups of the portals out among them, garages aside, any one to
// any portal. Events a destination does not host turn into ones it does or are dropped, which
// can leave thresholds nothing meets.
void AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed);

// What to randomize. Keys move only when asked, whether or not the other rewards do.
struct AdventureRandomizerOptions
{
	bool destinations;
	bool cupTracks;
	bool rewards;
	bool keys;
	bool bossCharacters;
	bool bossWeapons;
	bool bossTracks;
	bool requirements;
};

// Deals the original bosses and their weapons out among the garages, each on its own, and gives
// each garage a different track of those the portals race on.
void AdventureRandomizer_Bosses(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Gives every gem cup four different tracks of those the portals race on, using all of them
// before any comes back in another cup.
void AdventureRandomizer_CupTracks(struct AdventureRules *rules, uint32_t seed);

// Deals the rewards of the positions that hold one out among all the positions, the keys
// staying where they are unless the options move them. Positions can end up with nothing.
void AdventureRandomizer_Rewards(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Build gates from a simulated playthrough after destinations and rewards are fixed. Doors
// and bosses always ask for something, and each boss for more than the one of the hub before.
// False when the rewards are too few or out of reach for that.
bool AdventureRandomizer_Requirements(struct AdventureRules *rules, uint32_t seed);

// Requirements that are not randomized stay, except for thresholds out of reach, which are lowered.
bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed);

#endif
