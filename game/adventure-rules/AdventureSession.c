#include "AdventureSession.h"

#include "AdventureRetailBits.h"
#include "AdventureSave.h"
#include "AdventureValidation.h"

#include <ovr_232.h>
#include <string.h>

// Retail: rules built once from the game's own tables, progress read from the slot's reward bits.
static struct AdventureRules s_retailRules;
static bool s_retailRulesReady;
static struct AdventureProgress s_retailProgress;
static u32 s_retailProgressBits[ADV_PROGRESS_WORD_COUNT];
static bool s_retailProgressReady;
// The hub and portal of each pad the game has, which no rules change.
static struct AdventureRetailPad s_pads[ADV_RULES_PAD_COUNT];
// The reward the last grant handed over.
static uint8_t s_prize;
static int s_podiumKind;
// Whether the last grant, and the prize on the podium, came from beating a boss.
static bool s_prizeFromBoss;
static bool s_podiumFromBoss;

const struct AdventureRules *AdventureSession_RetailRules(void)
{
	if (!s_retailRulesReady)
	{
		s16 tokenColors[ADV_RULES_RETAIL_LEVEL_COUNT];
		s16 trophiesToOpen[ADV_RULES_RETAIL_LEVEL_COUNT];
		for (int level = 0; level < ADV_RULES_RETAIL_LEVEL_COUNT; level++)
		{
			tokenColors[level] = data.metaDataLEV[level].ctrTokenGroupID;
			trophiesToOpen[level] = data.metaDataLEV[level].numTrophiesToOpen;
		}
		const struct AdventureRetailSource source = {
		    .hubTrackIDs = data.advHubTrackIDs,
		    .tokenColorByLevel = tokenColors,
		    .trophiesToOpenByLevel = trophiesToOpen,
		    .keysNeededByHubID = D232.keysNeededByHub,
		    .arenaLevels = {[ADV_HUB_N_SANITY_BEACH] = SKULL_ROCK,
		                    [ADV_HUB_THE_LOST_RUINS] = RAMPAGE_RUINS,
		                    [ADV_HUB_GLACIER_PARK] = ROCKY_ROAD,
		                    [ADV_HUB_CITADEL_CITY] = NITRO_COURT},
		    .relicOnlyLevels = {SLIDE_COLISEUM, TURBO_TRACK},
		};
		AdventureRules_InitRetail(&s_retailRules, &source);
		AdventureRules_InitPads(s_pads, &source);
		s_retailRulesReady = true;
	}
	return &s_retailRules;
}

int AdventureSession_TokenColor(int level)
{
	return level >= 0 && level < ADV_RULES_RETAIL_LEVEL_COUNT ? data.metaDataLEV[level].ctrTokenGroupID : 0;
}

int AdventureSession_ChallengeKeys(int hub)
{
	return D232.keysNeededByHub[hub];
}

// Rebuilt only when the reward bits differ from the ones it was read from, so
// no write to them needs to announce itself.
static const struct AdventureProgress *AdventureSession_RetailProgress(void)
{
	const u32 *rewards = GAME_ADV_PROGRESS.rewards;
	if (!s_retailProgressReady || memcmp(s_retailProgressBits, rewards, sizeof(s_retailProgressBits)) != 0)
	{
		AdventureRetailBits_ReadProgress(rewards, AdventureSession_RetailRules(), &s_retailProgress);
		memcpy(s_retailProgressBits, rewards, sizeof(s_retailProgressBits));
		s_retailProgressReady = true;
	}
	return &s_retailProgress;
}

// A boss made available waits for the next arrival at a hub, where it is introduced.
enum AdventureBossIntro
{
	ADV_BOSS_INTRO_NONE,
	ADV_BOSS_INTRO_PENDING,
	ADV_BOSS_INTRO_PLAYING,
};

// Custom: the rules a slot was created with and what its player has collected under them.
static struct
{
	bool active;
	struct AdventureRules rules;
	struct AdventureProgress progress;
	bool padEntered;
	int enteredPad;
	// How far the introduction of each hub's boss has gone.
	uint8_t bossIntro[LOAD_ADV_HUB_COUNT];
} s_custom;

