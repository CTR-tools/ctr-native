#include <common.h>

enum ArcadeAdventureEndMenuConstants
{
	AA_SCREEN_DEPTH = 0x200,
	AA_BIG_NUM_TARGET_SCALE = 0x1e00,
	AA_CTR_HUD_SLOT = 0x12,
	AA_CTR_LETTER_BASE_SCALE = 0x800,
	AA_CTR_LETTER_SCALE_BIAS_LOW = 0x401,
	AA_CTR_LETTER_GROW_STEP = 0x400,
	AA_CTR_LETTER_FLYIN_FRAMES = 8,
	AA_CTR_LETTER_FLYOUT_FRAMES = 10,
	AA_TOKEN_GROW_LIMIT = 0x2001,
	AA_TOKEN_GROW_STEP = 0x200,
	AA_TOKEN_AWARD_TEXT_FLY_FRAMES = 8,
	AA_CTR_TEXT_FLYIN_START_FRAME = 140,
	AA_CTR_TEXT_FLYOUT_START_FRAME = 230,
	AA_CTR_TEXT_FLYOUT_AWARD_OFFSET = 50,
	AA_CTR_ALREADY_UNLOCKED_FLYOUT_FRAME = CTR_SECONDS_TO_FRAMES(10),
	AA_CONFIRM_BUTTON_MASK = BTN_CROSS_one | BTN_CIRCLE,
	AA_MENU_READY_FLAG = 1,
	AA_RESULT_WAIT_FRAMES = CTR_SECONDS_TO_FRAMES(1),
	AA_RESULT_MAX_FRAMES = CTR_SECONDS_TO_FRAMES(30),
	AA_DRIVER_ICON_STAGGER_FRAMES = 10,
	AA_DRIVER_ICON_SPACING = 56,
	AA_DRIVER_ICON_EXIT_FRAME = CTR_SECONDS_TO_FRAMES(10),
	AA_DRIVER_ICON_SCALE = 0x1000,
	AA_DRIVER_ICON_GRAY_CHANNEL = 0x80,
	AA_CONTINUE_DELAY_FRAMES = 110,
	AA_CTR_LETTER_FALL_DELAY_FRAMES = 6,
	AA_CTR_LETTER_FALL_MIN_Y = -300,
	AA_CTR_LETTER_FALL_MIN_VEL_Y = -0x14,
	AA_KEY_BOSS_COUNT = 4,
	AA_HUD_ELEMENTS_PER_DRIVER = 0x14,
	AA_TIME_DISPLAY_BIG_NUM_SLOT = 2,
	AA_TIME_DISPLAY_SUFFIX_SLOT = 5,
	AA_TIME_DISPLAY_SKIP_FRAME = 110,
	AA_TIME_DISPLAY_LATE_FRAME = CTR_SECONDS_TO_FRAMES(10),
	AA_TIME_DISPLAY_FLYIN_FRAMES = CTR_SECONDS_TO_FRAMES(1),
	AA_TIME_DISPLAY_FLYOUT_FRAMES = 15,
	AA_TIME_BOX_HEIGHT_7_LAPS = 0x49,
	AA_TIME_BOX_HEIGHT_5_LAPS = 0x39,
	AA_TIME_BOX_HEIGHT_DEFAULT = 0x44,
	AA_ADD_CONFIG_0_PAGE_OFFSET = -0x2f00,
};

// NOTE(aalhendi): Retail stores this writable one-character string before the
// overlay code.
global_variable s32 s_driverRankString222 CTR_PSX_MATCH_SECTION(".rodata") = 0x20;
extern struct RectMenu menu222;
extern struct RectMenu menu222_2P;

// NOTE(aalhendi): The matching build overrides these defaults through its
// private retail-symbol header. Native code reaches the same state through the
// canonical aggregates.
#define gameHudStructs    (g_hudStructPtr)
#define gameMenuRetryExit (menuRetryExit)

