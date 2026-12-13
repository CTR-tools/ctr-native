#ifndef ADVENTURE_RETAIL_FIXTURE_H
#define ADVENTURE_RETAIL_FIXTURE_H

// Retail tables as the game holds them: advHubTrackIDs, advCupTrackIDs, ctrTokenGroupID and
// numTrophiesToOpen per level, and keysNeededByHub.

#include <common.h>
#include <ovr_232.h>
#include <game/adventure-rules/AdventureProgress.h>
#include <game/adventure-rules/AdventureRules.h>

#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_registry.c>

// The installed custom tracks: none unless a test adds some.
static struct NativeTrackRegistry *s_fixtureTracks;
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return s_fixtureTracks; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{
	return track != NULL && (track->detectedModes & mode) != 0;
}

struct RetailFixture
{
	int16_t hubTracks[ADV_REWARD_RACE_TRACK_COUNT];
	int16_t colors[ADV_RULES_RETAIL_LEVEL_COUNT];
	int16_t trophiesToOpen[ADV_RULES_RETAIL_LEVEL_COUNT];
	int16_t keysNeeded[LOAD_ADV_HUB_COUNT];
	struct AdventureRetailSource source;
};

static void RetailFixture_Init(struct RetailFixture *f)
{
	static const int16_t hubTracks[ADV_REWARD_RACE_TRACK_COUNT] = {
	    CRASH_COVE, ROO_TUBES, MYSTERY_CAVES, SEWER_SPEEDWAY, TIGER_TEMPLE, COCO_PARK, DINGO_CANYON, PAPU_PYRAMID,
	    BLIZZARD_BLUFF, DRAGON_MINES, POLAR_PASS, TINY_ARENA, CORTEX_CASTLE, HOT_AIR_SKYWAY, N_GIN_LABS, OXIDE_STATION};
	static const struct {int level, color, open;} levels[] = {
	    {DINGO_CANYON, 3, 7}, {DRAGON_MINES, 2, 9}, {BLIZZARD_BLUFF, 0, 8}, {CRASH_COVE, 0, 0}, {TIGER_TEMPLE, 2, 4},
	    {PAPU_PYRAMID, 0, 6}, {ROO_TUBES, 1, 0}, {HOT_AIR_SKYWAY, 3, 14}, {SEWER_SPEEDWAY, 2, 3}, {MYSTERY_CAVES, 0, 1},
	    {CORTEX_CASTLE, 1, 12}, {N_GIN_LABS, 2, 12}, {POLAR_PASS, 1, 10}, {OXIDE_STATION, 3, 15}, {COCO_PARK, 1, 4},
	    {TINY_ARENA, 3, 11}, {SLIDE_COLISEUM, 0, 10}, {TURBO_TRACK, 0, 15}, {NITRO_COURT, 4, 4}, {RAMPAGE_RUINS, 4, 2},
	    {SKULL_ROCK, 4, 1}, {ROCKY_ROAD, 4, 3}};
	static const int cupTracks[ADV_REWARD_GEM_COUNT * ADV_RULES_CUP_RACE_COUNT] = {
	    CRASH_COVE, MYSTERY_CAVES, BLIZZARD_BLUFF, PAPU_PYRAMID, ROO_TUBES, COCO_PARK, POLAR_PASS, CORTEX_CASTLE,
	    TIGER_TEMPLE, SEWER_SPEEDWAY, DRAGON_MINES, N_GIN_LABS, DINGO_CANYON, TINY_ARENA, HOT_AIR_SKYWAY, OXIDE_STATION,
	    ROO_TUBES, PAPU_PYRAMID, DRAGON_MINES, HOT_AIR_SKYWAY};
	static const int16_t keysNeeded[LOAD_ADV_HUB_COUNT] = {2, 1, 2, 3, 4};

	for (int i = 0; i < ADV_REWARD_RACE_TRACK_COUNT; i++)
	{
		f->hubTracks[i] = hubTracks[i];
	}
	for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
	{
		f->keysNeeded[i] = keysNeeded[i];
	}
	for (int i = 0; i < ADV_RULES_RETAIL_LEVEL_COUNT; i++)
	{
		f->colors[i] = 0;
		f->trophiesToOpen[i] = 0;
	}
	for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++)
	{
		f->colors[levels[i].level] = (int16_t)levels[i].color;
		f->trophiesToOpen[levels[i].level] = (int16_t)levels[i].open;
	}
	f->source = (struct AdventureRetailSource){
	    .hubTrackIDs = f->hubTracks,
	    .tokenColorByLevel = f->colors,
	    .trophiesToOpenByLevel = f->trophiesToOpen,
	    .keysNeededByHubID = f->keysNeeded,
	    .arenaLevels = {[ADV_HUB_N_SANITY_BEACH] = SKULL_ROCK,
	                    [ADV_HUB_THE_LOST_RUINS] = RAMPAGE_RUINS,
	                    [ADV_HUB_GLACIER_PARK] = ROCKY_ROAD,
	                    [ADV_HUB_CITADEL_CITY] = NITRO_COURT},
	    .bossLevels = {AH_BOSS_RACE_LEVELS},
	    .relicOnlyLevels = {SLIDE_COLISEUM, TURBO_TRACK},
	    .cupTrackIDs = cupTracks,
	};
}

// The event of a kind at the pad the game numbers so, found as the session finds it.
static inline int RetailFixture_FindEventByPad(const struct RetailFixture *f, const struct AdventureRules *rules, int kind, int pad)
{
	struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT];
	AdventureRules_InitPads(pads, &f->source);
	return pad >= 0 && pad < ADV_RULES_PAD_COUNT && pads[pad].hub >= 0 ? AdventureRules_FindEvent(rules, kind, pads[pad].hub, pads[pad].portal) : -1;
}

static inline struct AdventurePortal *RetailFixture_Portal(const struct RetailFixture *f, struct AdventureRules *rules, int pad)
{
	struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT];
	AdventureRules_InitPads(pads, &f->source);
	return &rules->portals[pads[pad].hub][pads[pad].portal];
}

static inline int RetailFixture_PadUnlockEvent(const struct RetailFixture *f, const struct AdventureProgress *progress, const struct AdventureRules *rules, int pad)
{
	struct AdventureRetailPad pads[ADV_RULES_PAD_COUNT];
	AdventureRules_InitPads(pads, &f->source);
	return AdventureProgress_PortalUnlockEvent(progress, &rules->portals[pads[pad].hub][pads[pad].portal]);
}

#endif
