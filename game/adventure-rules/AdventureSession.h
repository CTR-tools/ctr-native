#ifndef ADVENTURE_SESSION_H
#define ADVENTURE_SESSION_H

// The adventure the current slot plays: which rules apply and how far the player
// has got. Consumers ask it about portals and rewards without knowing which kind
// of adventure that is.

#include "AdventureProgress.h"

const struct AdventureRules *AdventureSession_Rules(void);

// Progress read against AdventureSession_Rules, current with the slot's saved rewards.
const struct AdventureProgress *AdventureSession_Progress(void);

// Whether the event at a portal has its own requirement met; false for a portal without one.
bool AdventureSession_RequirementMet(int kind, int hub, int portal);

#endif