void AA_EndEvent_DrawMenu(void)
{
	struct Driver *driver;
	struct GameTracker **gameTrackerSlot;
	struct GameTracker *raceGameTracker;
	struct GameTracker *adventureGameTracker;
	register struct PushBuffer *pushBuffer CTR_PSX_REGISTER("$22");
	struct UiElement2D *hudArray;
	struct Instance *hudC;
	struct Instance *hudT;
	struct Instance *hudWork;
	register struct Instance *hudToken CTR_PSX_REGISTER("$5");
	struct UiElement3D *letter;
	char *driverRankString;
	SVec2 pos;
	s16 timeOffsetFrames;
	s16 driverIconFrame;
	u16 continueDelayOffset;
	s32 rewardBit;
	s16 letterCOffsetX;
	s16 letterTOffsetX;
	s16 letterROffsetX;
	s32 letterTPositionOffsetX;
	s32 letterRPositionOffsetX;
	s32 letterRPositionY;
	s32 ctrAnimationFrame;
	b32 isCtrUnlockedFlyout;
	s16 ctrUnlockedFlyoutStartFrame;
	s32 tokenPositionY;
	b32 tokenGrowthDelayed;
	s32 tokenAwardFrame;
	s32 i;

	// NOTE(aalhendi): This compiler barrier preserves retail's address-page
	// allocation across initialization; it does not change game state.
	CTR_PSX_RELOAD(GAME_TRACKER);
	timeOffsetFrames = 0;
	continueDelayOffset = 0;
	driver = GAME_TRACKER->drivers[0];
	hudArray = gameHudStructs[GAME_TRACKER->numPlyrCurrGame - 1];
	pushBuffer = &GAME_TRACKER->pushBuffer[0];
	driverRankString = (char *)&s_driverRankString222;
	if (framesSinceRaceEnded < AA_RESULT_MAX_FRAMES)
	{
		framesSinceRaceEnded++;
	}
	CTR_PSX_RELOAD(framesSinceRaceEnded);

	if (driver->instBigNum->scale.x != AA_BIG_NUM_TARGET_SCALE)
	{
		driver->instFruitDisp->scale.x = 0;
		driver->instFruitDisp->scale.y = 0;
		driver->instFruitDisp->scale.z = 0;
	}

	adventureGameTracker = GAME_TRACKER;

	// If adventure mode
	if ((adventureGameTracker->gameMode1 & ADVENTURE_MODE) != 0)
	{
		if ((driver->driverRank != 0) || (driver->PickupLetterHUD.numCollected != 3))
		{
			// A lost or incomplete token run drops the letters in a six-frame stagger.
			if (framesSinceRaceEnded < AA_RESULT_MAX_FRAMES)
			{
				hudC = ptrHudC;
#if defined(CTR_NATIVE)
				// NOTE(aalhendi): Gem Cup and other non-CTR-token Adventure races do not
				// spawn C/T/R HUD instances; PSX tolerates NULL low-memory reads, native cannot.
				if ((hudC != NULL) && ((hudC->flags & HIDE_MODEL) == 0) && (hudC->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#else
				if (((hudC->flags & HIDE_MODEL) == 0) && (hudC->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#endif
				{
					letter = hudC->thread->object;
					hudC->matrix.t[0] += letter->vel[0];
					hudC->matrix.t[1] -= letter->vel[1];
					if (letter->vel[1] > AA_CTR_LETTER_FALL_MIN_VEL_Y)
					{
						letter->vel[1] -= 2;
					}
				}

				// NOTE(aalhendi): Retail applies T and R horizontal velocity to C
				// while each letter keeps its own vertical motion.
				hudT = ptrHudT;
#if defined(CTR_NATIVE)
				if ((hudT != NULL) && ((hudT->flags & HIDE_MODEL) == 0) && (framesSinceRaceEnded > AA_CTR_LETTER_FALL_DELAY_FRAMES) &&
				    (hudT->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#else
				if (((hudT->flags & HIDE_MODEL) == 0) && (framesSinceRaceEnded > AA_CTR_LETTER_FALL_DELAY_FRAMES) &&
				    (hudT->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#endif
				{
					letter = hudT->thread->object;
#if defined(CTR_NATIVE)
					if (ptrHudC != NULL)
#endif
					{
						ptrHudC->matrix.t[0] += letter->vel[0];
					}
					hudT->matrix.t[1] -= letter->vel[1];
					if (letter->vel[1] > AA_CTR_LETTER_FALL_MIN_VEL_Y)
					{
						letter->vel[1] -= 2;
					}
				}

				hudT = ptrHudR;
#if defined(CTR_NATIVE)
				if ((hudT != NULL) && ((hudT->flags & HIDE_MODEL) == 0) && (framesSinceRaceEnded > AA_CTR_LETTER_FALL_DELAY_FRAMES * 2) &&
				    (hudT->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#else
				if (((hudT->flags & HIDE_MODEL) == 0) && (framesSinceRaceEnded > AA_CTR_LETTER_FALL_DELAY_FRAMES * 2) &&
				    (hudT->matrix.t[1] > AA_CTR_LETTER_FALL_MIN_Y))
#endif
				{
					letter = hudT->thread->object;
#if defined(CTR_NATIVE)
					if (ptrHudC != NULL)
#endif
					{
						ptrHudC->matrix.t[0] += letter->vel[0];
					}
					hudT->matrix.t[1] -= letter->vel[1];
					if (letter->vel[1] > AA_CTR_LETTER_FALL_MIN_VEL_Y)
					{
						letter->vel[1] -= 2;
					}
				}
			}

			driver->PickupLetterHUD.numCollected = 0;
		}
#if defined(CTR_NATIVE)
		else if ((ptrHudC != NULL) && (ptrHudT != NULL) && (ptrHudR != NULL) && (ptrToken != NULL))
#else
		else
#endif
		{
			if (CHECK_ADV_BIT(advProgress.rewards, adventureGameTracker->levelID + ADV_REWARD_FIRST_CTR_TOKEN))
			{
				ctrAnimationFrame = framesSinceRaceEnded;
				ctrUnlockedFlyoutStartFrame = AA_CTR_ALREADY_UNLOCKED_FLYOUT_FRAME;
				isCtrUnlockedFlyout = ctrUnlockedFlyoutStartFrame < ctrAnimationFrame;
				if (isCtrUnlockedFlyout)
				{
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hudArray[AA_CTR_HUD_SLOT].x + 0x10, hudArray[AA_CTR_HUD_SLOT].y + 0x10, -400,
					                 hudArray[AA_CTR_HUD_SLOT].y + 0x10, ctrAnimationFrame - AA_CTR_ALREADY_UNLOCKED_FLYOUT_FRAME, AA_CTR_LETTER_FLYOUT_FRAMES);
				}
				else
				{
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hudArray[AA_CTR_HUD_SLOT].x, hudArray[AA_CTR_HUD_SLOT].y, hudArray[AA_CTR_HUD_SLOT].x + 0x10,
					                 hudArray[AA_CTR_HUD_SLOT].y + 0x10, ctrAnimationFrame, AA_CTR_LETTER_FLYIN_FRAMES);
				}

				ptrHudC->matrix.t[0] = UI_ConvertX_2(pos.x, AA_SCREEN_DEPTH);
				ptrHudC->matrix.t[1] = UI_ConvertY_2(pos.y, AA_SCREEN_DEPTH);
				ptrHudT->matrix.t[0] = UI_ConvertX_2(pos.x + 0x1d, AA_SCREEN_DEPTH);
				ptrHudT->matrix.t[1] = UI_ConvertY_2(pos.y - 1, AA_SCREEN_DEPTH);
				ptrHudR->matrix.t[0] = UI_ConvertX_2(pos.x + 0x3a, AA_SCREEN_DEPTH);
				ptrHudR->matrix.t[1] = UI_ConvertY_2(pos.y, AA_SCREEN_DEPTH);
			}
			else
			{
				register s32 scaleBaseOffset CTR_PSX_REGISTER("$4");
				register s32 scaleOffset CTR_PSX_REGISTER("$3");

				scaleBaseOffset = ptrHudC->scale.x - AA_CTR_LETTER_BASE_SCALE;
				scaleOffset = scaleBaseOffset;
				if (scaleBaseOffset < 0)
				{
					scaleOffset = ptrHudC->scale.x - AA_CTR_LETTER_SCALE_BIAS_LOW;
				}
				scaleOffset >>= 10;
				CTR_PSX_KEEP_VALUE(scaleOffset);
				scaleOffset *= 3;
				CTR_PSX_KEEP_VALUE(scaleOffset);
				letterCOffsetX = 0;
				letterTOffsetX = scaleOffset * 4;
				CTR_PSX_KEEP_VALUE(letterTOffsetX);

				pos.x = hudArray[AA_CTR_HUD_SLOT].x;
				pos.y = hudArray[AA_CTR_HUD_SLOT].y;
				ctrAnimationFrame = framesSinceRaceEnded;
				letterROffsetX = scaleOffset * 8;

				if (AA_CTR_TEXT_FLYOUT_START_FRAME < ctrAnimationFrame)
				{
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hudArray[AA_CTR_HUD_SLOT].x + 0x10, hudArray[AA_CTR_HUD_SLOT].y + 0x50, -400,
					                 hudArray[AA_CTR_HUD_SLOT].y + 0x50, ctrAnimationFrame - AA_CTR_TEXT_FLYOUT_START_FRAME, AA_CTR_LETTER_FLYOUT_FRAMES);
				}
				else
				{
					if (AA_CTR_TEXT_FLYIN_START_FRAME < ctrAnimationFrame)
					{
						UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hudArray[AA_CTR_HUD_SLOT].x + 0x10, hudArray[AA_CTR_HUD_SLOT].y + 0x10,
						                 hudArray[AA_CTR_HUD_SLOT].x - 0x10, hudArray[AA_CTR_HUD_SLOT].y + 0x50,
						                 ctrAnimationFrame - AA_CTR_TEXT_FLYIN_START_FRAME, AA_CTR_LETTER_FLYIN_FRAMES);

						if (ptrHudC->scale.x == AA_CTR_LETTER_BASE_SCALE)
						{
							OtherFX_Play(0x67, 1);
						}

						// NOTE(aalhendi): Retail ends growth when the X lerp reaches its
						// target; there is no independent scale clamp.
						if (pos.x != hudArray[AA_CTR_HUD_SLOT].x - 0x10)
						{
							register struct Instance *growthHudT CTR_PSX_REGISTER("$5");
							register u16 growthScale CTR_PSX_REGISTER("$2");

							// NOTE(aalhendi): GCC 2.8.1 interleaves the next HUD pointer load
							// with each letter's scale stores. Keep the split updates in order.
							hudC = ptrHudC;
							growthScale = hudC->scale.x + AA_CTR_LETTER_GROW_STEP;
							hudC->scale.y += AA_CTR_LETTER_GROW_STEP;
							CTR_PSX_MEMORY_BARRIER();
							hudC->scale.x = growthScale;
							growthScale = hudC->scale.z;
							growthHudT = ptrHudT;
							hudC->scale.z = growthScale + AA_CTR_LETTER_GROW_STEP;

							growthScale = growthHudT->scale.x + AA_CTR_LETTER_GROW_STEP;
							growthHudT->scale.y += AA_CTR_LETTER_GROW_STEP;
							CTR_PSX_MEMORY_BARRIER();
							growthHudT->scale.x = growthScale;
							growthScale = growthHudT->scale.z;
							hudWork = ptrHudR;
							growthHudT->scale.z = growthScale + AA_CTR_LETTER_GROW_STEP;

							hudWork->scale.x += AA_CTR_LETTER_GROW_STEP;
							hudWork->scale.y += AA_CTR_LETTER_GROW_STEP;
							hudWork->scale.z += AA_CTR_LETTER_GROW_STEP;
						}
					}
					else
					{
						UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hudArray[AA_CTR_HUD_SLOT].x, hudArray[AA_CTR_HUD_SLOT].y, hudArray[AA_CTR_HUD_SLOT].x + 0x10,
						                 hudArray[AA_CTR_HUD_SLOT].y + 0x10, ctrAnimationFrame, AA_CTR_LETTER_FLYIN_FRAMES);
					}
				}

				ptrHudC->matrix.t[0] = UI_ConvertX_2(pos.x + letterCOffsetX, AA_SCREEN_DEPTH);
				ptrHudC->matrix.t[1] = UI_ConvertY_2(pos.y, AA_SCREEN_DEPTH);
				letterTPositionOffsetX = letterTOffsetX + 0x1d;
				ptrHudT->matrix.t[0] = UI_ConvertX_2(pos.x + letterTPositionOffsetX, AA_SCREEN_DEPTH);
				ptrHudT->matrix.t[1] = UI_ConvertY_2(pos.y - 1, AA_SCREEN_DEPTH);
				letterRPositionOffsetX = letterROffsetX + 0x3a;
				ptrHudR->matrix.t[0] = UI_ConvertX_2(pos.x + letterRPositionOffsetX, AA_SCREEN_DEPTH);
				letterRPositionY = UI_ConvertY_2(pos.y, AA_SCREEN_DEPTH);
				hudWork = ptrHudR;
				hudWork->depthBiasNormal = 1;

				hudToken = ptrToken;
				hudWork->matrix.t[1] = letterRPositionY;
				hudToken->flags &= ~HIDE_MODEL;
				ptrToken->matrix.t[0] = UI_ConvertX_2(pos.x + letterTPositionOffsetX, AA_SCREEN_DEPTH);
				tokenPositionY = UI_ConvertY_2(pos.y + 0x18, AA_SCREEN_DEPTH);
				tokenGrowthDelayed = framesSinceRaceEnded <= AA_CTR_TEXT_FLYIN_START_FRAME;
				hudWork = ptrToken;
				hudWork->matrix.t[1] = tokenPositionY;

				if (!tokenGrowthDelayed && (hudWork->scale.x < AA_TOKEN_GROW_LIMIT))
				{
					hudWork->scale.x += AA_TOKEN_GROW_STEP;
					hudWork->scale.y += AA_TOKEN_GROW_STEP;
					hudWork->scale.z += AA_TOKEN_GROW_STEP;
				}

				tokenAwardFrame = framesSinceRaceEnded;
				if (tokenAwardFrame >= AA_CTR_TEXT_FLYOUT_START_FRAME + 1)
				{
					// NOTE(aalhendi): Retail uses frames - 50 here, skipping most of
					// the text fly-out.
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x100, 0xa6, -150, 0xa6, tokenAwardFrame - AA_CTR_TEXT_FLYOUT_AWARD_OFFSET,
					                 AA_TOKEN_AWARD_TEXT_FLY_FRAMES);
					DecalFont_DrawLine(lngStrings[LNG_CTR_TOKEN_AWARDED], pos.x, pos.y, FONT_BIG,
					                   (GAME_TRACKER->timer & 1) ? (s16)(JUSTIFY_CENTER | RED) : (s16)(JUSTIFY_CENTER | WHITE));
				}
				else
				{
					if (tokenAwardFrame <= AA_CTR_TEXT_FLYIN_START_FRAME)
					{
						goto finish_token_award_text;
					}
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x264, 0xa6, 0x100, 0xa6, tokenAwardFrame - AA_CTR_TEXT_FLYIN_START_FRAME,
					                 AA_TOKEN_AWARD_TEXT_FLY_FRAMES);
					DecalFont_DrawLine(lngStrings[LNG_CTR_TOKEN_AWARDED], pos.x, pos.y, FONT_BIG,
					                   (GAME_TRACKER->timer & 1) ? (s16)(JUSTIFY_CENTER | RED) : (s16)(JUSTIFY_CENTER | WHITE));
				}
			finish_token_award_text:

				continueDelayOffset = 120;
				timeOffsetFrames = 160;
			}
		}
	}

	for (i = 0; i < GAME_TRACKER->numPlyrCurrGame; i++)
	{
		// Draw how much time it took to finish laps and race
		AA_EndEvent_DisplayTime(i, timeOffsetFrames);
	}

	// NOTE(aalhendi): Keep the repeated frame test. GCC 2.8.1 emits the two
	// retail branches from this source shape.
	if ((framesSinceRaceEnded >= AA_RESULT_WAIT_FRAMES) && (framesSinceRaceEnded >= AA_RESULT_WAIT_FRAMES) && (GAME_TRACKER->numPlyrCurrGame == 1))
	{
		struct GameTracker *iconGameTracker;
		struct MetaDataCHAR *characterMetadata;
		s32 totalRacers;
		register s32 totalRacersPending CTR_PSX_REGISTER("$7");
		s32 loopTotalRacers;
		s32 lastRacerIndex;
		s32 driverIconLerpFrame;

		CTR_PSX_KEEP_VALUE(driverRankString);
		iconGameTracker = GAME_TRACKER;
		CTR_PSX_CLOBBER("$6");

		// start counting time 1 second after race ends
		driverIconFrame = (framesSinceRaceEnded & 0xffff) - AA_RESULT_WAIT_FRAMES;
		{
			register s32 botRacers CTR_PSX_REGISTER("$3");

			totalRacers = iconGameTracker->numPlyrCurrGame;
			botRacers = iconGameTracker->numBotsNextGame;
			totalRacers += botRacers;
		}
		totalRacersPending = totalRacers;

		if (
		    // Every 10 frames
		    ((s16)(driverIconFrame % AA_DRIVER_ICON_STAGGER_FRAMES) == 0) &&

		    // numIconsEOR is the number of icons being
		    // drawn on the end-of-race menu in 1P mode

		    // If you have not drawn all drivers yet
		    (numIconsEOR < totalRacers))
		{
			// add an icon to draw
			numIconsEOR++;
		}

		i = 0;
		if (numIconsEOR > 0)
		{
			u32 characterMetadataPage;

			loopTotalRacers = totalRacersPending;
			lastRacerIndex = loopTotalRacers - 1;
			// NOTE(aalhendi): Materialize the absolute table address in retail's
			// two steps so the icon loop keeps the same register allocation.
			CTR_PSX_LOAD_SYMBOL_PAGE(characterMetadataPage, "MetaDataCharacters");
			CTR_PSX_ADD_SYMBOL_LOW(characterMetadata, characterMetadataPage, "MetaDataCharacters", MetaDataCharacters);
			driverIconLerpFrame = driverIconFrame;

			// loop through all the driver icons
			do
			{
				register s16 *characterIDs CTR_PSX_REGISTER("$3");
				char *rankText;
				u32 iconColor;
				s32 characterID;
				s32 driverIconCurrentFrame;
				s32 driverIconTargetX;
				s32 iconID;

				driverIconTargetX =
				    (u16)pushBuffer->rect.x + (pushBuffer->rect.w - (loopTotalRacers * 44 + lastRacerIndex * 12)) / 2 + (i * AA_DRIVER_ICON_SPACING);

				driverIconCurrentFrame = framesSinceRaceEnded;
				if (AA_DRIVER_ICON_EXIT_FRAME - timeOffsetFrames < driverIconCurrentFrame)
				{
					s32 driverIconExitFrame;

					driverIconExitFrame = driverIconCurrentFrame - AA_DRIVER_ICON_EXIT_FRAME;
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), driverIconTargetX, 0x60, -100, 0x60, driverIconExitFrame + timeOffsetFrames,
					                 AA_DRIVER_ICON_STAGGER_FRAMES);
				}
				else
				{
					UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x218, 0x60, driverIconTargetX, 0x60, driverIconLerpFrame, AA_DRIVER_ICON_STAGGER_FRAMES);
				}
				rankText = driverRankString;

				driverRankString[0] = (char)i + '1';

				// print a single character, a number 1-8,
				DecalFont_DrawLine(rankText, pos.x + 0x20, 0x5f, FONT_SMALL, WHITE);
				driverIconLerpFrame -= AA_DRIVER_ICON_STAGGER_FRAMES;

				iconColor = MakeColorPacked(AA_DRIVER_ICON_GRAY_CHANNEL, AA_DRIVER_ICON_GRAY_CHANNEL, AA_DRIVER_ICON_GRAY_CHANNEL);
				CTR_PSX_FORGET_VALUE(iconColor);
				characterIDs = g_characterIDs;
				characterID = characterIDs[GAME_TRACKER->driversInRaceOrder[i]->driverID];
				iconID = characterMetadata[characterID].iconID;

				// Draw the driver's character icon
				UI_DrawDriverIcon(

				    GAME_TRACKER->ptrIcons[iconID],

				    pos.x, 0x60, &GAME_TRACKER->backBuffer->primMem,

				    // pointer to OT mem
				    GAME_TRACKER->pushBuffer_UI.ptrOT,

				    1, AA_DRIVER_ICON_SCALE, iconColor);
				i++;
			} while (i < numIconsEOR);
		}
	}

	// 0x78 + 0x6e = 0xe6 (230) frames waited for Token Race
	if (framesSinceRaceEnded < continueDelayOffset + AA_CONTINUE_DELAY_FRAMES)
	{
		return;
	}

	if (
	    // If you are in Adventure cup
	    ((GAME_TRACKER->gameMode1 & ADVENTURE_CUP) != 0) ||

	    // If you are in Arcade or VS cup
	    ((GAME_TRACKER->gameMode2 & CUP_ANY_KIND) != 0))
	{
		if (GAME_TRACKER->numPlyrCurrGame == 2)
		{
			DecalFont_DrawLine(lngStrings[LNG_PRESS_TO_CONTINUE], 0x100, 100, FONT_BIG, (JUSTIFY_CENTER | ORANGE));
		}
		else
		{
			DecalFont_DrawLine(lngStrings[LNG_PRESS_TO_CONTINUE], 0x100, 0xbe, FONT_BIG, (JUSTIFY_CENTER | ORANGE));
		}

		// If you do not "Press X to continue"
		if ((AnyPlayerTap & AA_CONFIRM_BUTTON_MASK) == 0)
		{
			return;
		}

		// If you are here, it means you pressed X to continue

		// clear gamepad input
		RECTMENU_ClearInput();

		menuReadyToPass = 0;
		framesSinceRaceEnded = 0;
		numIconsEOR = 1;

		// Disable HUD
		GAME_TRACKER->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK;

		// Enable Cup Standings
		GAME_TRACKER->hudFlags |= HUD_FLAG_CUP_STANDINGS;
		return;
	}

	// If you're in Arcade mode
	if ((GAME_TRACKER->gameMode1 & ARCADE_MODE) != 0)
	{
		if (menuReadyToPass & AA_MENU_READY_FLAG)
		{
			return;
		}

		if (GAME_TRACKER->numPlyrCurrGame == 1)
		{
			RECTMENU_Show(&menu222);
		}
		else
		{
			RECTMENU_Show(&menu222_2P);
		}

		// record that the menu is drawing
		menuReadyToPass |= AA_MENU_READY_FLAG;
		return;
	}

	// Normal Adventure races require first place. Token races also require all
	// three CTR letters.
	if ((GAME_TRACKER->gameMode2 & TOKEN_RACE) == 0)
	{
		if (driver->driverRank == 0)
		{
			goto race_won;
		}
	}
	else if ((driver->driverRank == 0) && (driver->PickupLetterHUD.numCollected == 3))
	{
		goto race_won;
	}
	goto race_lost;

race_won:
	DecalFont_DrawLine(lngStrings[LNG_PRESS_TO_CONTINUE], 0x100, 0xbe, FONT_BIG, (JUSTIFY_CENTER | ORANGE));
	if ((AnyPlayerTap & AA_CONFIRM_BUTTON_MASK) == 0)
	{
		return;
	}
	RECTMENU_ClearInput();
	framesSinceRaceEnded = 0;
	numIconsEOR = 1;
	{
		u32 arenaConfigMask;
		u32 addConfig0Page;
		u32 addConfig0Value;

		// NOTE(aalhendi): A normal lvalue lets GCC fold this address and changes
		// the retail register schedule, so keep the read/modify/write page-relative.
		CTR_PSX_LOAD_SYMBOL_PAGE(addConfig0Page, "g_loadingAddBitsConfig0");
		arenaConfigMask = ADVENTURE_ARENA;
		gameTrackerSlot = &GAME_TRACKER;
		raceGameTracker = gameTrackerSlot[0];
		addConfig0Value = CTR_PSX_PAGE_LVALUE(u32, addConfig0Page, AA_ADD_CONFIG_0_PAGE_OFFSET, g_loadingAddBitsConfig0);
		CTR_PSX_PAGE_LVALUE(u32, addConfig0Page, AA_ADD_CONFIG_0_PAGE_OFFSET, g_loadingAddBitsConfig0) = addConfig0Value | arenaConfigMask;
	}

	{
		register u32 bossConfigMask CTR_PSX_REGISTER("$5");
		u32 *bossConfig;

		bossConfigMask = ADVENTURE_BOSS;
		if (IS_BOSS_RACE(raceGameTracker->gameMode1))
		{
			// Return to Adventure with boss spawning enabled and boss mode removed.
			bossConfig = &g_loadingAddBitsConfig8;
			*bossConfig |= SPAWN_AT_BOSS;
			bossConfig = &g_loadingRemBitsConfig0;
			*bossConfig |= bossConfigMask;

			// The four area bosses award keys. Oxide records story progress and
			// uses the empty podium reward.
			if (raceGameTracker->bossID < AA_KEY_BOSS_COUNT)
			{
				if (!CHECK_ADV_BIT(advProgress.rewards, raceGameTracker->bossID + ADV_REWARD_FIRST_BOSS_KEY))
				{
					UNLOCK_ADV_BIT(advProgress.rewards, raceGameTracker->bossID + ADV_REWARD_FIRST_BOSS_KEY);
					GAME_TRACKER->podiumRewardID = STATIC_KEY;
				}
			}
			else
			{
				if (!CHECK_ADV_BIT(advProgress.rewards, raceGameTracker->bossID + ADV_REWARD_FIRST_BOSS_KEY))
				{
					UNLOCK_ADV_BIT(advProgress.rewards, raceGameTracker->bossID + ADV_REWARD_FIRST_BOSS_KEY);
					UNLOCK_ADV_BIT(advProgress.rewards, raceGameTracker->bossID + ADV_REWARD_FIRST_PURPLE_TOKEN);
				}

				GAME_TRACKER->podiumRewardID = STATIC_BIG1;
				if ((advProgress.rewards[ADV_PROGRESS_WORD_STORY] & ADV_REWARD_BEAT_OXIDE_FIRST_BOSS_MASK) == 0)
				{
					advProgress.rewards[ADV_PROGRESS_WORD_STORY] |= ADV_REWARD_OXIDE_FIRST_WIN_FLAGS;
				}
			}

			// Pinstripe's key podium is in Gem Stone Valley.
			if ((GAME_TRACKER->levelID == HOT_AIR_SKYWAY) && (GAME_TRACKER->podiumRewardID == STATIC_KEY))
			{
				MainRaceTrack_RequestLoad(GEM_STONE_VALLEY);
				return;
			}
			MainRaceTrack_RequestLoad(GAME_TRACKER->prevLEV);
			return;
		}
	}

	// A normal Adventure win awards the first-time trophy and, when all three
	// letters were collected, the track's CTR token.
	rewardBit = GAME_TRACKER->levelID;
	rewardBit += ADV_REWARD_FIRST_TROPHY;
	if (!CHECK_ADV_BIT(advProgress.rewards, rewardBit))
	{
		UNLOCK_ADV_BIT(advProgress.rewards, rewardBit);
		GAME_TRACKER->podiumRewardID = STATIC_TROPHY;
	}

	if (driver->PickupLetterHUD.numCollected == 3)
	{
		UNLOCK_ADV_BIT(advProgress.rewards, GAME_TRACKER->levelID + ADV_REWARD_FIRST_CTR_TOKEN);
	}

	{
		u32 *removeConfig8;

		// Leave token-race mode before returning to the previous Adventure hub.
		removeConfig8 = &g_loadingRemBitsConfig8;
		*removeConfig8 |= TOKEN_RACE;
		MainRaceTrack_RequestLoad(gameTrackerSlot[0]->prevLEV);
	}
	return;

race_lost:
	if ((menuReadyToPass & AA_MENU_READY_FLAG) == 0)
	{
		DecalFont_DrawLine(lngStrings[LNG_PRESS_TO_CONTINUE], 0x100, 0xbe, FONT_BIG, (JUSTIFY_CENTER | ORANGE));

		if ((AnyPlayerTap & AA_CONFIRM_BUTTON_MASK) != 0)
		{
			RECTMENU_ClearInput();
			RECTMENU_Show(&gameMenuRetryExit);
			menuReadyToPass |= AA_MENU_READY_FLAG;
		}
	}
}
void AA_EndEvent_DisplayTime(s16 driverId, s16 timeOffsetFrames)
{
	struct Driver *driver;
	struct GameTracker *gGT;
	register u32 gameTrackerPage CTR_PSX_REGISTER("$2");
	register struct GameTracker *hudGT CTR_PSX_REGISTER("$4");
	struct UiElement2D **hudStructs;
	struct UiElement2D *hudArray;
	struct UiElement2D *hud;
	RECT timeBoxRect;
	SVec2 pos;
	s16 timeBoxHeight;
	s16 bigNumY;
	s32 suffixY;
	s32 clockY;
	s32 hudArrayIndex;

	// NOTE(aalhendi): Retail materializes both absolute pages before either
	// lookup. Keeping that order preserves the entry register allocation.
	CTR_PSX_LOAD_SYMBOL_PAGE(gameTrackerPage, "g_gameTrackerPtr");
	CTR_PSX_LOAD_SYMBOL_PAGE(hudStructs, "g_hudStructPtr");
	CTR_PSX_LOAD_WORD_FROM_PAGE(hudGT, gameTrackerPage, "g_gameTrackerPtr", GAME_TRACKER);
	CTR_PSX_ADD_SYMBOL_LOW(hudStructs, hudStructs, "g_hudStructPtr", gameHudStructs);
	CTR_PSX_BIND_VALUE_CLOBBER(hudGT, "$31");
	hudArrayIndex = hudGT->numPlyrCurrGame - 1;
	hudArray = hudStructs[hudArrayIndex];

	timeBoxHeight = AA_TIME_BOX_HEIGHT_7_LAPS;
	if (hudGT->numLaps != 7)
	{
		timeBoxHeight = AA_TIME_BOX_HEIGHT_DEFAULT;
		if (hudGT->numLaps == 5)
		{
			timeBoxHeight = AA_TIME_BOX_HEIGHT_5_LAPS;
		}
	}

	bigNumY = 0x41;
	if (driverId == 0)
	{
		bigNumY = -0x3d;
		suffixY = 9;
		clockY = 0x3e;
	}
	else
	{
		suffixY = 0x89;
		clockY = 0xc3;
	}

	gGT = GAME_TRACKER;
	driver = gGT->drivers[driverId];

	// increment counter for number of frames since the player ended the race
	driver->framesSinceRaceEnded_forThisDriver++;

	if (
	    // if player ended race less than 110 frames ago
	    (driver->framesSinceRaceEnded_forThisDriver < AA_TIME_DISPLAY_SKIP_FRAME) &&

	    // If you press Cross or Circle
	    ((AnyPlayerTap & AA_CONFIRM_BUTTON_MASK) != 0) &&

	    // only one player
	    (gGT->numPlyrCurrGame == 1))
	{
		// Assume race ended 110 frames ago
		driver->framesSinceRaceEnded_forThisDriver = AA_TIME_DISPLAY_SKIP_FRAME;
		framesSinceRaceEnded = AA_TIME_DISPLAY_SKIP_FRAME;

		numIconsEOR = gGT->numPlyrCurrGame + gGT->numBotsNextGame;

		// clear gamepad input (for menus)
		RECTMENU_ClearInput();
	}

	// === Draw BigNum ===

	// If race ended more than 10 seconds ago.
	if (AA_TIME_DISPLAY_LATE_FRAME - timeOffsetFrames < driver->framesSinceRaceEnded_forThisDriver)
	{
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), -0xae, bigNumY,
		                 UI_ConvertX_2(-100, hudArray[driverId * AA_HUD_ELEMENTS_PER_DRIVER + AA_TIME_DISPLAY_BIG_NUM_SLOT].z), bigNumY,
		                 driver->framesSinceRaceEnded_forThisDriver + (timeOffsetFrames - AA_TIME_DISPLAY_LATE_FRAME), AA_TIME_DISPLAY_FLYOUT_FRAMES);
	}

	// If not
	else
	{
		struct UiElement2D *bigNumHud;

		bigNumHud = (struct UiElement2D *)((u32)(driverId * AA_HUD_ELEMENTS_PER_DRIVER * sizeof(*hudArray)) + (u32)hudArray);
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), UI_ConvertX_2(bigNumHud[AA_TIME_DISPLAY_BIG_NUM_SLOT].x, bigNumHud[AA_TIME_DISPLAY_BIG_NUM_SLOT].z),
		                 UI_ConvertY_2(bigNumHud[AA_TIME_DISPLAY_BIG_NUM_SLOT].y, bigNumHud[AA_TIME_DISPLAY_BIG_NUM_SLOT].z), -0xae, bigNumY,
		                 driver->framesSinceRaceEnded_forThisDriver, AA_TIME_DISPLAY_FLYIN_FRAMES);
	}

	driver->instBigNum->matrix.t[0] = pos.x;
	driver->instBigNum->matrix.t[1] = pos.y;

	hud = (struct UiElement2D *)((u32)(driverId * AA_HUD_ELEMENTS_PER_DRIVER * sizeof(*hudArray)) + (u32)hudArray);

	// interpolate scale to the target big-number size
	UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hud[AA_TIME_DISPLAY_BIG_NUM_SLOT].scale, 0, AA_BIG_NUM_TARGET_SCALE, 0, driver->framesSinceRaceEnded_forThisDriver,
	                 AA_TIME_DISPLAY_FLYIN_FRAMES);

	driver->instBigNum->scale.x = pos.x;
	driver->instBigNum->scale.y = pos.x;
	driver->instBigNum->scale.z = pos.x;

	// === Draw Suffix ===

	if (AA_TIME_DISPLAY_LATE_FRAME - timeOffsetFrames < driver->framesSinceRaceEnded_forThisDriver)
	{
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x78, suffixY, -0x3c, suffixY,
		                 driver->framesSinceRaceEnded_forThisDriver + (timeOffsetFrames - AA_TIME_DISPLAY_LATE_FRAME), AA_TIME_DISPLAY_FLYOUT_FRAMES);
	}
	else
	{
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), hud[AA_TIME_DISPLAY_SUFFIX_SLOT].x, hud[AA_TIME_DISPLAY_SUFFIX_SLOT].y, 0x78, suffixY,
		                 driver->framesSinceRaceEnded_forThisDriver, AA_TIME_DISPLAY_FLYIN_FRAMES);
	}

	UI_DrawPosSuffix(pos.x, pos.y, driver, 0);

	// === DrawRaceClock ===

	if (AA_TIME_DISPLAY_LATE_FRAME - timeOffsetFrames < driver->framesSinceRaceEnded_forThisDriver)
	{
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x150, clockY, 0x27c, clockY,
		                 driver->framesSinceRaceEnded_forThisDriver + (timeOffsetFrames - AA_TIME_DISPLAY_LATE_FRAME), AA_TIME_DISPLAY_FLYOUT_FRAMES);
	}

	else
	{
		UI_Lerp2D_Linear(CTR_VECTOR_DATA(&pos), 0x218, clockY, 0x150, clockY, driver->framesSinceRaceEnded_forThisDriver, AA_TIME_DISPLAY_FLYIN_FRAMES);
	}

	UI_DrawRaceClock(pos.x, pos.y, UI_RACE_CLOCK_SHOW_RESULTS, driver);

	timeBoxRect.x = (pos.x - DecalFont_GetLineWidth(lngStrings[LNG_TOTAL], FONT_BIG)) + -6;
	timeBoxRect.y = (pos.y - timeBoxHeight) + 0xd;
	timeBoxRect.w = DecalFont_GetLineWidth(lngStrings[LNG_TOTAL], FONT_BIG) + 0x94;
	timeBoxRect.h = timeBoxHeight + 6;

	// Draw 2D Menu rectangle background
	RECTMENU_DrawInnerRect(&timeBoxRect, 4, GAME_TRACKER->backBuffer->otMem.uiOT);
	return;
}

