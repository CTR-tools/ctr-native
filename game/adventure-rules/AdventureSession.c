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
		    .bossLevels = {AH_BOSS_RACE_LEVELS},
		    .relicOnlyLevels = {SLIDE_COLISEUM, TURBO_TRACK},
		    .cupTrackIDs = data.advCupTrackIDs,
		};
		AdventureRules_InitRetail(&s_retailRules, &source);
		AdventureRules_InitPads(s_pads, &source);
		s_retailRulesReady = true;
	}
	return &s_retailRules;
}

int AdventureSession_TokenColor(int level)
{
	// Custom tracks have no color of their own, so they share all of them out.
	return level >= 0 && level < ADV_RULES_RETAIL_LEVEL_COUNT ? data.metaDataLEV[level].ctrTokenGroupID : level % ADV_RULES_TOKEN_COLOR_COUNT;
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

// A boss made available, or their final challenge, waits for the next prize shown in a hub that can
// introduce it.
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
	struct AdventureOrigin origin;
	struct AdventureRules rules;
	struct AdventureProgress progress;
	struct AdventureAward pending;
	struct AdventurePodium podium;
	bool hudPrizePending;
	bool padEntered;
	int enteredPad;
	// How far the introduction of each hub's boss has gone.
	uint8_t bossIntro[LOAD_ADV_HUB_COUNT];
	uint8_t finaleIntro;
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

void AdventureSession_BeginRandomized(const struct AdventureRules *rules)
{
	AdventureSession_BeginCustom(rules);
	s_custom.origin.randomized = true;
}

void AdventureSession_Customize(const struct AdventureRules *rules)
{
	const struct NativeAdventureDetails details = s_custom.origin.details;
	AdventureSession_BeginCustom(rules);
	s_custom.origin.details = details;
}

const struct AdventureOrigin *AdventureSession_Origin(void)
{
	return s_custom.active ? &s_custom.origin : NULL;
}

const struct NativeAdventureDetails *AdventureSession_Details(void)
{
	return &s_custom.origin.details;
}

void AdventureSession_SetDetails(const struct NativeAdventureDetails *details)
{
	s_custom.origin.details = *details;
}

void AdventureSession_ResumeCustom(const struct AdventureRules *rules, const struct AdventureSaveRecord *record)
{
	AdventureSession_BeginCustom(rules);
	AdventureSave_ToProgress(record, rules, &s_custom.progress);
	s_custom.origin = record->origin;
}

static void AdventureSession_CustomSummary(struct AdventureSummary *summary)
{
	const struct AdventureRewardTotals *totals = &s_custom.progress.totals;
	summary->trophies = totals->trophies;
	summary->keys = totals->keys;
	summary->relics = totals->sapphireRelics;
	summary->percent = AdventureProgress_Percent(s_custom.progress.completed, s_custom.rules.positionTotal);
}

void AdventureSession_ExportCustom(struct AdventureSaveRecord *record)
{
	AdventureSave_FromProgress(record, &s_custom.progress);
	AdventureSession_CustomSummary(&record->summary);
	record->origin = s_custom.origin;
}

void AdventureSession_EndCustom(void)
{
	memset(&s_custom, 0, sizeof(s_custom));
}

static const struct AdventureRequirement *AdventureSession_EventGate(int event)
{
	if (event < 0)
	{
		return NULL;
	}
	return s_custom.active ? AdventureValidation_EventGate(&s_custom.rules, &s_custom.progress, event)
	                       : AdventureRules_Access(AdventureSession_Rules(), event);
}

bool AdventureSession_Met(int event)
{
	const struct AdventureRequirement *gate = AdventureSession_EventGate(event);
	return gate != NULL && AdventureValidation_RequirementSatisfied(AdventureSession_Rules(), AdventureSession_Progress(), gate);
}

bool AdventureSession_Won(int event)
{
	return AdventureProgress_IsGranted(AdventureSession_Progress(), event, 0);
}

static const struct AdventurePortal *AdventureSession_PortalOfPad(int pad)
{
	AdventureSession_RetailRules();
	if (pad < 0 || pad >= ADV_RULES_PAD_COUNT || s_pads[pad].hub < 0)
	{
		return NULL;
	}
	return &AdventureSession_Rules()->portals[s_pads[pad].hub][s_pads[pad].portal];
}

int AdventureSession_PadEvent(int kind, int pad)
{
	const struct AdventurePortal *portal = AdventureSession_PortalOfPad(pad);
	return portal && kind >= 0 && kind < ADV_EVENT_KIND_COUNT ? portal->events[kind] : -1;
}

int AdventureSession_RaceDestination(int pad)
{
	const struct AdventurePortal *portal = AdventureSession_PortalOfPad(pad);
	return portal && portal->level >= 0 ? portal->level : pad;
}

int AdventureSession_CupTrack(int cup, int race)
{
	return AdventureSession_Rules()->cupTracks[cup][race];
}

int AdventureSession_RaceLaps(bool inCup)
{
	return inCup && AdventureSession_Rules()->oneLapCups ? 1 : ADV_RULES_RACE_LAPS;
}

int AdventureSession_CupHub(void)
{
	// Builds the table of pads if nothing has yet.
	AdventureSession_RetailRules();
	return s_custom.active && s_custom.padEntered ? GEM_STONE_VALLEY + s_pads[s_custom.enteredPad].hub : GEM_STONE_VALLEY;
}

int AdventureSession_ChallengeReward(int pad)
{
	int event = AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, pad);
	if (event < 0)
	{
		event = AdventureSession_PadEvent(ADV_EVENT_CRYSTAL_ARENA, pad);
	}
	return event < 0 ? ADV_REWARD_KIND_TOKEN_RED : AdventureSession_Rules()->events[event].positions[0];
}

