#include <common.h>
#include <extended_lap_times.h>
#include <platform/custom-tracks/native_track_library.h>
#include <game/custom-characters/character_records.h>

enum
{
	// driverRank is zero based, so the podium places an Adventure round is won on
	// are the first two.
	MAIN_GAME_END_FIRST_PLACE_RANK = 0,
	MAIN_GAME_END_SECOND_PLACE_RANK = 1,
	MAIN_GAME_END_PODIUM_PLACES = 2,
};

void MainGameEnd_SoloRaceGetReward(int subtractTimeCrateBonus)
{
	struct GameTracker *gGT = sdata->gGT;
	// A co-op relic race has one result for the pair, so the recorded best time and
	// the all-crates bonus are read off the racer the round is graded on.
	struct Driver *driver = MainGameEnd_GradeDriver(gGT);
	struct Driver *player = gGT->threadBuckets[PLAYER].thread->object;

	gGT->newHighScoreIndex = -1;
	gGT->gameModeEnd &= 0x7bffffff;

	int timeBonus = 0;

	if (MainGameEnd_GotAllTimeCrates(gGT) && (subtractTimeCrateBonus != 0))
	{
		timeBonus = 0x2580;
	}

	int raceTime = driver->timeElapsedInRace - timeBonus;

	for (s16 i = 0; i < 5; i++)
	{
		if (raceTime < (s32)sdata->ptrActiveHighScoreEntry[i + 1].time)
		{
			gGT->newHighScoreIndex = i;
			gGT->gameModeEnd |= 0x88000000;
			break;
		}
	}

	gGT->bestLapTime = sdata->ptrActiveHighScoreEntry[0].time;

	if (gGT->numLaps > EXTENDED_LAP_HISTORY_CAPACITY)
	{
		int *best = ExtendedLapTimes_PlayerSlots(driver->driverID);
		if (best != NULL && driver->lapIndex > 0 && best[0] < gGT->bestLapTime)
		{
			gGT->bestLapTime = best[0];
			gGT->lapIndexNewBest = best[1];
			gGT->gameModeEnd |= 0x8c000000;
		}
	}
	else
	{
		for (s16 i = 0; i < gGT->numLaps; i++)
		{
			if (gGT->lapTime[i] < gGT->bestLapTime)
			{
				gGT->bestLapTime = gGT->lapTime[i];
				gGT->lapIndexNewBest = i;
				gGT->gameModeEnd |= 0x8c000000;
			}
		}
	}

	if ((gGT->gameMode1 & TIME_TRIAL) == 0)
	{
		return;
	}

	/* Retail time-trial targets and unlock flags have no entry for custom IDs. */
	if (NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL)
	{
		return;
	}

	if ((gGT->gameModeEnd & 4) != 0)
	{
		return;
	}

	gGT->gameModeEnd |= 4;

	struct HighScoreTrack *track = &sdata->gameSave.progress.highScoreTracks[gGT->levelID];
	int playerTime = player->timeElapsedInRace;

	if (((track->timeTrialFlags >> data.bitIndex_timeTrialFlags_saveData.nTropyOpen) & 1) == 0)
	{
		if ((track->timeTrialFlags & 1) == 0)
		{
			if (data.metaDataLEV[gGT->levelID].timeTrial <= playerTime)
			{
				goto CheckOxideAllTracks;
			}

			track->timeTrialFlags |= 1;
			gGT->gameModeEnd |= 0x08008000;
		}
		else
		{
			if (gGT->timeToBeatInTimeTrial_ForCurrentEvent <= playerTime)
			{
				goto CheckOxideAllTracks;
			}

			track->timeTrialFlags |= 1 << (data.bitIndex_timeTrialFlags_saveData.nTropyOpen & 0x1f);
			gGT->gameModeEnd |= data.bitIndex_timeTrialFlags_flashingText.nOxideOpen;
		}
	}
	else
	{
		if (gGT->timeToBeatInTimeTrial_ForCurrentEvent <= playerTime)
		{
			goto CheckOxideAllTracks;
		}

		track->timeTrialFlags |= 1 << (data.bitIndex_timeTrialFlags_saveData.nOxideOpen & 0x1f);
		gGT->gameModeEnd |= data.bitIndex_timeTrialFlags_flashingText.nTropyOpen;
	}

CheckOxideAllTracks:
	if (GAMEPROG_CheckGhostsBeaten(2))
	{
		UNLOCK_ADV_BIT(sdata->gameSave.progress.unlocks, GAME_UNLOCK_BIT_SCRAPBOOK);
	}
}

