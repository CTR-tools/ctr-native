#ifndef ADVENTURE_SESSION_H
#define ADVENTURE_SESSION_H

// The adventure the current slot plays: which rules apply and how far the player
// has got. Consumers ask it about portals and rewards without knowing which kind
// of adventure that is.

#include "AdventureProgress.h"

// The boss IDs a boss race carries: the hub bosses, Oxide, and Oxide's final challenge. An ID
// stands for the garage, whoever races from it: rewards and difficulty follow it.
enum
{
	ADV_BOSS_ID_CITADEL_CITY = ADV_REWARD_BOSS_KEY_COUNT - 1,
	ADV_BOSS_ID_OXIDE,
	ADV_BOSS_ID_OXIDE_FINAL,
};

const struct AdventureRules *AdventureSession_Rules(void);

// The original campaign, whichever adventure is active.
const struct AdventureRules *AdventureSession_RetailRules(void);
int AdventureSession_TokenColor(int level);

// Progress read against AdventureSession_Rules, current with the slot's saved rewards.
const struct AdventureProgress *AdventureSession_Progress(void);

// The event of a kind at the pad the game numbers so, or -1. A pad is the game's name for a
// portal; the rules know only hubs and portals.
int AdventureSession_PadEvent(int kind, int pad);

// What a pad plays: the track of its races, its crystal arena, or a gem cup by the number of the
// cup's own pad. Other pads play the track of their own number.
int AdventureSession_RaceDestination(int pad);

// The track of a gem cup's race, both counted from 0.
int AdventureSession_CupTrack(int cup, int race);

// How many laps a race lasts, in a gem cup or on its own.
int AdventureSession_RaceLaps(bool inCup);

// The hub level a gem cup was entered from, where it returns.
int AdventureSession_CupHub(void);

// Surprise Mode: a custom adventure can keep the same secrets about all its portals when it
// starts. Garages never hide who waits there, only their rewards.
void AdventureSession_HidePortals(struct AdventureSecrets secrets);
// Whether where a pad leads, or the reward at a position of an event, is still a secret.
bool AdventureSession_PadHidden(int pad);
bool AdventureSession_RewardHidden(int event, int position);

// The player goes through a pad: returns the track to load and remembers the pad.
int AdventureSession_EnterPad(int pad);

// The pad that a race on `level` was entered from, which holds its rewards. Retail numbers
// every pad after its track; a custom pad may play another one.
int AdventureSession_PadOfLevel(int level);
// The loss counter belongs to the entered pad, even when several pads play the same track.
int AdventureSession_RaceLosses(int level);
void AdventureSession_RecordRace(int level, bool won);

// Reward shown at the end of a CTR or crystal challenge.
int AdventureSession_ChallengeReward(int pad);
// The event identifying the current portal activation, or -1 for an empty pad.
int AdventureSession_PadActivation(int pad);

// The model that shows a reward, NOFUNC for a position that gives nothing.
int AdventureSession_PrizeModel(int rewardKind);

// How many reward positions of an event its pad shows: the first in the retail adventure, all
// of them in a custom one.
int AdventureSession_ShownPositions(int event);

// The boss event of a hub level; -1 for another level.
int AdventureSession_BossEvent(int hubLevel);

// Whether the portal allows entry and whether the first reward has been collected.
bool AdventureSession_Met(int event);
bool AdventureSession_Won(int event);

// One thing a gate asks to be collected: the counter, how much is held and how much is needed.
struct AdventureUnlockProgress
{
	int counter;
	int owned;
	int needed;
	// The token color asked for, when the counter is a color's tokens.
	int color;
};

// What a pad's current activation is still missing first. False for a pad without events or
// unlocks.
bool AdventureSession_UnlockProgress(int pad, struct AdventureUnlockProgress *result);

// Everything a pad's current activation asks to be collected, whether or not it is held yet.
// Returns how many.
int AdventureSession_PadRequirements(int pad, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES]);

// The same for the boss garage of a hub level and for a door, by index. The retail adventure
// shows nothing there, so it has none to return.
int AdventureSession_ShownBossRequirements(int hubLevel, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES]);
int AdventureSession_ShownDoorRequirements(int door, struct AdventureUnlockProgress results[ADV_RULES_MAX_CLAUSES]);

// Doors, by index from AdventureSession_FindDoor, given the hub level a door stands in and its instance ID. `OpenDoor` records that the player has
// seen the door open; a door's requirement is read through its unlock progress.
int AdventureSession_FindDoor(int hubLevel, int id);
bool AdventureSession_DoorOpen(int door);
bool AdventureSession_DoorRequirementMet(int door);
bool AdventureSession_DoorUnlockProgress(int door, struct AdventureUnlockProgress *result);
void AdventureSession_OpenDoor(int door);

// The best relic grade owned on a track, or -1, and the grade its next relic would be.
int AdventureSession_RelicBest(int level);
int AdventureSession_RelicNext(int level);
// Retail counts the best relic per track. Custom adventures count each actual prize.
void AdventureSession_RelicCounts(int counts[ADV_RULES_RELIC_GRADE_COUNT]);

