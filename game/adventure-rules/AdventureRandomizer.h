#ifndef ADVENTURE_RANDOMIZER_H
#define ADVENTURE_RANDOMIZER_H

// Shuffles an adventure's rules into another one that can still be completed.

#include "AdventureRules.h"

// Moves the tracks of the portals that play one, among those portals: no two portals play
// the same track, and every track still suits the events there.
// False, with the rules unchanged, when no such arrangement exists.
bool AdventureRandomizer_Destinations(struct AdventureRules *rules, uint32_t seed);

// Randomizes the active adventure, which becomes custom. False, changing nothing, when the
// result could not be completed.
bool AdventureRandomizer_Apply(uint32_t seed);

#endif
