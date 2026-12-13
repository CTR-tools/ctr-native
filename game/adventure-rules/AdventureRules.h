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
	// A portal that plays a track can offer a trophy race, a CTR challenge and a relic race.
	ADV_RULES_RACE_PORTAL_EVENTS = 3,
	// The portals that play a destination: the race tracks', the arenas' and the gem cups'.
	ADV_RULES_PORTAL_COUNT = ADV_REWARD_RELIC_TRACK_COUNT + ADV_REWARD_HUB_COUNT + ADV_REWARD_GEM_COUNT,
	// Any of them can come to play a track. Every hub has a garage, and Oxide's a final challenge.
	ADV_RULES_MAX_EVENTS = ADV_RULES_PORTAL_COUNT * ADV_RULES_RACE_PORTAL_EVENTS + LOAD_ADV_HUB_COUNT + 1,
	ADV_RULES_CUP_TOKENS_NEEDED = 4,
	ADV_RULES_CUP_RACE_COUNT = 4,
	// The hub doors are the retail door reward bits, in bit order.
	ADV_RULES_DOOR_COUNT = ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY + 1,
	// A hub's only door, which needs no instance ID to tell it from another.
	ADV_RULES_ANY_DOOR_ID = -1,
	// Keys the beach door to Glacier Park asks for; the game hardcodes it.
	ADV_RULES_BEACH_GLACIER_DOOR_KEYS = 2,
	// A hub's portals are numbered so that no two physical ones share a number: the race
	// portals, then the arena and Oxide's garage; Gem Stone Valley numbers its five cups from
	// 0 and its two relic-only portals after Oxide's garage.
	ADV_RULES_ARENA_PORTAL = ADV_RULES_HUB_PORTAL_COUNT,
	ADV_RULES_OXIDE_PORTAL = ADV_RULES_HUB_PORTAL_COUNT + 1,
	ADV_RULES_SLIDE_PORTAL = ADV_RULES_OXIDE_PORTAL + 1,
	ADV_RULES_TURBO_PORTAL = ADV_RULES_OXIDE_PORTAL + 2,
	// The game's own numbering of its pads: the race and battle levels, and the cups after them.
	ADV_RULES_PAD_COUNT = ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE + ADV_REWARD_GEM_COUNT,
	// Retail per-level tables are indexed by the race and battle levels, which precede the hubs.
	ADV_RULES_RETAIL_LEVEL_COUNT = GEM_STONE_VALLEY,
	ADV_RULES_MAX_CLAUSES = 4,
	ADV_RULES_FULL_PERCENT = 101,
	ADV_RULES_PORTAL_LOOKUP_COUNT = ADV_RULES_TURBO_PORTAL + 1,
};

// Hubs use the retail hub ID, which is the hub's level ID counted from Gem Stone
// Valley, so tables such as keysNeededByHub index by it directly.
enum AdventureHub
{
	ADV_HUB_GEM_STONE_VALLEY = GEM_STONE_VALLEY - GEM_STONE_VALLEY,
	ADV_HUB_N_SANITY_BEACH = N_SANITY_BEACH - GEM_STONE_VALLEY,
	ADV_HUB_THE_LOST_RUINS = THE_LOST_RUINS - GEM_STONE_VALLEY,
	ADV_HUB_GLACIER_PARK = GLACIER_PARK - GEM_STONE_VALLEY,
	ADV_HUB_CITADEL_CITY = CITADEL_CITY - GEM_STONE_VALLEY,
};

// The original bosses, named by the hub each one guards there.
enum AdventureBossName
{
	ADV_BOSS_NONE = -1,
	ADV_BOSS_NITROS_OXIDE = ADV_HUB_GEM_STONE_VALLEY,
	ADV_BOSS_RIPPER_ROO = ADV_HUB_N_SANITY_BEACH,
	ADV_BOSS_PAPU_PAPU = ADV_HUB_THE_LOST_RUINS,
	ADV_BOSS_KOMODO_JOE = ADV_HUB_GLACIER_PARK,
	ADV_BOSS_PINSTRIPE = ADV_HUB_CITADEL_CITY,
};

enum AdventureDoorIndex
{
	ADV_DOOR_BEACH_TO_GEMSTONE_VALLEY = ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY,
	ADV_DOOR_GEMSTONE_VALLEY_TO_CUPS = ADV_REWARD_DOOR_GEMSTONE_VALLEY_TO_CUPS - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY,
	ADV_DOOR_BEACH_TO_GLACIER_PARK = ADV_REWARD_DOOR_BEACH_TO_GLACIER_PARK - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY,
	ADV_DOOR_LOST_RUINS_TO_GLACIER_PARK = ADV_REWARD_DOOR_LOST_RUINS_TO_GLACIER_PARK - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY,
	ADV_DOOR_GLACIER_PARK_TO_CITADEL_CITY = ADV_REWARD_DOOR_GLACIER_PARK_TO_CITADEL_CITY - ADV_REWARD_DOOR_BEACH_TO_GEMSTONE_VALLEY,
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
	ADV_REWARD_KIND_TOKEN_RED,
	ADV_REWARD_KIND_TOKEN_GREEN,
	ADV_REWARD_KIND_TOKEN_BLUE,
	ADV_REWARD_KIND_TOKEN_YELLOW,
	ADV_REWARD_KIND_TOKEN_PURPLE,
	ADV_REWARD_KIND_RELIC_SAPPHIRE,
	ADV_REWARD_KIND_RELIC_GOLD,
	ADV_REWARD_KIND_RELIC_PLATINUM,
	ADV_REWARD_KIND_KEY,
	ADV_REWARD_KIND_GEM_RED,
	ADV_REWARD_KIND_GEM_GREEN,
	ADV_REWARD_KIND_GEM_BLUE,
	ADV_REWARD_KIND_GEM_YELLOW,
	ADV_REWARD_KIND_GEM_PURPLE,
	ADV_REWARD_KIND_FINALE,
	ADV_REWARD_KIND_COUNT,
};