void MainGameEnd_SoloRaceSaveHighScore(void)
{
	struct GameTracker *gGT = sdata->gGT;
	// The entry has to hold the same clock and racer the results screen reported,
	// which for a co-op pair is the racer the round was graded on.
	struct Driver *player = MainGameEnd_GradeDriver(gGT);

	MainGameEnd_SoloRaceGetReward(0);

	u32 gameModeEnd = gGT->gameModeEnd;

	if ((gameModeEnd & HIGH_SCORE_SAVED) != 0)
	{
		return;
	}

	gGT->gameModeEnd = gameModeEnd | HIGH_SCORE_SAVED;

	struct HighScoreEntry *entry = sdata->ptrActiveHighScoreEntry;
	uint64_t *identities = GAMEPROG_HighScoreIdentity(entry);
	const uint64_t identity = CustomCharacter_DriverRecordIdentity((u8)player->driverID);

	if ((gameModeEnd & NEW_BEST_LAP) != 0)
	{
		entry[0].time = gGT->bestLapTime;
		entry[0].name[0] = 0;
		entry[0].characterID = data.characterIDs[(u8)player->driverID];
		memmove(entry[0].name, gGT->prevNameEntered, 0x11);
		if (identities != NULL) { identities[0] = identity; }
	}

	int highScoreIndex = (s8)gGT->newHighScoreIndex;

	if (highScoreIndex < 0)
	{
		if ((gGT->gameMode1 & TIME_TRIAL) != 0 && (gameModeEnd & NEW_BEST_LAP) != 0)
		{
			GAMEPROG_CustomSaveHighScore(gGT->levelID);
		}
		return;
	}

	entry = &sdata->ptrActiveHighScoreEntry[highScoreIndex + 1];

	if (highScoreIndex < 4)
	{
		memmove(&entry[1], entry, (4 - highScoreIndex) * sizeof(struct HighScoreEntry));
		if (identities != NULL)
		{
			memmove(&identities[highScoreIndex + 2], &identities[highScoreIndex + 1], (4 - highScoreIndex) * sizeof(*identities));
		}
	}

	entry->time = player->timeElapsedInRace;
	entry->name[0] = 0;
	entry->characterID = data.characterIDs[(u8)player->driverID];
	memmove(entry->name, gGT->prevNameEntered, 0x11);
	if (identities != NULL) { identities[highScoreIndex + 1] = identity; }
	if ((gGT->gameMode1 & TIME_TRIAL) != 0)
	{
		GAMEPROG_CustomSaveHighScore(gGT->levelID);
	}
}


static void MainGameEnd_AddBattleWinner(struct GameTracker *gGT, struct Driver *driver)
{
	u32 winnerIndex = gGT->numWinners;
	u8 driverID = driver->driverID;
	gGT->winnerIndex[winnerIndex] = driverID;

	struct PushBuffer *pb = &gGT->pushBuffer[driverID];
	pb->fadeFromBlack_currentValue = 0x1fff;
	pb->fadeFromBlack_desiredResult = 0x1000;
	pb->fade_step = 0xff78;

	BOTS_Driver_Convert(driver);
	gGT->numWinners++;
}

static void MainGameEnd_SetBattleConfetti(struct GameTracker *gGT)
{
	gGT->confetti.numParticles_max = 0xfa;
	gGT->confetti.vanishRate = 0xfa;
}

static void MainGameEnd_UpdateAdventureLosses(struct GameTracker *gGT)
{
	if ((gGT->gameMode1 & (ADVENTURE_CUP | RELIC_RACE | ADVENTURE_MODE)) != ADVENTURE_MODE)
	{
		return;
	}

	// The loss counter follows the same win rule as the round itself, so a co-op
	// pair that takes first and second together clears it just like a solo win.
	if (MainGameEnd_AdventureRaceWon(gGT))
	{
		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			sdata->advProgress.timesLostBossRace[gGT->bossID] = 0;
		}
		else
		{
			sdata->advProgress.timesLostRacePerLev[gGT->levelID] = 0;
		}

		return;
	}

	char *lossCounter;

	if (IS_BOSS_RACE(gGT->gameMode1))
	{
		lossCounter = &sdata->advProgress.timesLostBossRace[gGT->bossID];
	}
	else
	{
		lossCounter = &sdata->advProgress.timesLostRacePerLev[gGT->levelID];
	}

	if (*lossCounter < 10)
	{
		(*lossCounter)++;
	}
}