struct MenuRow rows222[5] = {// Retry
                             {
                                 .stringIndex = LNG_RETRY,
                                 .rowOnPressUp = 0,
                                 .rowOnPressDown = 1,
                                 .rowOnPressLeft = 0,
                                 .rowOnPressRight = 0,
                             },
                             // Change Level
                             {
                                 .stringIndex = LNG_CHANGE_LEVEL,
                                 .rowOnPressUp = 0,
                                 .rowOnPressDown = 2,
                                 .rowOnPressLeft = 1,
                                 .rowOnPressRight = 1,
                             },
                             // Change Character
                             {
                                 .stringIndex = LNG_CHANGE_CHARACTER,
                                 .rowOnPressUp = 1,
                                 .rowOnPressDown = 3,
                                 .rowOnPressLeft = 2,
                                 .rowOnPressRight = 2,
                             },
                             // Quit
                             {
                                 .stringIndex = LNG_QUIT,
                                 .rowOnPressUp = 2,
                                 .rowOnPressDown = 3,
                                 .rowOnPressLeft = 3,
                                 .rowOnPressRight = 3,
                             },
                             // NULL, end of menu
                             {
                                 .stringIndex = RECTMENU_STRING_NONE,
                                 .rowOnPressUp = 0,
                                 .rowOnPressDown = 0,
                                 .rowOnPressLeft = 0,
                                 .rowOnPressRight = 0,
                             }};

struct RectMenu menu222 = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .posX_curr = 256,
    .posY_curr = 170,
    .unk1 = 0,
    .state = RECTMENU_STATE_SMALL_CENTERED,
    .rows = rows222,
    .funcPtr = UI_RaceEnd_MenuProc,
    .drawStyle = 4,
    // rest of variables all default zero
};

struct RectMenu menu222_2P = {
    .stringIndexTitle = RECTMENU_STRING_NONE,
    .posX_curr = 256,
    .posY_curr = 108,
    .unk1 = 0,
    .state = RECTMENU_STATE_SMALL_CENTERED,
    .rows = rows222,
    .funcPtr = UI_RaceEnd_MenuProc,
    .drawStyle = 4,
    // rest of variables all default zero
};
