#include <common.h>

extern b16 boolSaveCupProgress CTR_PSX_MATCH_SECTION(".bss");

struct Model **PLYROBJECTLIST CTR_PSX_MATCH_SECTION(".sbss.PLYROBJECTLIST");
// NOTE(aalhendi): MainFrame shared the retail MAIN TU, so sibling scalars use $gp.
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".sdata");
extern struct GamepadSystem *g_gamepadsPtr CTR_PSX_MATCH_SECTION(".sdata");
extern char **lngStrings CTR_PSX_MATCH_SECTION(".sbss");

#ifndef MAIN_FRAME_BOTS_UPDATE
#define MAIN_FRAME_BOTS_UPDATE(tracker)     BOTS_UpdateGlobals()
#define MAIN_FRAME_PARTICLE_UPDATE(tracker) Particle_UpdateAllParticles()
#endif

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
#include <platform/native_replay_scheduler.h>
#endif

void MainFrame_GameLogic(struct GameTracker *frameTracker, struct GamepadSystem *gGamepads)
{
	register struct GameTracker *gGT CTR_PSX_REGISTER("$21") = frameTracker;
	u16 wasPausedAtFrameStart;
	s16 submitMenuStatus;
	u32 timerOrEndMode;
	u32 frameMode;
	struct GameTracker *modeTracker;
	u32 modeMask;
	u32 initialMode;
	int loopIndex;
	DriverFunc driverStageFunc;
	u32 isRacingOrBattleOpen;
	u32 connectedPads;
	struct Driver *leastAttackingDriver;
	struct Driver *secondLeastAttackingDriver;
	int driverStageIndex;
	struct Thread *bucketThread;
	u8 *threadBucketBase;
	int threadBucketOffset;
	int stageBucketOffset;

	// NOTE(aalhendi): Observe the mode load before setting the saved pause flag;
	// otherwise GCC hoists that setup ahead of the load.
	initialMode = gGT->gameMode1;
	CTR_PSX_OBSERVE_VALUE(initialMode);
	wasPausedAtFrameStart = true;
	if ((initialMode & PAUSE_ALL) == 0)
	{
		{
			struct Driver *clockDriver;
			struct PushBuffer *pushBuffer;
			struct Thread *clockThread;
			struct GameTracker *clockTracker;
			register u32 clockValue CTR_PSX_REGISTER("$2");
			s32 blurValue;
			struct PushBuffer *blurBuffer;
			clockTracker = GAME_TRACKER;
			wasPausedAtFrameStart = false;
			pushBuffer = clockTracker->pushBuffer;
			for (clockThread = clockTracker->threadBuckets[0].thread; clockThread != 0; clockThread = clockThread->siblingThread)
			{
				clockDriver = (struct Driver *)clockThread->object;
				if (clockDriver->clockSend)
					clockDriver->clockSend--;
				clockValue = clockDriver->clockFlash;
				if (clockValue != 0)
				{
					blurValue = clockValue;
					CTR_PSX_KEEP_VALUE_RELAXED(blurValue);
					DISPLAY_Blur_Main(pushBuffer, -blurValue);
					clockDriver->clockFlash--;
					goto clockNext;
				}
				else if (clockDriver->clockReceive != 0)
				{
					if ((clockDriver->actionsFlagSet & ACTION_RACE_FINISHED) != 0)
						clockDriver->clockReceive = 0;
					blurValue = clockDriver->clockReceive;
					blurBuffer = pushBuffer;
					goto drawClock;
				}
				else
				{
					clockValue = clockDriver->clockSend;
					blurValue = clockValue;
					if (clockValue != 0)
					{
						blurBuffer = pushBuffer;
						goto drawClock;
					}
					clockValue = GAME_TRACKER->clockEffectEnabled & 1;
					blurBuffer = pushBuffer;
					if (clockValue == 0)
						goto clockNext;
					blurValue = 10000;
				}
				goto drawClock;
			drawClock:
				DISPLAY_Blur_Main(blurBuffer, blurValue);
			clockNext:
				pushBuffer++;
			}
		}

		gGT->timer = gGT->timer + 1;
		gGT->framesInThisLEV = gGT->framesInThisLEV + 1;
		GAME_TRACKER->unk1cc4[4] = 0;

		{
			int elapsedMs;
			elapsedMs = Timer_GetTime_Elapsed(gGT->clockFrameStart, &gGT->clockFrameStart);
			elapsedMs = (elapsedMs << 5) / 100;

			gGT->elapsedTimeMS = elapsedMs;
			if (elapsedMs < 0)
			{
				gGT->elapsedTimeMS = 0x20;
			}
			if (0x40 < gGT->elapsedTimeMS)
			{
				gGT->elapsedTimeMS = 0x40;
			}
			if ((GAME_TRACKER->gameMode1_prevFrame & PAUSE_ALL) != 0)
			{
				gGT->elapsedTimeMS = 0x20;
			}
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
			// NOTE(aalhendi): Replay playback must not let host RCNT timing decide
			// cutscene/gameplay advancement. Use the recorded PS1-shaped frame delta
			// before msInThisLEV and elapsedEventTime consume it.
			NativeReplayScheduler_ConsumeFrameElapsedTimeMS(&gGT->elapsedTimeMS);
#endif
			gGT->msInThisLEV += gGT->elapsedTimeMS;
			if (gGT->trafficLightsTimer > 0)
			{
				gGT->elapsedEventTime = 0;
			}
			else
			{
				if ((GAME_TRACKER->gameMode1 & DEBUG_MENU) == 0)
				{
					if (gGT->frozenTimeRemaining > 0)
					{
						int frozenDifference = gGT->frozenTimeRemaining - gGT->elapsedTimeMS;
						gGT->frozenTimeRemaining = frozenDifference;
						if (frozenDifference < 0)
						{
							gGT->frozenTimeRemaining = 0;
						}
						else
						{
							timerOrEndMode = GAME_TRACKER->timer;
							if (timerOrEndMode == (timerOrEndMode / 6) * 6)
							{
								if (timerOrEndMode == (timerOrEndMode / 0xc) * 0xc)
								{
									OtherFX_Play_LowLevel(0x40, '\0', 0x8c9080);
								}
								else
								{
									OtherFX_Play_LowLevel(0x40, '\0', 0x8c8880);
								}
							}
						}
					}
					else
					{
						if ((GAME_TRACKER->gameMode1 & END_OF_RACE) == 0)
						{
							gGT->elapsedEventTime += gGT->elapsedTimeMS;
						}
					}
				}
			}
		}

		CTR_CycleTex_AllModels(-1, (struct Model **)PLYROBJECTLIST, gGT->timer);
		CTR_CycleTex_AllModels(gGT->level1->numModels, gGT->level1->ptrModelsPtrArray, gGT->timer);

		{
			struct GameTracker *tallyTracker = GAME_TRACKER;
			struct Thread *tallyThread;
			leastAttackingDriver = 0;
			tallyThread = tallyTracker->threadBuckets[0].thread;
			secondLeastAttackingDriver = leastAttackingDriver;
			if (tallyThread != 0)
			{
				for (; tallyThread != 0; tallyThread = tallyThread->siblingThread)
				{
					struct Driver *currentDriver = tallyThread->object;

					if (currentDriver->driverID == 0)
					{
						leastAttackingDriver = currentDriver;
						continue;
					}

					if (currentDriver->driverID == 1)
					{
						secondLeastAttackingDriver = currentDriver;
					}

#if defined(CTR_NATIVE)
					// NOTE(aalhendi): Retail may read PSX low memory before driver 0 appears.
					if (leastAttackingDriver == NULL)
					{
						continue;
					}
#endif

					if (currentDriver->numTimesAttacking < leastAttackingDriver->numTimesAttacking)
					{
						secondLeastAttackingDriver = leastAttackingDriver;
						leastAttackingDriver = currentDriver;
					}
				}
			}
		}

		{
			int attackDifference;
			if (((leastAttackingDriver != 0) && (secondLeastAttackingDriver != 0)) &&
			    (attackDifference = (u32)secondLeastAttackingDriver->numTimesAttacking - (u32)leastAttackingDriver->numTimesAttacking,
			     leastAttackingDriver->quip2 < attackDifference))
			{
				leastAttackingDriver->quip2 = (s16)attackDifference;
			}
		}

		loopIndex = 0;
		threadBucketBase = (u8 *)gGT;
		stageBucketOffset = loopIndex;
		threadBucketOffset = offsetof(struct GameTracker, threadBuckets);
		for (; loopIndex < PAUSE; threadBucketBase += sizeof(struct ThreadBucket), stageBucketOffset += sizeof(struct ThreadBucket), loopIndex++,
		                          threadBucketOffset += sizeof(struct ThreadBucket))
		{
			struct GameTracker *bucketGlobal = GAME_TRACKER;
			struct ThreadBucket *currentBucket;
			currentBucket = (struct ThreadBucket *)((u8 *)gGT + threadBucketOffset);
			if ((((bucketGlobal->gameMode1 & DEBUG_MENU) == 0) || ((currentBucket->boolCantPause & 1) != 0)) && currentBucket->thread != 0)
			{
				if (loopIndex == 0)
				{
					for (bucketThread = bucketGlobal->threadBuckets[0].thread; bucketThread != 0; bucketThread = bucketThread->siblingThread)
					{
						VehPickupItem_ShootOnCirclePress((struct Driver *)bucketThread->object);
					}

					// run all driver funcPtrs,
					// all drivers must run the same DRIVER_FUNC_* stage
					// at the same time, that's why the stages exist
					{
						int driverStageOffset;
						driverStageIndex = 0;
						driverStageOffset = stageBucketOffset;
						for (; driverStageIndex < DRIVER_FUNC_COUNT; driverStageIndex++)
						{
							struct ThreadBucket *stageBucket;
							// NOTE(aalhendi): 32-bit address sums preserve retail operand order;
							// the loads still address the actual bucket and Driver fields.
							stageBucket = (struct ThreadBucket *)((u32)GAME_TRACKER + (u32)driverStageOffset + offsetof(struct GameTracker, threadBuckets));
							bucketThread = stageBucket->thread;
							if (bucketThread != 0)
							{
								int driverFuncOffset = driverStageIndex * sizeof(DriverFunc);
								do
								{
									if (bucketThread->funcThTick == 0)
									{
										struct Driver *stageDriver = (struct Driver *)bucketThread->object;
										u8 *stageFuncAddress;
										stageFuncAddress = (u8 *)((u32)stageDriver + (u32)driverFuncOffset);
										driverStageFunc = *(DriverFunc *)(stageFuncAddress + offsetof(struct Driver, funcPtrs));
										if (driverStageFunc != 0)
											driverStageFunc(bucketThread, stageDriver);
									}
									bucketThread = bucketThread->siblingThread;
								} while (bucketThread != 0);
							}
						}
					}
				}

				ThTick_RunBucket(((struct ThreadBucket *)(threadBucketBase + offsetof(struct GameTracker, threadBuckets)))->thread);
			}
		}

		MAIN_FRAME_BOTS_UPDATE(GAME_TRACKER);
		GhostTape_WriteMoves(0);
		{
			struct GameTracker *particleTracker = GAME_TRACKER;
			particleTracker->unk1cc4[4] = (u32)(particleTracker->unk1cc4[4] * 10000) / 0x147e;
			MAIN_FRAME_PARTICLE_UPDATE(particleTracker);
		}
	}
	else
	{
		struct Thread *akuThread = gGT->threadBuckets[AKUAKU].thread;
		if (akuThread != 0)
		{
			ThTick_RunBucket(akuThread);
		}
	}

	isRacingOrBattleOpen = LOAD_IsOpen_RacingOrBattle();
	if (isRacingOrBattleOpen != 0)
	{
		if ((GAME_TRACKER->gameMode1 & PAUSE_ALL) == 0)
		{
			RB_Bubbles_RoosTubes();
		}
		if (GAME_TRACKER->threadBuckets[BURST].thread != 0)
		{
			RB_Burst_DrawAll(GAME_TRACKER);
		}
	}

	PROC_CheckAllForDead();

	if ((GAME_TRACKER->gameMode1 & PAUSE_ALL) == 0)
	{
		Audio_Update1();
	}

	gGT->gameMode1_prevFrame = gGT->gameMode1;
	connectedPads = GAMEPAD_GetNumConnected(g_gamepadsPtr);
	modeTracker = GAME_TRACKER;
	frameMode = modeTracker->gameMode1;

	if ((frameMode & END_OF_RACE) != 0)
	{
		if (GAME_TRACKER->timerEndOfRaceVS != 0)
		{
			modeMask = frameMode & ARCADE_MODE;
			if (modeMask == 0)
			{
				if (GAME_TRACKER->timerEndOfRaceVS < 0x96)
				{
					UI_VsQuipDrawAll();
					UI_VsWaitForPressX();
				}
				if (0x1e < GAME_TRACKER->timerEndOfRaceVS)
				{
					GAME_TRACKER->timerEndOfRaceVS--;
				}
			}
			else
			{
				GAME_TRACKER->timerEndOfRaceVS = 0;
			}
		}
		else
		{
			timerOrEndMode = GAME_TRACKER->gameModeEnd;
			if ((timerOrEndMode & AKU_SONG) == 0)
			{
				if ((timerOrEndMode & CRYSTAL_CHALLENGE) != 0)
				{
					if (GAME_TRACKER->unk_timerCooldown_similarTo_1d36 == 0)
					{
						u32 endPause = timerOrEndMode & PAUSE_2;
						if (endPause == 0)
						{
							return;
						}

						submitMenuStatus = SubmitName_DrawMenu(0x140);

						// if not done yet
						if (submitMenuStatus == 0)
						{
							return;
						}


						// if SAVE
						if (submitMenuStatus == 1)
						{
							boolSaveCupProgress = 0;

							SelectProfile_ToggleMode(SELECT_PROFILE_MODE_SLOT_SAVE);

							RECTMENU_Show(&menuWarning2);
							GAME_TRACKER->gameModeEnd |= NEW_NAME;

							return;
						}

						// if -1 (cancel)
						{
							// NOTE(aalhendi): Keep -1 full-width until the byte store.
							int cancelIndex = -1;
							GAME_TRACKER->newHighScoreIndex = cancelIndex;
						}
						GAME_TRACKER->gameModeEnd &= ~(NEW_BEST_LAP | NEW_HIGH_SCORE);
						return;
					}
				}
				else
				{
					if (GAME_TRACKER->unk_timerCooldown_similarTo_1d36 == 0)
					{
						return;
					}
				}
				GAME_TRACKER->unk_timerCooldown_similarTo_1d36--;
			}
		}
	}
	else
	{
		u32 pauseTest;
		// NOTE(aalhendi): Copy the actual spilled flag so old GCC can reuse
		// its reload scratch for this conversion and the earlier divides.
		CTR_PSX_COPY_VALUE(pauseTest, wasPausedAtFrameStart);
		if (pauseTest || ((gGT->gameMode1 & PAUSE_ALL) != 0))
		{
			if (GAME_TRACKER->cooldownfromPauseUntilUnpause != 0)
			{
				GAME_TRACKER->cooldownfromPauseUntilUnpause--;
			}
			else
			{
				if (((ptrActiveMenu != &menuRacingWheelConfig) && (ptrActiveMenu != &ah_menuHintMenu) // in 232
				     ) &&
				    ((AnyPlayerTap & BTN_START) != 0))
				{
					RECTMENU_ClearInput();
					GAME_TRACKER->gameMode1 &= ~PAUSE_1;

					MainFrame_TogglePauseAudio(0);
					OtherFX_Play(1, 1);

					MainFreeze_SafeAdvDestroy();
					ElimBG_Deactivate(GAME_TRACKER);

					RECTMENU_Hide(ptrActiveMenu);
					GAME_TRACKER->cooldownFromUnpauseUntilPause = 5;
				}
			}
		}
		else
		{
			if (GAME_TRACKER->cooldownFromUnpauseUntilPause != 0)
			{
				GAME_TRACKER->cooldownFromUnpauseUntilPause--;
			}
			else
			{
				modeMask = frameMode & (GAME_CUTSCENE | END_OF_RACE | MAIN_MENU);
				if (modeMask == 0)
				{
					if (ptrActiveMenu == 0)
					{
						if (AkuAkuHintState == 0)
						{
							if (!RaceFlag_IsFullyOnScreen())
							{
								{
									struct GamepadBuffer *pausePad;
									int padPlayers;
									loopIndex = 0;
									if (gGT->numPlyrCurrGame != 0)
									{
										pausePad = &gGamepads->gamepad[0];
										do
										{
											if ((((connectedPads != 0) && ((!(b16)MainFrame_HaveAllPads((u16)GAME_TRACKER->numPlyrNextGame) &&

											                                ((gGT->gameMode1 & PAUSE_ALL) == 0)))) ||
											     ((pausePad->buttonsTapped & BTN_START) != 0)) &&
											    (GAME_TRACKER->overlayIndex_Threads != OVERLAY_INDEX_NONE))
											{
												// NOTE(aalhendi): Retail writes this before freezing the game for pause.
												GAME_TRACKER->gameModeEnd = (GAME_TRACKER->gameMode1 & GAME_MODE_END_RETAINED_MODE_MASK) | PAUSE_1;

												MainFreeze_IfPressStart();

												GAME_TRACKER->cooldownfromPauseUntilUnpause = 5;
											}

											padPlayers = gGT->numPlyrCurrGame;
											CTR_PSX_KEEP_VALUE_RELAXED(padPlayers);
											loopIndex++;
											pausePad++;
										} while (loopIndex < padPlayers);
									}
								}
							}
						}
					}
				}
			}
		}
	}
	return;
}