// Relic grades order the reward positions of a relic race by time threshold.
enum AdventureRelicGrade
{
	ADV_RELIC_SAPPHIRE,
	ADV_RELIC_GOLD,
	ADV_RELIC_PLATINUM,
};

// Requirements only ever compare a non-consumable counter or a completed event
// against a threshold, so earning more can never lock anything again.
enum AdventureCounter
{
	ADV_COUNTER_TROPHIES,
	ADV_COUNTER_HUB_TROPHIES,
	// Sapphire relics, the ones a retail requirement asks for.
	ADV_COUNTER_RELICS,
	ADV_COUNTER_GOLD_RELICS,
	ADV_COUNTER_PLATINUM_RELICS,
	ADV_COUNTER_KEYS,
	ADV_COUNTER_GEMS,
	ADV_COUNTER_TOKENS,
	ADV_COUNTER_TOKEN_COLOR,
	ADV_COUNTER_EVENT_WON,
	ADV_COUNTER_COUNT,
};

struct AdventureClause
{
	uint8_t counter;
	// Hub for hub trophies, color for color tokens, event index for a won event.
	int8_t arg;
	int16_t amount;
};

struct AdventureRequirement
{
	int clauseCount;
	struct AdventureClause clauses[ADV_RULES_MAX_CLAUSES];
};

// A door between areas: it opens once its requirement is met and the player has seen
// it open, which is progress of its own and not derived from the requirement.
struct AdventureDoor
{
	// The hub the door stands in and the instance ID that tells it from the hub's others.
	int8_t hub;
	int16_t id;
	struct AdventureRequirement requirement;
};

struct AdventureEvent
{
	uint8_t kind;
	int8_t hub;
	int8_t portal;
	uint8_t positionCount;
	// The reward kind each position grants.
	uint8_t positions[ADV_RULES_MAX_POSITIONS];
};

enum AdventureActivation
{
	ADV_ACTIVATION_MAIN,
	ADV_ACTIVATION_CHALLENGE,
	ADV_ACTIVATION_COUNT,
};

struct AdventurePortal
{
	// What it plays: a track, an arena, or a gem cup by the game's number for its pad. -1 for nothing.
	int16_t level;
	int8_t events[ADV_EVENT_KIND_COUNT]; // -1 for absent events.
	struct AdventureRequirement access[ADV_ACTIVATION_COUNT];
};

// Who waits in a hub's garage and which original boss's weapons they use.
struct AdventureBoss
{
	// A racer of the game, which also stands in for a custom character that is not installed.
	uint8_t character;
	uint8_t weapons; // enum AdventureBossName
	// The identity of a custom character; empty for none.
	char custom[sizeof(((struct CustomCharacterSelection *)0)->identity)];
};

struct AdventureRules
{
	int eventCount;
	// Reward positions of all events, see RecountPositions.
	int positionTotal;
	struct AdventureEvent events[ADV_RULES_MAX_EVENTS];
	struct AdventurePortal portals[LOAD_ADV_HUB_COUNT][ADV_RULES_PORTAL_LOOKUP_COUNT];
	struct AdventureDoor doors[ADV_RULES_DOOR_COUNT];
	struct AdventureBoss bosses[LOAD_ADV_HUB_COUNT];
	// The tracks of each gem cup in racing order, wherever its portal is; -1 while it has none.
	int16_t cupTracks[ADV_REWARD_GEM_COUNT][ADV_RULES_CUP_RACE_COUNT];
};

// Inputs retail owns outside this module: the four hubs' race tracks in hub and portal
// order, the per-level token color group and trophies needed to open (ADV_RULES_RETAIL_LEVEL_COUNT entries), the keys
// each retail hub ID asks for, each hub's arena and boss track, the two relic-only levels, and
// the gem cups' tracks in cup and racing order.
struct AdventureRetailSource
{
	const int16_t *hubTrackIDs;
	const int16_t *tokenColorByLevel;
	const int16_t *trophiesToOpenByLevel;
	const int16_t *keysNeededByHubID;
	// By hub ID; Gem Stone Valley has none.
	int16_t arenaLevels[LOAD_ADV_HUB_COUNT];
	int16_t bossLevels[LOAD_ADV_HUB_COUNT];
	int16_t relicOnlyLevels[ADV_REWARD_RELIC_TRACK_COUNT - ADV_REWARD_RACE_TRACK_COUNT];
	const int *cupTrackIDs;
};

