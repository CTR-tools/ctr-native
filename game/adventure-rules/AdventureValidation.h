#ifndef ADVENTURE_VALIDATION_H
#define ADVENTURE_VALIDATION_H

// Logical reachability of an adventure: can the finale and every reward be earned.

#include "AdventureProgress.h"

enum AdventureDiagnosisKind
{
	ADV_DIAG_NONE,
	// Rules refer to an event or hub that does not exist.
	ADV_DIAG_BAD_REFERENCE,
	// Progression stalls: some clause can never be met.
	ADV_DIAG_BLOCKED,
};

struct AdventureBlock
{
	int event;
	// Hub whose access is the unmet requirement, or -1 when the event's own requirement is.
	int accessHub;
	struct AdventureClause clause;
	// What the whole reachable adventure provides for that clause.
	int obtainable;
};

struct AdventureValidation
{
	bool finaleReachable;
	bool everythingReachable;
	int unreachableCount;
	int firstError;
	struct AdventureBlock blocks[ADV_RULES_MAX_EVENTS];
	int blockCount;
};

// Replays progression from `start` (NULL for a fresh adventure): crosses accessible hubs,
// wins every enabled event it may enter and collects every reward, until nothing changes.
void AdventureValidation_Run(const struct AdventureRules *rules, const struct AdventureProgress *start,
                             struct AdventureValidation *result);

#endif