void *AdventureSession_State(void)
{
	return &s_custom;
}

int AdventureSession_StateSize(void)
{
	return (int)sizeof(s_custom);
}

bool AdventureSession_IsCustom(void)
{
	return s_custom.active;
}

const struct AdventureRules *AdventureSession_Rules(void)
{
	return s_custom.active ? &s_custom.rules : AdventureSession_RetailRules();
}

const struct AdventureProgress *AdventureSession_Progress(void)
{
	return s_custom.active ? &s_custom.progress : AdventureSession_RetailProgress();
}

void AdventureSession_BeginCustom(const struct AdventureRules *rules)
{
	memset(&s_custom, 0, sizeof(s_custom));
	s_custom.rules = *rules;
	s_custom.active = true;
}

void AdventureSession_ResumeCustom(const struct AdventureRules *rules, const struct AdventureSaveRecord *record)
{
	AdventureSession_BeginCustom(rules);
	AdventureSave_ToProgress(record, rules, &s_custom.progress);
}

static void AdventureSession_CustomSummary(struct AdventureSummary *summary)
{
	const struct AdventureRewardTotals *totals = AdventureProgress_Totals(&s_custom.progress);
	summary->trophies = totals->trophies;
	summary->keys = totals->keys;
	summary->relics = totals->sapphireRelics;
	summary->percent = AdventureProgress_Percent(AdventureProgress_CompletedCount(&s_custom.progress), AdventureRules_PositionTotal(&s_custom.rules));
}

void AdventureSession_ExportCustom(struct AdventureSaveRecord *record)
{
	AdventureSave_FromProgress(record, &s_custom.progress);
	AdventureSession_CustomSummary(&record->summary);
}

void AdventureSession_EndCustom(void)
{
	memset(&s_custom, 0, sizeof(s_custom));
}

bool AdventureSession_RequirementMet(int kind, int hub, int portal)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	return AdventureValidation_RequirementMet(rules, AdventureSession_Progress(), AdventureRules_FindEvent(rules, kind, hub, portal));
}

bool AdventureSession_Met(int event)
{
	return AdventureValidation_RequirementMet(AdventureSession_Rules(), AdventureSession_Progress(), event);
}

bool AdventureSession_Won(int event)
{
	return AdventureProgress_IsGranted(AdventureSession_Progress(), event, 0);
}

// The hub and portal of a pad; false for a level that is no pad.
static bool AdventureSession_PortalOfPad(int pad, int *hub, int *portal)
{
	AdventureSession_RetailRules();
	if (pad < 0 || pad >= ADV_RULES_PAD_COUNT || s_pads[pad].hub < 0)
	{
		return false;
	}
	*hub = s_pads[pad].hub;
	*portal = s_pads[pad].portal;
	return true;
}

int AdventureSession_PadEvent(int kind, int pad)
{
	int hub, portal;
	return AdventureSession_PortalOfPad(pad, &hub, &portal) ? AdventureRules_FindEvent(AdventureSession_Rules(), kind, hub, portal) : -1;
}

int AdventureSession_RaceDestination(int pad)
{
	static const int kinds[] = {ADV_EVENT_TROPHY_RACE, ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_RELIC_RACE, ADV_EVENT_CRYSTAL_ARENA};
	for (int i = 0; i < (int)(sizeof(kinds) / sizeof(kinds[0])); i++)
	{
		int event = AdventureSession_PadEvent(kinds[i], pad);
		if (event >= 0)
		{
			return AdventureSession_Rules()->events[event].level;
		}
	}
	return pad;
}

int AdventureSession_PadTokenColor(int pad)
{
	int event = AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, pad);
	if (event < 0)
	{
		event = AdventureSession_PadEvent(ADV_EVENT_CRYSTAL_ARENA, pad);
	}
	const int color = event < 0 ? -1 : AdventureRules_TokenColor(AdventureSession_Rules()->events[event].positions[0]);
	return color >= 0 ? color : 0;
}

