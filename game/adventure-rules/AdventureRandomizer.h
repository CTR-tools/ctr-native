#ifndef ADVENTURE_RANDOMIZER_H
#define ADVENTURE_RANDOMIZER_H

// Shuffles an adventure's rules into another one that can still be completed.

#include "AdventureRules.h"

// Deals the tracks of the portals that play one, which are the tracks to draw from, out
// among those portals, any track to any portal. Events a track does not host turn into ones
// it does or are dropped, which can leave thresholds nothing meets.
void AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed);

// What to randomize. Keys move only when asked, whether or not the other rewards do.
struct AdventureRandomizerOptions
{
	bool destinations;
	bool rewards;
	bool keys;
};

// Deals the rewards of the positions that hold one out among all the positions, the keys
// staying where they are unless the options move them. Positions can end up with nothing.
void AdventureRandomizer_Rewards(struct AdventureRules *rules, const struct AdventureRandomizerOptions *options, uint32_t seed);

// Randomizes the original campaign, whatever the active adventure is: the result replaces
// it and is custom. Of a few arrangements the first that can be completed as it is wins;
// failing that, thresholds are lowered to what is left to earn. False, changing nothing,
// when something stays out of reach.
bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed);

#endif
