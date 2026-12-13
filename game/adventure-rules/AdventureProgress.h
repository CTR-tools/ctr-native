#ifndef ADVENTURE_PROGRESS_H
#define ADVENTURE_PROGRESS_H

// What the player has collected, and the totals derived from it.

#include "AdventureRules.h"

struct AdventureRewardTotals
{
	int trophies;
	int sapphireRelics;
	int goldRelics;
	int platinumRelics;
	int keys;
	int gems;
	int finales;
	int tokensTotal;
	int redTokens;
	int greenTokens;
	int blueTokens;
	int yellowTokens;
	int purpleTokens;
	int trophiesByHub[LOAD_ADV_HUB_COUNT];
};

// The tokens of one color group, numbered as the token reward kinds are.
int AdventureRewardTotals_TokensOfColor(const struct AdventureRewardTotals *totals, int color);

// The figures the game shows and tunes itself on.
struct AdventureSummary
{
	int trophies;
	int keys;
	int relics;
	int percent;
};

// What Surprise Mode keeps from the player about a portal.
struct AdventureSecrets
{
	// Where it leads, and with it what it rewards, until they first go through.
	bool destination;
	// Each reward, until they earn it.
	bool rewards;
};

// What the player has collected, by event index and reward position. It holds
// no rules: the same state is read against whichever rules set the slot uses.
struct AdventureProgress
{
	// Running totals so queries do not walk the event list. They are valid for the
	// rules set the grants were made against, which a slot keeps fixed.
	int completed;
	struct AdventureRewardTotals totals;
	bool granted[ADV_RULES_MAX_EVENTS][ADV_RULES_MAX_POSITIONS];
	bool doorOpened[ADV_RULES_DOOR_COUNT];
	struct AdventureSecrets secrets[LOAD_ADV_HUB_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
	s8 arenaLosses[LOAD_ADV_HUB_COUNT];
};

// Counts every reward position of every event once, as granted by `isGranted`.
void AdventureTotals_CountGranted(const struct AdventureRules *rules,
                                 bool (*isGranted)(const struct AdventureEvent *event, int position, void *user), void *user,
                                 struct AdventureRewardTotals *totals);

// floor(101 * completed / total); a zero total yields 0 rather than dividing.
int AdventureProgress_Percent(int completed, int total);

bool AdventureProgress_IsGranted(const struct AdventureProgress *progress, int event, int position);

// Grants one position of an event; false when it was already granted or unavailable.
bool AdventureProgress_Grant(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int position);

// Grants every ungranted position from the first up to `lastPosition`, as a relic race
// does for the thresholds reached. Fills `newlyGranted` (positions, may be NULL) and returns how many.
int AdventureProgress_GrantThrough(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int lastPosition,
                                   int newlyGranted[ADV_RULES_MAX_POSITIONS]);

// Grants everything the adventure gives, reachable or not.
void AdventureProgress_GrantAll(struct AdventureProgress *progress, const struct AdventureRules *rules);

// Collected positions, the numerator of AdventureProgress_Percent.
int AdventureProgress_CompletedCount(const struct AdventureProgress *progress);

const struct AdventureRewardTotals *AdventureProgress_Totals(const struct AdventureProgress *progress);

bool AdventureProgress_IsDoorOpen(const struct AdventureProgress *progress, int door);
void AdventureProgress_OpenDoor(struct AdventureProgress *progress, int door);

// The race or choice of challenges currently offered by a pad. Empty pads return -1.
int AdventureProgress_PortalUnlockEvent(const struct AdventureProgress *progress, const struct AdventurePortal *portal);

#endif
