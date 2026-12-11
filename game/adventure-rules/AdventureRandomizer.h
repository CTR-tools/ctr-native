#ifndef ADVENTURE_RANDOMIZER_H
#define ADVENTURE_RANDOMIZER_H

// Shuffles an adventure's rules into another one that can still be completed.

#include "AdventureRules.h"

// Deals the tracks of the portals that play one, which are the tracks to draw from, out among those portals, any track to any
// portal. Events a track does not host turn into ones it does or are dropped, which can
// leave thresholds nothing meets.
void AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed);

// Randomizes the original campaign, whatever the active adventure is: the result replaces
// it and is custom, with the thresholds lowered to
// what is left to earn. False, changing nothing, when something stays out of reach.
bool AdventureRandomizer_Apply(uint32_t seed);

#endif
