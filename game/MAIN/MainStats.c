#include <common.h>
#include <game/adventure-rules/AdventureSession.h>

void MainStats_ClearBattleVS(void)
{
	int i;
	struct GameTracker *gGT = sdata->gGT;

	// 4 players, 3 ranks (1st, 2nd, 3rd)
	for (i = 0; i < 12; i++)
	{
		gGT->standingsPoints[i] = 0;
	}

	return;
}

void MainStats_RestartRaceCountLoss(void)
{

	int gameMode1;
	struct GameTracker *gGT;

	gGT = sdata->gGT;
	gameMode1 = gGT->gameMode1;

	// Turn off HUD
	sdata->gGT->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK;

	// Reset team points
	for (int i = 0; i < 4; i++)
	{
		// if team is inactive, give -500, so if somebody
		// ends a battle with -1 points, they're not ranked
		// 4th place in a 2P battle, cause of other inactive
		// teams with zero points
		if ((gGT->battleSetup.teamFlags & (1 << i)) == 0)
		{
			gGT->battleSetup.pointsPerTeam[i] = -500;
		}
		else
		{
			gGT->battleSetup.pointsPerTeam[i] = 0;
		}
	}

	sdata->TurboDisplayPos_Only1P = 0;
	sdata->numPlayersFinishedRace = 0;

	gGT->numWinners = 0;
	gGT->numCrystalsInLEV = 0;
	gGT->timeCratesInLEV = 0;
	gGT->gameModeEnd = 0;
	gGT->frozenTimeRemaining = 0;
	gGT->numMissiles = 0;
	gGT->numPlayersWith3Missiles = 0;

	// only count if inside Adv Mode, but not Cup/Relic
	if ((gameMode1 & (ADVENTURE_MODE | RELIC_RACE | ADVENTURE_CUP)) != ADVENTURE_MODE)
	{
		return;
	}

	// only count loss if you rage-quit on lap 3
	if (gGT->drivers[0]->lapIndex != 2)
	{
		return;
	}

	if (IS_BOSS_RACE(gameMode1))
	{
		if (sdata->advProgress.timesLostBossRace[gGT->bossID] < 10)
		{
			sdata->advProgress.timesLostBossRace[gGT->bossID]++;
			return;
		}
		// Retail goes on to count it for the track. A custom garage's track can have no counter.
		if (AdventureSession_IsCustom())
		{
			return;
		}
	}

	AdventureSession_RecordRace(gGT->levelID, false);
}
