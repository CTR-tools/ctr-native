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
	int door; // -1 unless a door along the route blocks access.
	// Which clause of that requirement, and a copy of it.
	int clauseIndex;
	struct AdventureClause clause;
	// What the whole reachable adventure provides for that clause.
	int obtainable;
	// Something the reachable adventure does provide, to ask for instead.
	struct AdventureClause substitute;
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
// wins every event it may enter and collects every reward, until nothing changes.
void AdventureValidation_Run(const struct AdventureRules *rules, const struct AdventureProgress *start,
                             struct AdventureValidation *result);

// Whether a fresh adventure can reach its finale and every event and reward.
bool AdventureValidation_Playable(const struct AdventureRules *rules);

// Lowers one threshold at a time, and only those that stop the adventure, until everything can be
// reached, e.g. after events were taken away. A clause that wants an event nothing can win stays.
// A door or boss never ends up asking for nothing: it asks for another reward instead.
// False when something is still out of reach.
bool AdventureValidation_LowerThresholds(struct AdventureRules *rules);

// How much of a clause's counter the progress holds.
int AdventureValidation_ClauseHave(const struct AdventureProgress *progress, const struct AdventureClause *clause);

// Whether every clause of a requirement holds against the progress.
bool AdventureValidation_RequirementSatisfied(const struct AdventureRules *rules, const struct AdventureProgress *progress,
                                              const struct AdventureRequirement *requirement);

// Check only the portal activation, for retail callers already at the pad.
bool AdventureValidation_RequirementMet(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event);

// What the portal itself asks a player standing at it. NULL for a missing prerequisite win.
const struct AdventureRequirement *AdventureValidation_EventGate(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event);

// Check the complete route, previous win and portal activation.
bool AdventureValidation_EventOpen(const struct AdventureRules *rules, const struct AdventureProgress *progress, int event);

#endif