void AdventureSession_HidePortals(struct AdventureSecrets secrets)
{
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		for (int portal = 0; portal < ADV_RULES_PORTAL_LOOKUP_COUNT; portal++)
		{
			s_custom.progress.secrets[hub][portal] = (struct AdventureSecrets){
				.destination = secrets.destination && portal != ADV_RULES_OXIDE_PORTAL,
				.rewards = secrets.rewards,
			};
		}
	}
}

bool AdventureSession_PadHidden(int pad)
{
	return s_custom.active && AdventureSession_PortalOfPad(pad) != NULL && s_custom.progress.secrets[s_pads[pad].hub][s_pads[pad].portal].destination;
}

bool AdventureSession_RewardHidden(int event, int position)
{
	if (!s_custom.active || event < 0)
	{
		return false;
	}
	const struct AdventureEvent *entry = &s_custom.rules.events[event];
	const struct AdventureSecrets *secrets = &s_custom.progress.secrets[entry->hub][entry->portal];
	return secrets->destination || (secrets->rewards && !AdventureProgress_IsGranted(&s_custom.progress, event, position));
}

int AdventureSession_EnterPad(int pad)
{
	if (s_custom.active)
	{
		s_custom.padEntered = true;
		s_custom.enteredPad = pad;
		if (AdventureSession_PortalOfPad(pad) != NULL)
		{
			s_custom.progress.secrets[s_pads[pad].hub][s_pads[pad].portal].destination = false;
		}
	}
	return AdventureSession_RaceDestination(pad);
}

int AdventureSession_PadOfLevel(int level)
{
	// A level the entered pad does not play was reached some other way.
	bool entered = s_custom.active && s_custom.padEntered && AdventureSession_RaceDestination(s_custom.enteredPad) == level;
	return entered ? s_custom.enteredPad : level;
}

static s8 *AdventureSession_RaceLossCounter(int level)
{
	const int pad = AdventureSession_PadOfLevel(level);
	if (pad >= 0 && pad < ADV_REWARD_RELIC_TRACK_COUNT)
	{
		return &GAME_ADV_PROGRESS.timesLostRacePerLev[pad];
	}
	const int cup = AdventureRules_CupOfLevel(pad);
	if (cup >= 0)
	{
		return &GAME_ADV_PROGRESS.timesLostCupRace[cup];
	}
	if (s_custom.active && AdventureSession_PortalOfPad(pad) && s_pads[pad].portal == ADV_RULES_ARENA_PORTAL)
	{
		return &s_custom.progress.arenaLosses[s_pads[pad].hub];
	}
	return NULL;
}