static void MainGameEnd_RecordNonBattleStandings(struct GameTracker *gGT)
{
	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];

		int rank = driver->driverRank;

		if (rank < 3)
		{
			gGT->standingsPoints[i * 3 + rank]++;
		}
	}
}

static int MainGameEnd_BattleTeamActive(struct GameTracker *gGT, int team)
{
	if ((gGT->gameMode1 & BATTLE_MODE) == 0)
	{
		return 1;
	}

	return (gGT->battleSetup.teamFlags & (1u << team)) != 0;
}

static void MainGameEnd_RankBattlePointLimit(struct GameTracker *gGT)
{
	u8 usedTeams = 0;

	for (int rank = 0; rank < 4; rank++)
	{
		int bestScore = -400;
		s16 tiedTeams[4] = {-1, -1, -1, -1};
		int numTies = 0;

		for (int team = 3; team >= 0; team--)
		{
			if ((usedTeams & (1u << team)) != 0)
			{
				continue;
			}

			int score = gGT->battleSetup.pointsPerTeam[team];

			if (score < bestScore)
			{
				continue;
			}

			if (score > bestScore)
			{
				bestScore = score;
				numTies = 0;
			}

			tiedTeams[numTies++] = team;
		}

		if (numTies == 0)
		{
			break;
		}

		for (int i = 0; i < numTies; i++)
		{
			int team = tiedTeams[i];

			usedTeams |= 1u << team;
			gGT->battleSetup.finishedRankOfEachTeam[team] = rank;

			if (rank < 3)
			{
				gGT->standingsPoints[team * 3 + rank]++;
			}
		}

		rank += numTies - 1;
	}
}

static void MainGameEnd_UpdateBattleWinners_PointLimit(struct GameTracker *gGT)
{
	for (int i = 0; i < 4; i++)
	{
		struct Driver *driver = gGT->drivers[i];

		if ((driver != NULL) && (gGT->battleSetup.finishedRankOfEachTeam[driver->BattleHUD.teamID] == 0))
		{
			MainGameEnd_AddBattleWinner(gGT, driver);
		}

		MainGameEnd_SetBattleConfetti(gGT);
	}
}

static void MainGameEnd_UpdateBattlePointLimit(struct GameTracker *gGT)
{
	MainGameEnd_RankBattlePointLimit(gGT);
	MainGameEnd_UpdateBattleWinners_PointLimit(gGT);
}

static int MainGameEnd_BattleLifeSlotNumLives(struct GameTracker *gGT, int slot)
{
	struct Driver *driver = gGT->drivers[slot];

	// NOTE(aalhendi): Retail NULL slots read low mirrored RAM instead of
	// faulting. Native preserves the unused-slot zero-lives effect directly.
	if (driver == NULL)
	{
		return 0;
	}

	return driver->BattleHUD.numLives;
}

static int MainGameEnd_BattleLifeSlotTeam(struct GameTracker *gGT, int slot)
{
	struct Driver *driver = gGT->drivers[slot];

	// NOTE(aalhendi): Preserve the same low-RAM NULL-slot quirk for retail's
	// later team read without changing the mixed teamID/slot algorithm.
	if (driver == NULL)
	{
		return 0;
	}

	return driver->BattleHUD.teamID;
}

static void MainGameEnd_MarkBattleTeamSlotsUsed(struct GameTracker *gGT, int representativeSlot, u8 *usedSlots)
{
	int team = MainGameEnd_BattleLifeSlotTeam(gGT, representativeSlot);

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];

		if (driver->BattleHUD.teamID == team)
		{
			*usedSlots |= 1u << i;
		}
	}
}