int AdventureSession_EnterPad(int pad)
{
	if (s_custom.active)
	{
		s_custom.padEntered = true;
		s_custom.enteredPad = pad;
	}
	return AdventureSession_RaceDestination(pad);
}

int AdventureSession_PadOfLevel(int level)
{
	// A level the entered pad does not play was reached some other way.
	bool entered = s_custom.active && s_custom.padEntered && AdventureSession_RaceDestination(s_custom.enteredPad) == level;
	return entered ? s_custom.enteredPad : level;
}

bool AdventureSession_UnlockProgress(int pad, struct AdventureUnlockProgress *result)
{
	struct AdventureClause clause;
	const struct AdventureRules *rules = AdventureSession_Rules();
	const struct AdventureProgress *progress = AdventureSession_Progress();
	int hub, portal;
	int event = AdventureSession_PortalOfPad(pad, &hub, &portal) ? AdventureProgress_PortalUnlockEvent(progress, rules, hub, portal) : -1;
	if (event < 0 || !AdventureRules_UnlockClause(&rules->eventRequirement[event], &clause))
	{
		return false;
	}
	result->counter = clause.counter;
	result->needed = clause.amount;
	result->owned = AdventureValidation_ClauseHave(progress, &clause);
	result->color = clause.counter == ADV_COUNTER_TOKEN_COLOR ? clause.arg : 0;
	return true;
}

int AdventureSession_FindDoor(int hubLevel, int id)
{
	return AdventureRules_FindDoor(AdventureSession_Rules(), AdventureRules_HubOfLevel(hubLevel), id);
}

bool AdventureSession_DoorOpen(int door)
{
	return AdventureProgress_IsDoorOpen(AdventureSession_Progress(), door);
}

bool AdventureSession_DoorRequirementMet(int door)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	return door >= 0 && door < ADV_RULES_DOOR_COUNT &&
	       AdventureValidation_RequirementSatisfied(rules, AdventureSession_Progress(), &rules->doors[door].requirement);
}

bool AdventureSession_DoorUnlockProgress(int door, struct AdventureUnlockProgress *result)
{
	struct AdventureClause clause;
	const struct AdventureRules *rules = AdventureSession_Rules();
	if (door < 0 || door >= ADV_RULES_DOOR_COUNT || !AdventureRules_UnlockClause(&rules->doors[door].requirement, &clause))
	{
		return false;
	}
	result->counter = clause.counter;
	result->needed = clause.amount;
	result->owned = AdventureValidation_ClauseHave(AdventureSession_Progress(), &clause);
	result->color = clause.counter == ADV_COUNTER_TOKEN_COLOR ? clause.arg : 0;
	return true;
}

void AdventureSession_OpenDoor(int door)
{
	if (s_custom.active)
	{
		AdventureProgress_OpenDoor(&s_custom.progress, door);
		return;
	}
	AdventureRetailBits_OpenDoor(GAME_ADV_PROGRESS.rewards, door);
}

int AdventureSession_BossEvent(int hubLevel)
{
	return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_BOSS, AdventureRules_HubOfLevel(hubLevel), ADV_RULES_OXIDE_PORTAL);
}

int AdventureSession_RelicBest(int level)
{
	int event = AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, level);
	for (int grade = ADV_RELIC_PLATINUM; grade >= ADV_RELIC_SAPPHIRE; grade--)
	{
		if (event >= 0 && AdventureProgress_IsGranted(AdventureSession_Progress(), event, grade))
		{
			return grade;
		}
	}
	return -1;
}

int AdventureSession_RelicNext(int level)
{
	int best = AdventureSession_RelicBest(level);
	return best >= ADV_RELIC_PLATINUM ? ADV_RELIC_PLATINUM : best + 1;
}

bool AdventureSession_FinaleWon(void)
{
	return AdventureSession_Won(AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0));
}

