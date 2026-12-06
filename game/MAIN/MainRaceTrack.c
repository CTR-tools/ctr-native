#include <common.h>

// NOTE(aalhendi): Sibling MAIN units address tracker and loading slots via $gp in retail.
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".sdata");
extern LoadStage g_loadingStage CTR_PSX_MATCH_SECTION(".sdata");
extern u32 g_loadingLevIdToLoad CTR_PSX_MATCH_SECTION(".sdata");

void MainRaceTrack_StartLoad(s16 levelID)
{
	// clear backup,
	// keep music,
	// destroy "most" fx, let menu fx play to end
	howl_StopAudio(1, 0, 0);

	ElimBG_Deactivate(GAME_TRACKER);

	LOAD_LevelFile(levelID);
	return;
}

void MainRaceTrack_RequestLoad(s16 levelID)
{
	struct GameTracker *gt = GAME_TRACKER;

	// Turn off HUD
	gt->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK;

	if (RaceFlag_IsFullyOffScreen() == 1)
	{
		RaceFlag_BeginTransition(1);
	}
	RaceFlag_ResetTextAnim();

	g_loadingStage = LOAD_REQUESTED;
	g_loadingLevIdToLoad = levelID;
	return;
}