static void MainGameEnd_UpdateBattleLifeLimit(struct GameTracker *gGT)
{
	u8 usedSlots = 0;

	for (int rank = 0; rank < 4; rank++)
	{
		int bestLives = -400;
		s16 tiedSlots[4] = {-1, -1, -1, -1};
		int numTies = 0;

		for (int slot = 3; slot >= 0; slot--)
		{
			int lives = MainGameEnd_BattleLifeSlotNumLives(gGT, slot);

			if (lives == 0)
			{
				continue;
			}

			if (lives == bestLives)
			{
				if ((usedSlots & (1u << slot)) != 0)
				{
					continue;
				}

				numTies++;
				tiedSlots[numTies] = slot;
				usedSlots |= 1u << slot;
				continue;
			}

			if (lives < bestLives)
			{
				continue;
			}

			if ((usedSlots & (1u << slot)) != 0)
			{
				continue;
			}

			for (int i = 0; i < numTies + 1; i++)
			{
				int oldSlot = tiedSlots[i];

				if (oldSlot != -1)
				{
					usedSlots &= ~(1u << oldSlot);
				}
			}

			bestLives = lives;
			numTies = 0;
			tiedSlots[0] = MainGameEnd_BattleLifeSlotTeam(gGT, slot);
			usedSlots |= 1u << tiedSlots[0];
		}

		if (tiedSlots[0] == -1)
		{
			rank += numTies;
			continue;
		}

		for (int i = 0; i < numTies + 1; i++)
		{
			int representativeSlot = tiedSlots[i];
			struct Driver *driver = gGT->drivers[representativeSlot];
			int team = MainGameEnd_BattleLifeSlotTeam(gGT, representativeSlot);

			gGT->standingsPoints[team * 3 + rank]++;

			if ((rank == 0) && (driver != NULL))
			{
				MainGameEnd_AddBattleWinner(gGT, driver);
			}

			MainGameEnd_SetBattleConfetti(gGT);
			gGT->battleSetup.finishedRankOfEachTeam[representativeSlot] = rank;
			MainGameEnd_MarkBattleTeamSlotsUsed(gGT, representativeSlot, &usedSlots);
		}

		rank += numTies;
	}
}

static void MainGameEnd_UpdateStandingsOrder(struct GameTracker *gGT)
{
	for (int team = 0; team < 4; team++)
	{
		int score = 0;

		for (int rank = 0; rank < 3; rank++)
		{
			score += gGT->standingsPoints[team * 3 + rank] * (3 - rank);
		}

		gGT->battleSetup.standingsScore[team] = (s16)score;
	}

	u8 usedTeams = 0;

	for (int rank = 0; rank < 4; rank++)
	{
		int bestScore = 0;
		int bestTeam = -1;

		for (int team = 3; team >= 0; team--)
		{
			if ((usedTeams & (1u << team)) != 0)
			{
				continue;
			}

			if (!MainGameEnd_BattleTeamActive(gGT, team))
			{
				continue;
			}

			if (gGT->battleSetup.standingsScore[team] < bestScore)
			{
				continue;
			}

			bestScore = gGT->battleSetup.standingsScore[team];
			bestTeam = team;
		}

		gGT->battleSetup.standingsOrder[rank] = bestTeam;

		if (bestTeam >= 0)
		{
			usedTeams |= 1u << bestTeam;
		}
	}
}

static void MainGameEnd_FinalizeDriverClocks(struct GameTracker *gGT)
{
	struct Thread *thread = gGT->threadBuckets[PLAYER].thread;

	while (thread != NULL)
	{
		UI_RaceEnd_GetDriverClock(thread->object);
		thread = thread->siblingThread;
	}
}

static void MainGameEnd_CheckTimeTrialGhost(struct GameTracker *gGT, struct Driver *player)
{
	if ((gGT->gameMode1 & RELIC_RACE) != 0)
	{
		RR_EndEvent_UnlockAward();
		return;
	}

	if (NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL)
	{
		if (sdata->boolGhostTooBigToSave != 0 || !sdata->boolCanSaveGhost || sdata->ptrGhostTapePlaying == NULL ||
		    (sdata->boolReplayHumanGhost && player->timeElapsedInRace >= sdata->ptrGhostTapePlaying->timeElapsedInRace))
		{
			return;
		}
		GhostTape_End();
		if (GAMEPROG_CustomSaveGhost(gGT->levelID, sdata->GhostRecording.ptrGhost))
		{
			gGT->gameModeEnd |= PLAYER_GHOST_BEAT;
		}
		return;
	}

	if ((sdata->boolReplayHumanGhost != 0) &&
	    ((sdata->boolGhostTooBigToSave != 0) || (player->timeElapsedInRace >= sdata->ptrGhostTapePlaying->timeElapsedInRace)))
	{
		return;
	}

	GhostTape_End();
	gGT->gameModeEnd |= PLAYER_GHOST_BEAT;
}