int AdventureSession_RaceLosses(int level)
{
	const s8 *counter = AdventureSession_RaceLossCounter(level);
	return counter ? *counter : 0;
}

void AdventureSession_RecordRace(int level, bool won)
{
	s8 *counter = AdventureSession_RaceLossCounter(level);
	if (counter && (won || *counter < ADV_SAVE_MAX_LOSSES))
	{
		*counter = won ? 0 : *counter + 1;
	}
}

static struct AdventureUnlockProgress AdventureSession_DescribeClause(const struct AdventureClause *clause)
{
	return (struct AdventureUnlockProgress){
		.counter = clause->counter,
		.needed = clause->amount,
		.owned = AdventureValidation_ClauseHave(AdventureSession_Progress(), clause),
		.color = clause->counter == ADV_COUNTER_TOKEN_COLOR ? clause->arg : 0,
	};
}

static bool AdventureSession_DescribeUnlock(const struct AdventureRequirement *requirement, struct AdventureUnlockProgress *result)
{
	struct AdventureClause clause;
	if (requirement == NULL || !AdventureRules_UnlockClause(requirement, &clause))
	{
		return false;
	}
	const struct AdventureProgress *progress = AdventureSession_Progress();
	for (int i = 0; i < requirement->clauseCount; i++)
	{
		const struct AdventureClause *candidate = &requirement->clauses[i];
		if (candidate->counter != ADV_COUNTER_EVENT_WON && AdventureValidation_ClauseHave(progress, candidate) < candidate->amount)
		{
			clause = *candidate;
			break;
		}
	}
	*result = AdventureSession_DescribeClause(&clause);
	return true;
}

int AdventureSession_PadActivation(int pad)
{
	const struct AdventurePortal *portal = AdventureSession_PortalOfPad(pad);
	return portal ? AdventureProgress_PortalUnlockEvent(AdventureSession_Progress(), portal) : -1;
}

bool AdventureSession_UnlockProgress(int pad, struct AdventureUnlockProgress *result)
{
	return AdventureSession_DescribeUnlock(AdventureSession_EventGate(AdventureSession_PadActivation(pad)), result);
}

static int AdventureSession_DescribeGate(const struct AdventureRequirement *gate, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES])
{
	int count = 0;
	for (int i = 0; gate != NULL && i < gate->clauseCount; i++)
	{
		if (gate->clauses[i].counter != ADV_COUNTER_EVENT_WON && gate->clauses[i].amount > 0)
		{
			results[count++] = AdventureSession_DescribeClause(&gate->clauses[i]);
		}
	}
	return count;
}

int AdventureSession_PadRequirements(int pad, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES])
{
	return AdventureSession_DescribeGate(AdventureSession_EventGate(AdventureSession_PadActivation(pad)), results);
}

int AdventureSession_ShownBossRequirements(int hubLevel, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES])
{
	return s_custom.active ? AdventureSession_DescribeGate(AdventureSession_EventGate(AdventureSession_BossEvent(hubLevel)), results) : 0;
}