// Whether the final boss was beaten, and whether every relic race has a relic of the grade.
bool AdventureSession_FinaleWon(void);
bool AdventureSession_AllRelicsOfGrade(int grade);

// Whether the event of a kind standing on a pad was won. A gem cup's pad is its synthetic
// level.
bool AdventureSession_PadWon(int kind, int pad);

// The active adventure's counts and completion percent: the retail sum of `rewards` for the
// retail adventure, what was collected under its own rules for a custom one.
void AdventureSession_Summary(const u32 *rewards, struct AdventureSummary *summary);

// Whether Oxide's garage holds the final challenge: everything it asks to be collected is
// there, whether or not the first race was won.
bool AdventureSession_FinaleOffered(void);

// Whether the prize on the podium introduces the final challenge: in the retail adventure, the
// relic that brought it; in a custom one, the first prize once it is open, the first race won.
bool AdventureSession_PodiumBringsFinale(void);

// Awards one reward position of the active adventure. True only when it was not owned
// before, so the caller shows the prize once.
bool AdventureSession_Grant(int event, int position);
bool AdventureSession_GrantPad(int kind, int pad, int position);

// The level a load really goes to. Arriving at a hub with a prize while a custom boss waits to be
// introduced leads to that boss's hub, and puts the prize on a podium when the race had none.
int AdventureSession_ArriveAtHub(int level, s16 *podiumRewardID);

// Consumes the custom reward animation for an arrival without a podium.
int AdventureSession_TakeHudPrize(void);

struct AdventureAward
{
	uint8_t rewards[ADV_RULES_MAX_POSITIONS];
	uint8_t count;
	bool fromBoss;
};

struct AdventurePodium
{
	struct AdventureAward award;
	bool flying[ADV_RULES_MAX_POSITIONS];
};

// Returns the highest newly earned tier, or -1. Retail shows only that tier.
int AdventureSession_GrantRelics(int pad, int tier, bool *newSapphire);
const struct AdventureAward *AdventureSession_Award(void);
const struct AdventurePodium *AdventureSession_Podium(void);
void AdventureSession_SetFlying(int index, bool flying);
bool AdventureSession_IsFlying(int index);

// Snapshot the award and return its representative model for the scene transition.
int AdventureSession_ShowPrize(void);
int AdventureSession_PodiumReward(void);
// Whether the podium rewards a first win against a boss.
bool AdventureSession_PodiumBeatBoss(void);
// Whether Gem Stone Valley's boss is to be introduced after Citadel City's is beaten: always in the
// retail adventure, only once they can be raced in a custom one.
bool AdventureSession_ValleyBossAwaits(void);
// Whether the boss of a hub has become available with the reward now being shown there.
bool AdventureSession_PodiumOpensBoss(int hubLevel);

// A boss race's event, from the boss ID the race carries.
int AdventureSession_BossEventByID(int bossID);

// Who waits in the garage of a boss ID and with whose weapons.
const struct AdventureBoss *AdventureSession_Boss(int bossID);
// The track an original boss races on, which their weapons are laid out for.
int AdventureSession_BossHomeTrack(int boss);
// The boss ID the racer of a garage has in the original campaign, which picks their texts and
// sounds. Anyone else takes the sounds of the garage's own boss.
int AdventureSession_BossIdentity(int bossID);

// Awards a won boss race; true when that boss had not been beaten. The final challenge
// also counts as the first win over Oxide.
bool AdventureSession_GrantBoss(int bossID);

// The active adventure is the retail one until a custom one begins. A custom adventure
// keeps its own rules and progress, apart from the retail reward bits.
struct AdventureSaveRecord;
struct AdventureOrigin;
struct NativeAdventureDetails;
void AdventureSession_BeginCustom(const struct AdventureRules *rules);
void AdventureSession_BeginRandomized(const struct AdventureRules *rules);
// Replaces the rules of the new adventure. It keeps its name, but no longer counts as randomized.
void AdventureSession_Customize(const struct AdventureRules *rules);
void AdventureSession_ResumeCustom(const struct AdventureRules *rules, const struct AdventureSaveRecord *record);
bool AdventureSession_IsCustom(void);
// Where the active custom adventure came from; NULL for the retail one.
const struct AdventureOrigin *AdventureSession_Origin(void);
// What the new adventure is called: empty until it is loaded or saved with a name.
const struct NativeAdventureDetails *AdventureSession_Details(void);
void AdventureSession_SetDetails(const struct NativeAdventureDetails *details);
// Fills the record of the active custom adventure.
void AdventureSession_ExportCustom(struct AdventureSaveRecord *record);
void AdventureSession_EndCustom(void);

// The adventure state that lives outside the game's memory, for quick states.
void *AdventureSession_State(void);
int AdventureSession_StateSize(void);

#endif
