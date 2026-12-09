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
	struct AdventureEvent events[ADV_RULES_MAX_EVENTS];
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

#endif