// Adventure co-op shares one result between both racers, so it has no winner and
// loser to rank or comment on, and it does not end on the first racer across the
// line.
b32 MainGameEnd_IsCoopRace(struct GameTracker *gGT)
{
	return (gGT->gameMode1 & ADVENTURE_MODE) != 0 && gGT->numPlyrCurrGame > 1;
}

// The racer whose clock grades the round. A co-op pair has one shared result, so
// the pair is graded on its slower racer and both have to beat the target; a lone
// racer is graded on their own clock, which is retail's drivers[0] read.
struct Driver *MainGameEnd_GradeDriver(struct GameTracker *gGT)
{
	struct Driver *graded = gGT->drivers[0];

	if (!MainGameEnd_IsCoopRace(gGT))
	{
		return graded;
	}

	for (int i = 1; i < gGT->numPlyrCurrGame; i++)
	{
		if (gGT->drivers[i]->timeElapsedInRace > graded->timeElapsedInRace)
		{
			graded = gGT->drivers[i];
		}
	}

	return graded;
}

// A time crate is a consumed object, so a co-op pair shares the pool and only
// picked up the full set by collecting every crate between them. A lone racer
// keeps retail's single count.
int MainGameEnd_TimeCratesCollected(struct GameTracker *gGT)
{
	int collected = 0;

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		collected += gGT->drivers[i]->numTimeCrates;
	}

	return collected;
}

b32 MainGameEnd_GotAllTimeCrates(struct GameTracker *gGT)
{
	return MainGameEnd_TimeCratesCollected(gGT) == gGT->timeCratesInLEV;
}

int MainGameEnd_RelicTier(struct GameTracker *gGT, struct Driver *driver)
{
	enum { RELIC_TIER_COUNT = 3, RELIC_PERFECT_BONUS = 0x2580 };
	int time = driver->timeElapsedInRace;
	if (MainGameEnd_GotAllTimeCrates(gGT))
	{
		time -= RELIC_PERFECT_BONUS;
	}
	int tier = -1;
	for (int i = 0; i < RELIC_TIER_COUNT; i++)
	{
		if (time <= GAMEPROG_RelicTargetTime(gGT->levelID, i))
		{
			tier = i;
		}
	}
	return tier;
}

enum
{
	CTR_LETTER_COUNT = 3
};

// Developer hack support: gives the collector every letter the team still misses.
// Only token races have letters, and the results screen expects their HUD models.
void MainGameEnd_CollectAllCTRLetters(struct GameTracker *gGT, struct Driver *collector)
{
	if ((gGT->gameMode2 & TOKEN_RACE) == 0)
	{
		return;
	}

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];
		if (driver != NULL)
		{
			driver->PickupLetterHUD.numCollected = 0;
		}
	}
	collector->PickupLetterHUD.numCollected = CTR_LETTER_COUNT;
}

b32 MainGameEnd_AllCTRLettersCollected(struct GameTracker *gGT)
{
	int collected = 0;

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];
		if (driver != NULL)
		{
			collected += driver->PickupLetterHUD.numCollected;
		}
	}

	return collected == CTR_LETTER_COUNT;
}

// Whether the human side won the Adventure round. A lone racer has to finish
// first on their own. A co-op pair is a single result, so it is won only when both
// racers are on the podium - first and second, in either order - and one racer up
// front while the other trails is a loss. The crystal challenge keeps the solo
// racer test because it is won on crystals. A relic race is run against a clock
// rather than a field of racers, so there is no placing to lose: the pair shares
// one clock and one crate pool and celebrates together, exactly as a lone racer
// does after their own attempt.
b32 MainGameEnd_AdventureRaceWon(struct GameTracker *gGT)
{
	if ((gGT->gameMode1 & RELIC_RACE) != 0)
	{
		return true;
	}

	if (!MainGameEnd_IsCoopRace(gGT) || (gGT->gameMode1 & CRYSTAL_CHALLENGE) != 0)
	{
		return gGT->drivers[0]->driverRank == MAIN_GAME_END_FIRST_PLACE_RANK;
	}

	int podiumCount = 0;

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];
		int rank;

		if (driver == NULL)
		{
			continue;
		}

		rank = driver->driverRank;

		if ((rank == MAIN_GAME_END_FIRST_PLACE_RANK) || (rank == MAIN_GAME_END_SECOND_PLACE_RANK))
		{
			podiumCount++;
		}
	}

	return podiumCount == MAIN_GAME_END_PODIUM_PLACES;
}