int AdventureSession_ShownDoorRequirements(int door, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES])
{
	const bool shown = s_custom.active && door >= 0 && door < ADV_RULES_DOOR_COUNT;
	return shown ? AdventureSession_DescribeGate(&s_custom.rules.doors[door].requirement, results) : 0;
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
	return door >= 0 && door < ADV_RULES_DOOR_COUNT &&
	       AdventureSession_DescribeUnlock(&AdventureSession_Rules()->doors[door].requirement, result);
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

void AdventureSession_RelicCounts(int counts[ADV_RULES_RELIC_GRADE_COUNT])
{
	if (s_custom.active)
	{
		const struct AdventureRewardTotals *totals = &s_custom.progress.totals;
		counts[ADV_RELIC_SAPPHIRE] = totals->sapphireRelics;
		counts[ADV_RELIC_GOLD] = totals->goldRelics;
		counts[ADV_RELIC_PLATINUM] = totals->platinumRelics;
		return;
	}

	memset(counts, 0, ADV_RULES_RELIC_GRADE_COUNT * sizeof(*counts));
	for (int pad = 0; pad < ADV_REWARD_RELIC_TRACK_COUNT; pad++)
	{
		const int best = AdventureSession_RelicBest(pad);
		if (best >= ADV_RELIC_SAPPHIRE)
		{
			counts[best]++;
		}
	}
}

int AdventureSession_RelicNext(int level)
{
	int best = AdventureSession_RelicBest(level);
	return best >= ADV_RELIC_PLATINUM ? ADV_RELIC_PLATINUM : best + 1;
}

static int AdventureSession_FinaleEvent(void)
{
	return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_FINAL_BOSS, ADV_HUB_GEM_STONE_VALLEY, ADV_RULES_OXIDE_PORTAL);
}

bool AdventureSession_FinaleWon(void)
{
	return AdventureSession_Won(AdventureSession_FinaleEvent());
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

bool AdventureSession_FinaleOffered(void)
{
	int event = AdventureSession_FinaleEvent();
	if (s_custom.active || event < 0)
	{
		return AdventureSession_Met(event);
	}
	// Retail allows the rematch as soon as all relics are collected.
	return AdventureSession_Progress()->totals.sapphireRelics >= ADV_OXIDE_FINAL_RELIC_COUNT;
}

static bool AdventureSession_FinaleOpen(void)
{
	return AdventureSession_FinaleOffered() && !AdventureSession_FinaleWon();
}

bool AdventureSession_PodiumBringsFinale(void)
{
	if (!AdventureSession_FinaleOpen())
	{
		return false;
	}
	if (s_custom.active)
	{
		return s_custom.finaleIntro == ADV_BOSS_INTRO_PLAYING;
	}
	if (AdventureSession_PrizeModel(AdventureSession_PodiumReward()) != STATIC_RELIC)
	{
		return false;
	}
	const struct AdventureRequirement *requirement = AdventureRules_Access(AdventureSession_Rules(), AdventureSession_FinaleEvent());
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
	// Its introduction takes the player there, so a custom adventure must also let them in.
	const bool accessible = !s_custom.active || AdventureValidation_EventOpen(&s_custom.rules, &s_custom.progress, boss);
	return boss >= 0 && accessible && AdventureSession_Met(boss) && !AdventureSession_Won(boss);
}

static int AdventureSession_GrantCustom(int event, int position, int *through)
{
	bool wasOpen[LOAD_ADV_HUB_COUNT];
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		wasOpen[hub] = AdventureSession_BossOpen(hub);
	}
	const bool finaleWasOpen = AdventureSession_FinaleOpen();
	const int count = through ? AdventureProgress_GrantThrough(&s_custom.progress, &s_custom.rules, event, position, through)
	                          : AdventureProgress_Grant(&s_custom.progress, &s_custom.rules, event, position);
	if (!count)
	{
		return 0;
	}
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		if (!wasOpen[hub] && AdventureSession_BossOpen(hub))
		{
			s_custom.bossIntro[hub] = ADV_BOSS_INTRO_PENDING;
		}
	}
	if (!finaleWasOpen && AdventureSession_FinaleOpen())
	{
		s_custom.finaleIntro = ADV_BOSS_INTRO_PENDING;
	}
	return count;
}

bool AdventureSession_PodiumOpensBoss(int hubLevel)
{
	// Only retail trophies count towards a retail boss, so any podium that finds it open
	// has just opened it.
	const int hub = AdventureRules_HubOfLevel(hubLevel);
	return AdventureSession_BossOpen(hub) && (!s_custom.active || s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PLAYING);
}

static bool AdventureSession_CanIntroduce(int hub)
{
	// A hub the player cannot walk into could not be left either.
	return s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PENDING && AdventureSession_BossOpen(hub);
}