bool AdventureSession_AllRelicsOfGrade(int grade)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	for (int event = 0; event < rules->eventCount; event++)
	{
		if (rules->events[event].kind == ADV_EVENT_RELIC_RACE &&
		    !AdventureProgress_IsGranted(AdventureSession_Progress(), event, grade))
		{
			return false;
		}
	}
	return true;
}

bool AdventureSession_PadWon(int kind, int pad)
{
	return AdventureSession_Won(AdventureSession_PadEvent(kind, pad));
}

void AdventureSession_Summary(const u32 *rewards, struct AdventureSummary *summary)
{
	if (!AdventureSession_IsCustom())
	{
		AdventureRetailBits_Summary(rewards, summary);
		return;
	}
	AdventureSession_CustomSummary(summary);
}

static int AdventureSession_FinaleEvent(void)
{
	return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0);
}

bool AdventureSession_FinaleOffered(void)
{
	int event = AdventureSession_FinaleEvent();
	if (event < 0)
	{
		return false;
	}
	const struct AdventureRequirement *requirement = &AdventureSession_Rules()->eventRequirement[event];
	bool asksToCollect = false;
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		const struct AdventureClause *clause = &requirement->clauses[i];
		if (clause->counter == ADV_COUNTER_EVENT_WON)
		{
			continue;
		}
		if (AdventureValidation_ClauseHave(AdventureSession_Progress(), clause) < clause->amount)
		{
			return false;
		}
		asksToCollect = true;
	}
	// A finale that asks for nothing to collect follows the events it names.
	return asksToCollect || AdventureSession_Met(event);
}

bool AdventureSession_RelicBroughtFinale(void)
{
	if (!AdventureSession_FinaleOffered())
	{
		return false;
	}
	const struct AdventureRequirement *requirement = &AdventureSession_Rules()->eventRequirement[AdventureSession_FinaleEvent()];
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		if (requirement->clauses[i].counter == ADV_COUNTER_RELICS)
		{
			return AdventureValidation_ClauseHave(AdventureSession_Progress(), &requirement->clauses[i]) == requirement->clauses[i].amount;
		}
	}
	return false;
}

// Whether a hub's boss can be raced and is still to beat.
static bool AdventureSession_BossOpen(int hub)
{
	const int boss = AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL);
	return boss >= 0 && AdventureSession_Met(boss) && !AdventureSession_Won(boss);
}

static bool AdventureSession_GrantCustom(int event, int position)
{
	bool wasOpen[LOAD_ADV_HUB_COUNT];
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		wasOpen[hub] = AdventureSession_BossOpen(hub);
	}
	if (!AdventureProgress_Grant(&s_custom.progress, &s_custom.rules, event, position))
	{
		return false;
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		if (!wasOpen[hub] && AdventureSession_BossOpen(hub))
		{
			s_custom.bossIntro[hub] = ADV_BOSS_INTRO_PENDING;
		}
	}
	return true;
}

bool AdventureSession_PodiumOpensBoss(int hubLevel)
{
	// Only retail trophies count towards a retail boss, so any podium that finds it open
	// has just opened it.
	const int hub = AdventureRules_HubOfLevel(hubLevel);
	return AdventureSession_BossOpen(hub) && (!s_custom.active || s_custom.bossIntro[hub] != ADV_BOSS_INTRO_NONE);
}

// The hub whose boss is still to be introduced and can be walked into, or the one arrived at.
static int AdventureSession_HubToIntroduce(int arrival)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		// A hub the player cannot walk into could not be left either.
		if (s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PENDING && AdventureSession_BossOpen(hub) &&
		    AdventureValidation_RequirementSatisfied(&s_custom.rules, &s_custom.progress, &s_custom.rules.hubAccess[hub]))
		{
			return hub;
		}
	}
	return arrival;
}