// Whether the trophy podium should celebrate the second-place step as well. Retail
// gives the top step the winner's model and dance and the two lower steps the losing
// ones, but an Adventure co-op pair shares a single result, so a won round puts both
// humans on the top two steps and both celebrate. A cup counts the same way: the
// standings run assigns the final cup positions to driverRank before the podium is
// built, so a won cup also leaves both humans on the top two steps. The Arcade and VS
// cups rank the whole field, so those keep the retail podium.
b32 MainGameEnd_PodiumSharesWin(struct GameTracker *gGT)
{
	if ((gGT->gameMode1 & ADVENTURE_MODE) != ADVENTURE_MODE)
	{
		return false;
	}

	if ((gGT->gameMode2 & CUP_ANY_KIND) != 0)
	{
		return false;
	}

	return MainGameEnd_IsCoopRace(gGT) && MainGameEnd_AdventureRaceWon(gGT);
}

// True once every human racer is across the line. Co-op holds the round open
// until the second racer arrives, so anything that reacts to the race being over
// has to wait for this instead of firing on the first arrival.
b32 MainGameEnd_AllHumansFinished(struct GameTracker *gGT)
{
	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		struct Driver *driver = gGT->drivers[i];

		if ((driver != NULL) && (driver->actionsFlagSet & ACTION_RACE_FINISHED) == 0)
		{
			return false;
		}
	}

	return true;
}

void MainGameEnd_Initialize(void)
{
	struct GameTracker *gGT = sdata->gGT;
	struct Driver *player = gGT->drivers[0];

	if ((gGT->gameMode1 & END_OF_RACE) == 0)
	{
		Chaos_Reset();
		player = gGT->drivers[0];
		for (int i = 0; i < (int)len(gGT->drivers); i++)
		{
			struct Driver *driver = gGT->drivers[i];

			if (driver != NULL)
			{
				sdata->kartSpawnOrderArray[i] = driver->driverRank;
			}
		}

		gGT->newHighScoreIndex = -1;

		if ((gGT->gameMode1 & ROLLING_ITEM) != 0)
		{
			OtherFX_Stop2(0x5d);
			gGT->gameMode1 &= ~ROLLING_ITEM;
		}

		MainGameEnd_UpdateAdventureLosses(gGT);

		gGT->gameMode1 |= END_OF_RACE;
		// The finished race offers no effects to External providers.
		Chaos_PublishEffects();
		gGT->gameModeEnd = gGT->gameMode1 & GAME_MODE_END_RETAINED_MODE_MASK;

		if ((gGT->gameMode1 & BATTLE_MODE) == 0)
		{
			if (gGT->numPlyrCurrGame != 0)
			{
				MainGameEnd_RecordNonBattleStandings(gGT);
			}
		}
		else if ((gGT->gameMode1 & POINT_LIMIT) != 0)
		{
			MainGameEnd_UpdateBattlePointLimit(gGT);
		}
		else if ((gGT->gameMode1 & LIFE_LIMIT) != 0)
		{
			MainGameEnd_UpdateBattleLifeLimit(gGT);
		}

		MainGameEnd_UpdateStandingsOrder(gGT);
		MainGameEnd_FinalizeDriverClocks(gGT);

		// The versus round comments need a race ranking to pick winners and losers.
		// Adventure co-op has instead shared events with a single result, so they end without them: skipping also
		// keeps timerEndOfRaceVS at zero, which would otherwise hold the results menu back for several seconds.
		if (!MainGameEnd_IsCoopRace(gGT))
		{
			UI_VsQuipAssignAll();
		}
		SubmitName_RestoreName(2);

		if ((gGT->gameMode1 & (RELIC_RACE | TIME_TRIAL)) != 0)
		{
			MainGameEnd_SoloRaceGetReward(1);
			MainGameEnd_CheckTimeTrialGhost(gGT, player);
		}
	}

	Podium_InitModels(gGT);
}