bool AdventureSession_ValleyBossAwaits(void)
{
	return !s_custom.active || AdventureSession_CanIntroduce(ADV_HUB_GEM_STONE_VALLEY);
}

// Introduces one boss, that of the hub arrived at if possible, and returns the hub to load for it.
static int AdventureSession_IntroduceBoss(int arrival, bool staysThere)
{
	const int hubs = staysThere ? 1 : LOAD_ADV_HUB_COUNT;
	for (int i = 0; i < hubs; i++)
	{
		const int hub = (arrival + i) % LOAD_ADV_HUB_COUNT;
		if (AdventureSession_CanIntroduce(hub))
		{
			s_custom.bossIntro[hub] = ADV_BOSS_INTRO_PLAYING;
			return hub;
		}
	}
	return arrival;
}

// Scenes start from a podium, so an arrival with nothing to show introduces nobody. Returns the
// hub to load.
static int AdventureSession_Introduce(int arrival, s16 *podiumRewardID)
{
	const struct AdventureAward *pending = &s_custom.pending;
	const bool pendingPrize = pending->count && AdventureSession_PrizeModel(pending->rewards[pending->count - 1]) != NOFUNC;
	if (*podiumRewardID == NOFUNC && !pendingPrize)
	{
		return arrival;
	}
	// The scene of a boss just beaten belongs to the hub returned to.
	const bool beatBoss = *podiumRewardID != NOFUNC && AdventureSession_PodiumBeatBoss();
	const int hub = AdventureSession_IntroduceBoss(arrival, beatBoss);
	const bool bossPlays = s_custom.bossIntro[hub] == ADV_BOSS_INTRO_PLAYING;
	if (!bossPlays && !beatBoss && s_custom.finaleIntro == ADV_BOSS_INTRO_PENDING && AdventureSession_FinaleOpen())
	{
		s_custom.finaleIntro = ADV_BOSS_INTRO_PLAYING;
	}
	// Some races have no podium of their own.
	if (*podiumRewardID == NOFUNC && (bossPlays || s_custom.finaleIntro == ADV_BOSS_INTRO_PLAYING))
	{
		*podiumRewardID = AdventureSession_ShowPrize();
	}
	return hub;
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
	if (s_custom.finaleIntro == ADV_BOSS_INTRO_PLAYING)
	{
		s_custom.finaleIntro = ADV_BOSS_INTRO_NONE;
	}
	const int hubLevel = GEM_STONE_VALLEY + AdventureSession_Introduce(arrival, podiumRewardID);
	s_custom.hudPrizePending = *podiumRewardID == NOFUNC && s_custom.pending.count != 0;
	if (s_custom.hudPrizePending)
	{
		AdventureSession_ShowPrize();
	}
	s_custom.pending = (struct AdventureAward){0};
	return hubLevel;
}

int AdventureSession_TakeHudPrize(void)
{
	if (!s_custom.hudPrizePending)
	{
		return NOFUNC;
	}
	s_custom.hudPrizePending = false;
	return AdventureSession_PrizeModel(AdventureSession_PodiumReward());
}

bool AdventureSession_Grant(int event, int position)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	if (event < 0 || event >= rules->eventCount || position < 0 || position >= rules->events[event].positionCount ||
	    AdventureProgress_IsGranted(AdventureSession_Progress(), event, position))
	{
		return false;
	}
	if (s_custom.active)
	{
		if (!AdventureSession_GrantCustom(event, position, NULL))
		{
			return false;
		}
	}
	else
	{
		AdventureRetailBits_Grant(GAME_ADV_PROGRESS.rewards, rules, event, position);
	}
	const int reward = rules->events[event].positions[position];
	s_custom.pending = (struct AdventureAward){
		.rewards = {reward},
		.count = reward != ADV_REWARD_KIND_NONE,
		.fromBoss = rules->events[event].kind == ADV_EVENT_BOSS,
	};
	return true;
}

