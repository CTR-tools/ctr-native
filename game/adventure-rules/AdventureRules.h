#ifndef ADVENTURE_RULES_H
#define ADVENTURE_RULES_H

// Owner of the Adventure event/reward model. A rules set lists the logical
// events of one adventure, the reward each reward position grants, and
// the destination each portal plays. Retail is one particular rules set;
// nothing here reads or writes saved progress.

#include <common.h>
#include <stdbool.h>
#include <stdint.h>

enum
{
	ADV_RULES_HUB_PORTAL_COUNT = ADV_REWARD_RACE_TRACK_COUNT / ADV_REWARD_HUB_COUNT,
	ADV_RULES_TOKEN_COLOR_COUNT = 5,
	ADV_RULES_RELIC_GRADE_COUNT = 3,
	ADV_RULES_MAX_POSITIONS = ADV_RULES_RELIC_GRADE_COUNT,
	ADV_RULES_MAX_EVENTS = 64,
	ADV_RULES_FULL_PERCENT = 101,
	// Event lookup axes: hub -1 (outside the hubs) through the final-boss pseudo hub,
	// and the portal slots of a hub plus its boss and arena portals.
	ADV_RULES_HUB_LOOKUP_COUNT = ADV_REWARD_HUB_COUNT + 2,
	ADV_RULES_PORTAL_LOOKUP_COUNT = ADV_RULES_HUB_PORTAL_COUNT + 2,
};

enum AdventureEventKind
{
	ADV_EVENT_TROPHY_RACE,
	ADV_EVENT_CTR_CHALLENGE,
	ADV_EVENT_RELIC_RACE,
	ADV_EVENT_BOSS,
	ADV_EVENT_CRYSTAL_ARENA,
	ADV_EVENT_GEM_CUP,
	ADV_EVENT_FINAL_BOSS,
	ADV_EVENT_KIND_COUNT,
};

enum AdventureRewardKind
{
	ADV_REWARD_KIND_NONE,
	ADV_REWARD_KIND_TROPHY,
	ADV_REWARD_KIND_TOKEN,
	ADV_REWARD_KIND_RELIC,
	ADV_REWARD_KIND_KEY,
	ADV_REWARD_KIND_GEM,
	ADV_REWARD_KIND_FINALE,
};

// Relic grades order the reward positions of a relic race by time threshold.
enum AdventureRelicGrade
{
	ADV_RELIC_SAPPHIRE,
	ADV_RELIC_GOLD,
	ADV_RELIC_PLATINUM,
};

struct AdventureReward
{
	uint8_t kind;
	// Token color group (0-4) for tokens, relic grade for relics.
	uint8_t variant;
};

struct AdventureEvent
{
	uint8_t kind;
	bool enabled;
	int8_t hub;
	int8_t portal;
	// Stable per-adventure identity of the playable destination (retail level ID for now).
	int16_t level;
	uint8_t positionCount;
	struct AdventureReward positions[ADV_RULES_MAX_POSITIONS];
};

struct AdventureRules
{
	int eventCount;
	// Enabled event positions, kept current by AdventureRules_SetEventEnabled.
	int positionTotal;
	struct AdventureEvent events[ADV_RULES_MAX_EVENTS];
	// Event index by kind, hub + 1 and portal; -1 where no event sits.
	int8_t lookup[ADV_EVENT_KIND_COUNT][ADV_RULES_HUB_LOOKUP_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
};


struct AdventureRewardTotals
{
	int trophies;
	int relics;
	int keys;
	int gems;
	int finales;
	int tokensTotal;
	int tokensByColor[ADV_RULES_TOKEN_COLOR_COUNT];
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
};

// Inputs retail owns outside this module: the four hubs' race tracks in portal
// order, the token color group per level, and the two relic-only levels.
struct AdventureRetailSource
{
	const int16_t *hubTrackIDs;
	const int16_t *tokenColorByLevel;
	int16_t relicOnlyLevels[ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT];
};

void AdventureRules_InitRetail(struct AdventureRules *rules, const struct AdventureRetailSource *source);

// Counts every reward position of an enabled event once, as granted by `isGranted`.
void AdventureRules_CountRewards(const struct AdventureRules *rules,
                                 bool (*isGranted)(const struct AdventureEvent *event, int position, void *user), void *user,
                                 struct AdventureRewardTotals *totals);

// floor(101 * completed / total); a zero total yields 0 rather than dividing.
int AdventureRules_Percent(int completed, int total);

// Reward conditions of enabled events, including relic grades that grant nothing.
int AdventureRules_PositionTotal(const struct AdventureRules *rules);

// Enables or disables an event, keeping the position total in step.
void AdventureRules_SetEventEnabled(struct AdventureRules *rules, int event, bool enabled);

// Returns the event index for a physical portal and kind, or -1.
int AdventureRules_FindEvent(const struct AdventureRules *rules, int kind, int hub, int portal);

bool AdventureProgress_IsGranted(const struct AdventureProgress *progress, int event, int position);

// Grants one position of an enabled event; false when it was already granted or unavailable.
bool AdventureProgress_Grant(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int position);

// Grants every ungranted position from the first up to `lastPosition`, as a relic race
// does for the thresholds reached. Fills `newlyGranted` (positions, may be NULL) and returns how many.
int AdventureProgress_GrantThrough(struct AdventureProgress *progress, const struct AdventureRules *rules, int event, int lastPosition,
                                   int newlyGranted[ADV_RULES_MAX_POSITIONS]);

// Collected positions, the numerator of AdventureRules_Percent.
int AdventureProgress_CompletedCount(const struct AdventureProgress *progress);

const struct AdventureRewardTotals *AdventureProgress_Totals(const struct AdventureProgress *progress);

#endif
