#ifndef CTR_NATIVE_CHAOS_RUNTIME_H
#define CTR_NATIVE_CHAOS_RUNTIME_H

#include <chaos/chaos_effect.h>
#include <custom-characters/character_types.h>
#include <race_field.h>

enum ChaosRuntimeConstants
{
	CHAOS_MAX_ACTIVATIONS = 4,
	CHAOS_MAX_INSTANT_NOTICES = 4,
	CHAOS_MILLISECONDS_PER_SECOND = 1000,
	CHAOS_ACTIVATION_NOTICE_MS = 3000,
	CHAOS_ACTIVATION_DOCK_MS = 320,
	CHAOS_WOBBLE_PERIOD_MS = 2000,
	CHAOS_WUMPA_DRAIN_PERIOD_MS = 2000,
	CHAOS_INJECTION_RESERVES = 10 * 960,
	CHAOS_MAX_DEFERRED_IMPACTS = 1024,
};

enum ChaosImpactKind
{
	CHAOS_IMPACT_MINE_DRIVER,
	CHAOS_IMPACT_MOVING_DRIVER,
	CHAOS_IMPACT_BURST_THREAD,
	CHAOS_IMPACT_BURST_LEVEL,
	CHAOS_IMPACT_HAZARD_THREAD,
	CHAOS_IMPACT_HAZARD_LEVEL,
	CHAOS_IMPACT_DRIVER_DAMAGE,
};

struct ChaosDeferredImpact
{
	enum ChaosImpactKind kind;
	struct Thread *source;
	struct Thread *target;
	struct BSP *bsp;
	SVec3 pos;
	s16 damage;
	s16 reason;
	s16 attackerSlot;
};

struct ChaosActivation
{
	ChaosEffectId effect;
	s32 remainingMS;
	s32 noticeRemainingMS;
	s32 elapsedMS;
};

// Throttle is not shuffled: Cross and the analog throttle keep their retail meaning.
enum ChaosControlAction
{
	CHAOS_CONTROL_BRAKE,
	CHAOS_CONTROL_ITEM,
	CHAOS_CONTROL_HOP_LEFT,
	CHAOS_CONTROL_HOP_RIGHT,
	CHAOS_CONTROL_COUNT,
};

struct ChaosControlShuffle
{
	u8 destination[CHAOS_CONTROL_COUNT];
	u32 analogHeld;
	u32 analogPrev;
};

struct ChaosRestart
{
	s32 timer;
	s32 lightsPrevious;
	bool pending;
	bool active;
	bool floating;
	bool cameraBlendPending;
	struct MaskHeadWeapon *mask;
};

enum { CHAOS_IDENTITY_TARGET_COUNT = 16 };

// A character Identity Crisis can turn a driver into.
struct ChaosIdentityTarget
{
	s16 baseID;
	// A custom character's stable identity; empty for a retail character.
	char identity[sizeof(((struct CustomCharacterSelection *)0)->identity)];
};

// Drawn once per race load, before the transformation models are preloaded, so
// preparation and transformations use the same characters.
struct ChaosIdentityTargets
{
	struct ChaosIdentityTarget targets[CHAOS_IDENTITY_TARGET_COUNT];
	int count;
};

struct ChaosIdentity
{
	struct Model *originalModel;
	struct CustomCharacterSelection originalSelection;
	s16 originalCharacter;
	bool changed;
	// Index into sdata->chaosIdentityTargets.
	s16 pendingTarget;
	s32 transformRemainingMS;
};

struct ChaosPlayerRuntime
{
	struct ChaosActivation active[CHAOS_MAX_ACTIVATIONS];
	int numActive;
	struct ChaosActivation instantNotices[CHAOS_MAX_INSTANT_NOTICES];
	int numInstantNotices;
	s32 intervalRemainingMS;
	// Human effects cool down independently in each pool.
	s32 effectCooldownMS[CHAOS_EFFECT_COUNT];
};

enum ChaosAudioOwner
{
	CHAOS_AUDIO_WORLD,
	CHAOS_AUDIO_UI,
	// Human-owned effects without a known controller remain shared-only.
	CHAOS_AUDIO_HUMAN,
	CHAOS_AUDIO_PLAYER_1,
	CHAOS_AUDIO_PLAYER_2,
	CHAOS_AUDIO_PLAYER_3,
	CHAOS_AUDIO_PLAYER_4,
};

// Race-only state, captured in SDATA. Shared Chaos uses only players[0].
struct ChaosRuntime
{
	struct ChaosPlayerRuntime players[CHAOS_MAX_HUMAN_PLAYERS];
	s32 botCooldownMS;
	// Bot and world effects reach every pool, so their cooldowns are shared.
	s32 globalEffectCooldownMS[CHAOS_EFFECT_COUNT];
	bool raceInitialized;
	bool touchingTurboPad[CHAOS_MAX_HUMAN_PLAYERS];
	// Outlasts Ghosting while the kart is still inside something.
	bool ghost[CHAOS_MAX_HUMAN_PLAYERS];
	s16 touchRadius;
	s16 driftChargeMS[CHAOS_MAX_HUMAN_PLAYERS];
	// Time a usable item has been held under Butterfingers.
	s16 heldItemMS[CHAOS_MAX_HUMAN_PLAYERS];
	// Reserves held back while the driver brakes under Too Boosted To Fail.
	s16 reservesSetAside[CHAOS_MAX_HUMAN_PLAYERS];
	// Continuous time on slowing terrain under Anxious Mask.
	s32 slowTerrainContactMS[CHAOS_MAX_HUMAN_PLAYERS];
	struct ChaosControlShuffle controls[CHAOS_MAX_HUMAN_PLAYERS];
	u8 engineClass[RACE_FIELD_CONFIG_MAX_RACERS];
	bool engineClassChanged[RACE_FIELD_CONFIG_MAX_RACERS];
	struct ChaosRestart restart[CHAOS_MAX_HUMAN_PLAYERS];
	struct ChaosIdentity identity[RACE_FIELD_CONFIG_MAX_RACERS];
	// Partner slot plus one; zero means this controller owns its original kart.
	bool cameraBlendPending[CHAOS_MAX_HUMAN_PLAYERS];
	u8 teleportForwardCrossings[RACE_FIELD_CONFIG_MAX_RACERS];
	enum ChaosAudioOwner audioOwner;
	enum ChaosAudioOwner xaOwner;
	int numDeferredImpacts;
	struct ChaosDeferredImpact deferredImpacts[CHAOS_MAX_DEFERRED_IMPACTS];
};

#endif