int AdventureSession_GrantRelics(int pad, int tier, bool *newSapphire)
{
	const int event = AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, pad);
	int grades[ADV_RULES_RELIC_GRADE_COUNT];
	int count = 0;
	if (s_custom.active)
	{
		count = AdventureSession_GrantCustom(event, tier, grades);
		s_custom.pending = (struct AdventureAward){0};
		for (int i = 0; i < count; i++)
		{
			const int reward = s_custom.rules.events[event].positions[grades[i]];
			if (reward != ADV_REWARD_KIND_NONE)
			{
				s_custom.pending.rewards[s_custom.pending.count++] = reward;
			}
		}
	}
	else
	{
		for (int grade = ADV_RELIC_SAPPHIRE; grade <= tier && grade < ADV_RULES_RELIC_GRADE_COUNT; grade++)
		{
			if (AdventureSession_Grant(event, grade))
			{
				grades[count++] = grade;
			}
		}
	}
	*newSapphire = count && grades[0] == ADV_RELIC_SAPPHIRE;
	return count ? grades[count - 1] : -1;
}

int AdventureSession_ShowPrize(void)
{
	s_custom.podium = (struct AdventurePodium){.award = s_custom.pending};
	return AdventureSession_PrizeModel(AdventureSession_PodiumReward());
}

const struct AdventureAward *AdventureSession_Award(void)
{
	return &s_custom.podium.award;
}

const struct AdventurePodium *AdventureSession_Podium(void)
{
	return &s_custom.podium;
}

void AdventureSession_SetFlying(int index, bool flying)
{
	s_custom.podium.flying[index] = flying;
}

bool AdventureSession_IsFlying(int index)
{
	return s_custom.podium.flying[index];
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
	return s_custom.podium.award.fromBoss;
}

int AdventureSession_PodiumReward(void)
{
	const struct AdventureAward *award = AdventureSession_Award();
	return award->count ? award->rewards[award->count - 1] : ADV_REWARD_KIND_NONE;
}

bool AdventureSession_GrantPad(int kind, int pad, int position)
{
	return AdventureSession_Grant(AdventureSession_PadEvent(kind, pad), position);
}

static int AdventureSession_BossHub(int bossID)
{
	return bossID < ADV_REWARD_BOSS_KEY_COUNT ? ADV_HUB_N_SANITY_BEACH + bossID : ADV_HUB_GEM_STONE_VALLEY;
}

int AdventureSession_BossEventByID(int bossID)
{
	if (bossID == ADV_BOSS_ID_OXIDE_FINAL)
	{
		return AdventureSession_FinaleEvent();
	}
	return AdventureRules_FindEvent(AdventureSession_Rules(), ADV_EVENT_BOSS, AdventureSession_BossHub(bossID), ADV_RULES_OXIDE_PORTAL);
}

const struct AdventureBoss *AdventureSession_Boss(int bossID)
{
	return &AdventureSession_Rules()->bosses[AdventureSession_BossHub(bossID)];
}

int AdventureSession_BossHomeTrack(int boss)
{
	return AdventureSession_RetailRules()->portals[boss][ADV_RULES_OXIDE_PORTAL].level;
}

int AdventureSession_BossIdentity(int bossID)
{
	const int original = AdventureRules_OriginalBoss(AdventureSession_Boss(bossID));
	if (original == ADV_BOSS_NONE)
	{
		return bossID;
	}
	if (original != ADV_BOSS_NITROS_OXIDE)
	{
		return original - ADV_BOSS_RIPPER_ROO;
	}
	return bossID == ADV_BOSS_ID_OXIDE_FINAL ? ADV_BOSS_ID_OXIDE_FINAL : ADV_BOSS_ID_OXIDE;
}

bool AdventureSession_GrantBoss(int bossID)
{
	if (bossID == ADV_BOSS_ID_OXIDE_FINAL)
	{
		AdventureSession_Grant(AdventureSession_BossEventByID(ADV_BOSS_ID_OXIDE), 0);
	}
	return AdventureSession_Grant(AdventureSession_BossEventByID(bossID), 0);
}