void AdventureRules_InitRetail(struct AdventureRules *rules, const struct AdventureRetailSource *source);

// An empty rules set: no events, no requirements, the doors and bosses in their places. Add events
// with AdventureRules_AddEvent, fill the requirements, then call RecountPositions.
void AdventureRules_Clear(struct AdventureRules *rules);

// The racer an original boss is, and the original boss who waits in a garage: ADV_BOSS_NONE when
// it is anyone else, who has no door, scenes or texts of their own.
int AdventureRules_BossCharacter(int boss);
int AdventureRules_OriginalBoss(const struct AdventureBoss *boss);

// Turns an event into another kind at the same portal, which must not hold one of that
// kind. The kind its level opens with takes the reward the original campaign gives it (a trophy,
// the purple token, the cup's gem); requirements still name the event.
void AdventureRules_ChangeKind(struct AdventureRules *rules, int event, int kind);

// Appends a copy of the event; its index, or -1 when the set is full, a field is out of
// range, the game has no such portal, or the portal already hosts an event of that kind.
int AdventureRules_AddEvent(struct AdventureRules *rules, const struct AdventureEvent *event);
// The color group of a token reward kind, or -1 for any other kind, and the kind of a color group.
int AdventureRules_TokenColor(int rewardKind);
int AdventureRules_TokenKind(int color);
int AdventureRules_GemColor(int rewardKind);
int AdventureRules_GemKind(int color);

void AdventureRules_RecountPositions(struct AdventureRules *rules);

// Reward conditions of all events, including relic grades that grant nothing.
int AdventureRules_PositionTotal(const struct AdventureRules *rules);

// Takes an event out for good, with every clause that asked for it. Later events move down
// one index, so this edits rules before any progress is kept under them.
void AdventureRules_RemoveEvent(struct AdventureRules *rules, int event);

// The hub a hub level is, or -1 for any other level.
int AdventureRules_HubOfLevel(int level);

// Returns the door index for a door standing in a hub, or -1.
int AdventureRules_FindDoor(const struct AdventureRules *rules, int hub, int id);

// Returns the event index for a physical portal and kind, or -1.
int AdventureRules_FindEvent(const struct AdventureRules *rules, int kind, int hub, int portal);

// The clause a pad advertises for a requirement: the last one that is not a won event,
// so clauses run from prerequisites to the unlock itself. False when there is none.
bool AdventureRules_UnlockClause(const struct AdventureRequirement *requirement, struct AdventureClause *unlock);

// Whether the game has a portal where an event of this kind can stand. Garages aside, any portal
// hosts any event: what it plays decides what suits it.
bool AdventureRules_PortalExists(int kind, int hub, int portal);

// The gem cup a portal's level stands for, or -1, and the level of a cup.
int AdventureRules_CupOfLevel(int level);
int AdventureRules_CupLevel(int cup);

// Whether a portal stands in the room behind the cups' door, whatever it plays.
bool AdventureRules_InCupRoom(int hub, int portal);

// Where the game's own pads stand: the hub and portal of the pad numbered by index, or a hub
// of -1 for a level that is no pad. A pad keeps its place when it is made to play another track.
struct AdventureRetailPad
{
	int8_t hub;
	int8_t portal;
};
void AdventureRules_InitPads(struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT], const struct AdventureRetailSource *source);

// A standalone challenge uses the first activation. Otherwise it follows the opening race.
int AdventureRules_Predecessor(const struct AdventurePortal *portal, int kind);
const struct AdventureRequirement *AdventureRules_Access(const struct AdventureRules *rules, int event);
struct AdventureRequirement *AdventureRules_EditAccess(struct AdventureRules *rules, int event);
bool AdventureRules_Hosts(int kind, int level);

// Adds an event the portal's level hosts and the portal does not hold yet, with the reward of the
// original campaign; `color` is the one of the level's CTR token.
void AdventureRules_OfferEvent(struct AdventureRules *rules, int kind, int hub, int portal, int color);

// Garages that ask for the trophies of their own hub ask for that many from any hub instead, on
// top of all those of the hubs before: 4, 8, 12 and 16 in the original campaign.
void AdventureRules_CountBossTrophiesAnywhere(struct AdventureRules *rules);

// The event that opens a portal with this destination.
int AdventureRules_OpeningKind(int level);

// Makes a portal other than a garage play a level. It then offers every event the level hosts and
// no other: the ones it already had keep their rewards, but a cup always brings its own gem.
void AdventureRules_SetDestination(struct AdventureRules *rules, int hub, int portal, int level, int color);

bool AdventureRules_AddClause(struct AdventureRequirement *requirement, int counter, int arg, int amount);

// How much a requirement asks for of one thing, 0 for nothing. Setting it to 0 drops the clause;
// false when a new one does not fit, and nothing changes.
int AdventureRules_Amount(const struct AdventureRequirement *requirement, int counter, int arg);
bool AdventureRules_SetAmount(struct AdventureRequirement *requirement, int counter, int arg, int amount);

#endif