int AdventureSession_ArriveAtHub(int level, s16 *podiumRewardID)
{
	const int arrival = AdventureRules_HubOfLevel(level);
	if (!s_custom.active || arrival < 0)
	{
		return level;
	}
	// The previous arrival is over, and its introductions with it.
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		if (s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PLAYING)
		{
			s_custom.bossIntro[hub] = ADV_BOSS_INTRO_NONE;
		}
	}
	// The scene of a boss just beaten belongs to the hub returned to.
	const bool beatBoss = *podiumRewardID != NOFUNC && s_podiumFromBoss;
	const bool stays = beatBoss || s_custom.bossIntro[arrival] == ADV_BOSS_INTRO_PENDING;
	const int hubLevel = GEM_STONE_VALLEY + (stays ? arrival : AdventureSession_HubToIntroduce(arrival));
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		if (s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PENDING)
		{
			s_custom.bossIntro[hub] = ADV_BOSS_INTRO_PLAYING;
		}
	}
	// The boss is introduced from a podium, which some races do not have.
	if (*podiumRewardID == NOFUNC && AdventureSession_PodiumOpensBoss(hubLevel))
	{
		*podiumRewardID = AdventureSession_ShowPrize();
	}
	return hubLevel;
}

bool AdventureSession_Grant(int event, int position)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	if (event < 0 || event >= rules->eventCount || AdventureProgress_IsGranted(AdventureSession_Progress(), event, position))
	{
		return false;
	}
	s_prize = rules->events[event].positions[position];
	s_prizeFromBoss = rules->events[event].kind == ADV_EVENT_BOSS;
	if (s_custom.active)
	{
		return AdventureSession_GrantCustom(event, position);
	}
	AdventureRetailBits_Grant(GAME_ADV_PROGRESS.rewards, &rules->events[event], position);
	return true;
}

int AdventureSession_ShowPrize(void)
{
	s_podiumKind = s_prize;
	s_podiumFromBoss = s_prizeFromBoss;
	return AdventureSession_PrizeModel(s_prize);
}

int AdventureSession_ShownPositions(int event)
{
	return s_custom.active ? AdventureSession_Rules()->events[event].positionCount : 1;
}

int AdventureSession_PrizeModel(int rewardKind)
{
	switch (rewardKind)
	{
	case ADV_REWARD_KIND_TROPHY: return STATIC_TROPHY;
	case ADV_REWARD_KIND_RELIC_SAPPHIRE:
	case ADV_REWARD_KIND_RELIC_GOLD:
	case ADV_REWARD_KIND_RELIC_PLATINUM: return STATIC_RELIC;
	case ADV_REWARD_KIND_KEY: return STATIC_KEY;
	default:
		if (AdventureRules_GemColor(rewardKind) >= 0)
		{
			return STATIC_GEM;
		}
		return AdventureRules_TokenColor(rewardKind) >= 0 ? STATIC_TOKEN : NOFUNC;
	}
}

bool AdventureSession_PodiumBeatBoss(void)
{
	return s_podiumFromBoss;
}

int AdventureSession_PodiumReward(void)
{
	return s_podiumKind;
}

int AdventureSession_PodiumColor(void)
{
	const int tokenColor = AdventureRules_TokenColor(s_podiumKind);
	return tokenColor >= 0 ? tokenColor : AdventureRules_GemColor(s_podiumKind);
}

bool AdventureSession_GrantPad(int kind, int pad, int position)
{
	return AdventureSession_Grant(AdventureSession_PadEvent(kind, pad), position);
}

int AdventureSession_BossEventByID(int bossID)
{
	if (bossID == ADV_BOSS_ID_OXIDE_FINAL)
	{
		return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_FINAL_BOSS, ADV_HUB_FINAL, 0);
	}
	int hub = bossID < ADV_REWARD_BOSS_KEY_COUNT ? ADV_HUB_N_SANITY_BEACH + bossID : ADV_HUB_GEM_STONE_VALLEY;
	return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_BOSS, hub, ADV_RULES_OXIDE_PORTAL);
}

bool AdventureSession_GrantBoss(int bossID)
{
	if (bossID == ADV_BOSS_ID_OXIDE_FINAL)
	{
		AdventureSession_Grant(AdventureSession_BossEventByID(ADV_BOSS_ID_OXIDE), 0);
	}
	return AdventureSession_Grant(AdventureSession_BossEventByID(bossID), 0);
}
