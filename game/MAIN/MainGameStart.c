#include <common.h>

// NOTE(aalhendi): Sibling MAIN units address g_gameTrackerPtr via $gp in retail.
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".sdata");

void MainGameStart_Initialize(struct GameTracker *gGT, b32 boolStopAudio)
{
	// The global tracker selects startup behavior; the argument receives the updates.
	if ((GAME_TRACKER->gameMode1 & (GAME_CUTSCENE | MAIN_MENU)) != 0)
	{
		gGT->trafficLightsTimer = 0;
		gGT->gameMode1 &= ~START_OF_RACE;
	}
	else
	{
		gGT->trafficLightsTimer = 0xf00;
		gGT->gameMode1 |= START_OF_RACE;
	}

	gGT->gameMode1 &= ~END_OF_RACE;

	// Zero requests stopping music and effects; normal initialization passes one.
	if (boolStopAudio == 0)
	{
		Music_Stop();
		howl_StopAudio(0, 0, 1);
	}

	VehBirth_TeleportAll(gGT, VEH_BIRTH_SPAWN_INIT_RACE_STATE);
}
