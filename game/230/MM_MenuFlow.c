#include <common.h>
#include <platform/native_bench.h>
#include <stdlib.h>

extern struct MenuRow s_rowsMainMenuBasicConfig[];
extern struct MenuRow s_rowsMainMenuWithSBConfig[];

enum ExpandedArcadeRow
{
	EXPANDED_ARCADE_SINGLE,
	EXPANDED_ARCADE_CUP,
	EXPANDED_ARCADE_RELIC,
	EXPANDED_ARCADE_CTR,
	EXPANDED_ARCADE_CRYSTAL,
	EXPANDED_ARCADE_ROW_COUNT,
};

static struct MenuRow s_expandedArcadeRows[] = {
	{0x15e, 0, 1, 0, 0},
	{LNG_CUP, 0, 2, 1, 1},
	{LNG_RELIC_RACE, 1, 3, 2, 2},
	{LNG_CTR_CHALLENGE_TITLE, 2, 4, 3, 3},
	{LNG_EXPANDED_CRYSTAL_CHALLENGE, 3, 4, 4, 4},
	{.stringIndex = RECTMENU_STRING_NONE},
};

static struct RectMenu s_expandedArcadeMenu = {
	.stringIndexTitle = LNG_RACE_TYPE,
	.state = CENTER_ON_X,
	.rows = s_expandedArcadeRows,
	.funcPtr = MM_MenuProc_SingleCup,
};

#include "MM_NewLoad.c"
#include "chaos/MM_ChaosSession.c"

enum
{
	MM_MENU_ANIMATION_FAST_FRAMES_PER_UPDATE = 2,
	MM_MENU_ANIMATION_EXTRA_FAST_FRAMES_PER_UPDATE = 4,
};

// Transition frames advanced per update; 0 when menu transitions are instant.
static s32 MM_MenuAnimation_FramesPerUpdate(void)
{
	switch (g_config.menuAnimationSpeed)
	{
	case MENU_ANIMATION_SPEED_FAST:
		return MM_MENU_ANIMATION_FAST_FRAMES_PER_UPDATE;
	case MENU_ANIMATION_SPEED_EXTRA_FAST:
		return MM_MENU_ANIMATION_EXTRA_FAST_FRAMES_PER_UPDATE;
	case MENU_ANIMATION_SPEED_INSTANT:
		return 0;
	default:
		return 1;
	}
}

// Advances an entering transition toward its resting frame 0.
s32 MM_MenuAnimation_CountDown(s32 frame)
{
	s32 framesPerUpdate = MM_MenuAnimation_FramesPerUpdate();
	if (framesPerUpdate == 0 || frame <= framesPerUpdate) { return 0; }
	return frame - framesPerUpdate;
}

// Advances an exiting transition toward doneFrame + 1, the first frame past its end.
s32 MM_MenuAnimation_CountUp(s32 frame, s32 doneFrame)
{
	s32 framesPerUpdate = MM_MenuAnimation_FramesPerUpdate();
	s32 endFrame = doneFrame + 1;
	if (framesPerUpdate == 0 || frame + framesPerUpdate > endFrame) { return endFrame; }
	return frame + framesPerUpdate;
}

s32 MM_TransitionInOut(struct TransitionMeta *meta, s32 framesPassed, s32 numFrames)
{
	s16 negativeTransitionState;
	s16 allTransitionsDone;
	u16 transitionIndex;
	s32 transitionFrame;
	s16 start;
	s16 framesLeft;

	allTransitionsDone = 1;
	negativeTransitionState = 0;
	transitionIndex = 0;
	start = meta->headStart;
	transitionFrame = framesPassed;

	// last member of array is null-terminated with 0xFFFF
	for (/**/; start > -1; meta++, transitionIndex++, start = meta->headStart)
	{
		framesLeft = (s16)transitionFrame - start;

		// Frames can advance several at a time, so the swoosh fires once as the swoosh frame is crossed.
		if ((transitionIndex == 0) && (framesLeft >= MM_TRANSITION_SWISH_FRAME) &&
		    (framesLeft < MM_TRANSITION_SWISH_FRAME + MM_MenuAnimation_FramesPerUpdate()))
		{
			// Play "swoosh" sound for menu transition
			OtherFX_Play(HOWL_SFX_SWISH, 0);
		}

		if (framesLeft < 1)
		{
			allTransitionsDone = 0;
			meta->currX = 0;
			meta->currY = 0;
		}
		else if (framesLeft >= (s16)numFrames)
		{
			negativeTransitionState = 0;
			meta->currX = meta->distX;
			meta->currY = meta->distY;
		}
		else
		{
			allTransitionsDone = 0;
			negativeTransitionState = allTransitionsDone;
			meta->currX = framesLeft * meta->distX / (s16)numFrames;
			meta->currY = framesLeft * meta->distY / (s16)numFrames;
		}
	}
	return allTransitionsDone ? 1 : (negativeTransitionState ? -1 : 0);
}

void MM_MenuProc_Main(struct RectMenu *menu)
{
	register u32 timeTrialSetupTracker CTR_PSX_REGISTER("$3");
	register struct RectMenu *mainMenu CTR_PSX_REGISTER("$16");
	struct Title *titleObj;
	s16 choose;

	mainMenu = menu;
	if (mainMenu->funcState == RECTMENU_FUNC_STATE_UPDATE && sdata->ptrActiveMenu == mainMenu)
	{
		if (MM_ProfileMenu_OpenStartup(mainMenu)) { return; }
	}

	// if scrapbook is unlocked, change "rows" to extended array
	if ((MM_GAME_UNLOCKS[MEMCARD_BIT_WORD(GAME_UNLOCK_BIT_SCRAPBOOK)] & MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_SCRAPBOOK)) != 0)
	{
	  mainMenu->rows = &s_rowsMainMenuWithSBConfig[0];
	} else
	{
	  mainMenu->rows = &s_rowsMainMenuBasicConfig[0];
	}

	MM_ParseCheatCodes();
	MM_QuickRace_RequestStart(mainMenu);
	MM_ToggleRows_Difficulty();
	MM_ToggleRows_PlayerCount();

	// If you are at the highest hierarchy level of main menu
	if (mainMenu->funcState == RECTMENU_FUNC_STATE_UPDATE)
	{
		MM_Title_MenuUpdate();

		if (
		    // main menu, "title" exists, and timer >= 230
		    (MM_TITLE_MENU_STATE == TITLE_MENU_STATE_IN_MENU) && (MM_TITLE_OBJECT != NULL) && (TITLE_INTRO_TM_DRAW_MIN_FRAME < (s16)MM_TITLE_INTRO_FRAME))
		{
			DecalFont_DrawLineOT(GAME_LANGUAGE_STRINGS[LNG_TM], MM_TITLE_TM_X, MM_TITLE_TM_Y, FONT_SMALL, ORANGE,
			                     &GAME_TRACKER->backBuffer->otMem.uiOT[MM_TITLE_TM_OT_INDEX]);
		}

		if ((MM_MENU_MAIN.state & DRAW_NEXT_MENU_IN_HIERARCHY) == 0)
		{
			GAME_TRACKER->numPlyrNextGame = 1;

			// if button pressed, reset timer
			if (GAMEPADS->anyoneHeldCurr != 0)
			{
				GAME_TRACKER->demoCountdownTimer = TITLE_DEMO_IDLE_FRAMES;
			}

			// if no buttons pressed, check demo mode
			else
			{
				// An unattended benchmark does not wait for the idle timeout
				if (NativeBench_Active() && MM_TITLE_MENU_STATE == TITLE_MENU_STATE_IN_MENU)
				{
					GAME_TRACKER->demoCountdownTimer = 0;
				}
				else
				{
					GAME_TRACKER->demoCountdownTimer--;
				}

				// If time runs out
				if (GAME_TRACKER->demoCountdownTimer < 1)
				{
					// Transition out of main menu
					MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;

					// Go to a cutscene of some kind, either the Oxide intro
					// or a demo-mode race.
					MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_DEMO;
				}
			}
		}
	}

	MM_Title_Init();

	// if drawing ptrNextBox_InHierarchy
	if ((mainMenu->state & DRAW_NEXT_MENU_IN_HIERARCHY) != 0)
	{
		MM_TITLE_INTRO_FRAME = TITLE_INTRO_SKIP_FRAME;
	}

	// if funcPtr is null
	if ((mainMenu->state & EXECUTE_FUNCPTR) == 0)
	{
		return;
	}

	titleObj = MM_TITLE_OBJECT;

	// if "title" object exists
	if (titleObj != NULL)
	{
		// CameraPosOffset X
		titleObj->cameraPosOffset.x = 0;
	}

	// if you are at highest level of menu hierarchy
	if (mainMenu->funcState != RECTMENU_FUNC_STATE_INPUT)
	{
		// leave the function
		return;
	}

	// If you are here, then you must not be
	// at the highest level of menu hierarchy

	// if row is negative, do nothing
	if (mainMenu->rowSelected < 0)
	{
		return;
	}
	// clear flags from game mode
	CustomCupRace_Clear(&sdata->customCupRace);
	sdata->chaosSessionNextMenu = NULL;
	GAME_TRACKER->gameMode1 &= ~(BATTLE_MODE | ADVENTURE_MODE | TIME_TRIAL | ADVENTURE_ARENA | ARCADE_MODE | ADVENTURE_CUP | RELIC_RACE | CRYSTAL_CHALLENGE);

	// clear more game mode flags
	GAME_TRACKER->gameMode2 &= ~(CUP_ANY_KIND | TOKEN_RACE);

	mainMenu->state |= ONLY_DRAW_TITLE;

	// Default to 3,
	// this intentionally disables the 1-lap cheat
	// in Time Trial and Adventure, DONT change it
	GAME_TRACKER->numLaps = MM_DEFAULT_LAP_COUNT;

	// get LNG index of row selected
	choose = mainMenu->rows[mainMenu->rowSelected].stringIndex;

	switch (choose)
	{
	// Adventure Mode
	case LNG_ADVENTURE:
	{
		struct GameTracker *adventureTracker;

		adventureTracker = GAME_TRACKER;

		// Turn on Adventure Mode
		adventureTracker->gameMode1 |= ADVENTURE_MODE;

		// menu for new/load
		mainMenu->ptrNextBox_InHierarchy = &MM_MENU_ADVENTURE;
		mainMenu->state |= DRAW_NEXT_MENU_IN_HIERARCHY;

		// Turn off item cheats
		adventureTracker->gameMode2 &= ~CHEAT_WUMPA;
		adventureTracker->gameMode2 &= ~CHEAT_TURBO;
		adventureTracker->gameMode2 &= ~CHEAT_MASK;
		adventureTracker->gameMode2 &= ~CHEAT_ENGINE;
		adventureTracker->gameMode2 &= ~CHEAT_BOMBS;
		return;
	}

	// Time Trial
	case LNG_TIME_TRIAL:
		timeTrialSetupTracker = (u32)GAME_TRACKER;
		{
			// Leave main menu hierarchy
			MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;

			// Leave through the normal character-select flow.
			MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_CHARACTER_SELECT;

			// set game mode to Time Trial Mode
			((struct GameTracker *)timeTrialSetupTracker)->numPlyrNextGame = 1;
			((struct GameTracker *)timeTrialSetupTracker)->gameMode1 |= TIME_TRIAL;
			GAME_TRACKER->gameMode2 &= ~CHEAT_WUMPA;
			GAME_TRACKER->gameMode2 &= ~CHEAT_TURBO;
			GAME_TRACKER->gameMode2 &= ~CHEAT_MASK;
			GAME_TRACKER->gameMode2 &= ~CHEAT_ENGINE;
			GAME_TRACKER->gameMode2 &= ~CHEAT_BOMBS;

			return;
		}

	// Arcade Mode
	case LNG_ARCADE:
	{
		// DONT change, should only work in Arcade, and VS
		if ((GAME_TRACKER->gameMode2 & CHEAT_ONELAP) != 0)
		{
			GAME_TRACKER->numLaps = MM_ONE_LAP_CHEAT_COUNT;
		}

		// set game mode to Arcade Mode
		GAME_TRACKER->gameMode1 |= ARCADE_MODE;
		struct RectMenu *raceTypeMenu = g_config.expandedModes ? &s_expandedArcadeMenu : &MM_MENU_RACE_TYPE;
		raceTypeMenu->rowSelected = 0;
		raceTypeMenu->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
		raceTypeMenu->ptrNextBox_InHierarchy = NULL;

		// set next menu
		MM_Menu_Attach(mainMenu, raceTypeMenu);
		return;
	}

	// Versus
	case LNG_VS:
	{
		// DONT change, should only work in Arcade, and VS
		if ((GAME_TRACKER->gameMode2 & CHEAT_ONELAP) != 0)
		{
			GAME_TRACKER->numLaps = MM_ONE_LAP_CHEAT_COUNT;
		}

		// next menu is choosing single+cup
		MM_Menu_Attach(mainMenu, &MM_MENU_RACE_TYPE);
		return;
	}

	// Battle
	case LNG_BATTLE:
	{
		MM_CHARACTER_SELECT_TRANSITION_STATE = EXITING_MENU;

		// set game mode to Battle Mode
		GAME_TRACKER->gameMode1 |= BATTLE_MODE;

		// set next menu to 2P,3P,4P
		MM_Menu_Attach(mainMenu, &MM_MENU_PLAYERS_2P3P4P);
		return;
	}
		CTR_PSX_CLOBBER("$7");

	// High Score
	case LNG_HIGH_SCORE:
		// Leave main menu hierarchy
		MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;

		// Set next stage to high score menu
		MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_HIGH_SCORE;
		return;

	// Scrapbook
	case LNG_SCRAPBOOK:
		// Leave main menu hierarchy
		MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;

		// Set next stage to Scrapbook
		MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_SCRAPBOOK;
		return;

	case LNG_OPTIONS:
		MM_ConfigMenu_Open(mainMenu, CONFIG_MENU_MAIN);
		return;

	case LNG_QUIT:
		mainMenu->ptrNextBox_InHierarchy = &D230.menuQuitConfirm;
		mainMenu->state |= DRAW_NEXT_MENU_IN_HIERARCHY;
		return;

	default:
		return;
	}
}

void MM_MenuProc_QuitConfirm(struct RectMenu *menu)
{
	if (menu->rowSelected < 0)
	{
		MM_Menu_Detach(menu);
		return;
	}
	// Called every frame from RECTMENU_ProcessState with funcState=1;
	// only act on actual button presses (funcState=0 from ProcessInput).
	if (menu->funcState != 0)
		return;

	if (menu->rowSelected == 0) // YES
		exit(0);
	// NO - go back
	MM_Menu_Detach(menu);
}

void MM_ToggleRows_PlayerCount(void)
{
	struct MenuRow *row;
	s16 rowIndex;
	s16 selectablePlayerCountRows = MM_PLAYER_1P2P_SELECTABLE_ROWS;
	const b32 adventurePlayerCountSelection = (GAME_TRACKER->gameMode1 & ADVENTURE_MODE) != 0 && g_config.expandedAdventureOptions;
	const b32 extraArcadePlayerCountSelection = (GAME_TRACKER->gameMode1 & ARCADE_MODE) != 0 &&
	    ((GAME_TRACKER->gameMode1 & (RELIC_RACE | CRYSTAL_CHALLENGE)) != 0 || (GAME_TRACKER->gameMode2 & TOKEN_RACE) != 0);
	struct MenuRow *playerCountRows = MM_ROWS_PLAYERS_1P2P;

	if (g_config.extendedMultiplayer && !adventurePlayerCountSelection && !extraArcadePlayerCountSelection)
	{
		playerCountRows = MM_ROWS_PLAYERS_1P2P3P4P;
		selectablePlayerCountRows = MM_PLAYER_1P2P3P4P_SELECTABLE_ROWS;
	}

	MM_MENU_PLAYERS_1P2P.rows = playerCountRows;

	// Keep the highlight on a row that still exists when the list shrinks.
	if (MM_MENU_PLAYERS_1P2P.rowSelected >= selectablePlayerCountRows)
	{
		MM_MENU_PLAYERS_1P2P.rowSelected = selectablePlayerCountRows - 1;
	}

	for (rowIndex = 0; rowIndex < selectablePlayerCountRows; rowIndex++)
	{
		row = &playerCountRows[rowIndex];

		// unlock row
		row->stringIndex &= MENU_ROW_LNG_MASK;

		if ((s16)MainFrame_HaveAllPads(rowIndex + 1) == 0)
		{
			// lock row
			row->stringIndex |= MENU_ROW_LOCKED;
		}
	}

	for (rowIndex = 0; rowIndex < MM_PLAYER_2P3P4P_SELECTABLE_ROWS; rowIndex++)
	{
		row = &MM_ROWS_PLAYERS_2P3P4P[rowIndex];

		// unlock row
		row->stringIndex &= MENU_ROW_LNG_MASK;

		if ((s16)MainFrame_HaveAllPads(rowIndex + 2) == 0)
		{
			// lock row
			row->stringIndex |= MENU_ROW_LOCKED;
		}
	}
}

void MM_MenuProc_1p2p(struct RectMenu *menu)
{
	s16 selectableRowCount = 0;

	const s16 row = menu->rowSelected;

	// if uninitialized
	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	while (menu->rows[selectableRowCount].stringIndex != RECTMENU_STRING_NONE)
	{
		selectableRowCount++;
	}

	if (row >= selectableRowCount)
	{
		return;
	}

	// row N is (N+1)P
	GAME_TRACKER->numPlyrNextGame = row + 1;

	// The same screen is reached from the main menu, where it leads to the
	// difficulty box, and from the new-file chain, where answering it just moves
	// to the next step.
	if (MM_NewLoad_InChain())
	{
		MM_NewLoad_Advance(menu);
		return;
	}

	// go to difficulty box
	MM_ChaosSession_Begin(menu, &MM_MENU_DIFFICULTY);
	return;

UNINITIALIZED:
	if (MM_NewLoad_InChain())
	{
		// "Previous" from a step of the new-file chain, which is the screen before
		// it,  not the new/load menu it came off.
		MM_NewLoad_Retreat(menu);
	}
	else
	{
		MM_Menu_Detach(menu);
	}

	GAME_TRACKER->numPlyrNextGame = 1;

	MM_CHARACTER_SELECT_TRANSITION_STATE = ENTERING_MENU;
	return;
}

void MM_MenuProc_2p3p4p(struct RectMenu *menu)
{
	register struct RectMenu *menuOwner CTR_PSX_REGISTER("$4") = menu;
	struct RectMenu *selectedMenu;
	s16 row;

	selectedMenu = menu;
	row = selectedMenu->rowSelected;

	// if uninitialized
	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	// row is 0, 1, 2
	if (row >= MM_PLAYER_2P3P4P_SELECTABLE_ROWS)
	{
		return;
	}

	// row 0 is 2P, row 1 is 3P, row 2 is 4P
	GAME_TRACKER->numPlyrNextGame = selectedMenu->rowSelected + 2;

	MM_ChaosSession_Begin(selectedMenu, NULL);
	return;

UNINITIALIZED:
	menuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);

	GAME_TRACKER->numPlyrNextGame = 1;

	MM_CHARACTER_SELECT_TRANSITION_STATE = ENTERING_MENU;
	return;
}

void MM_ToggleRows_Difficulty(void)
{
	if (sdata->newLoad.step != NEWLOAD_STEP_NONE)
	{
		return;
	}
	struct RectMenu *difficultyMenu;
	s16 *firstUnlockBits;
	struct GameProgress *progress;
	struct GameTracker *gGT;
	b16 shouldCheckNextTrack;
	b16 finalUnlockState;
	s16 difficultyIndex;
	s16 trackIndex;
	s16 *firstUnlockBit;
	s16 *innerFirstUnlockBit;
	s16 *firstUnlockBitCopy;
	struct MenuRow *difficultyRow;
	u32 *unlockWord;
	s32 unlockBit;
	u32 isUnlocked;
	s32 lngIndex;
	s32 signedDifficultyIndex;
	s32 stringIndexOffset;

	difficultyMenu = &MM_MENU_DIFFICULTY;
	difficultyIndex = 0;
	firstUnlockBits = MM_CUP_DIFFICULTY_FIRST_UNLOCK_BIT;
	progress = &GAME_PROGRESS;
	gGT = GAME_TRACKER;

	// check 3 modes (easy, medium, hard)
	for (/**/; difficultyIndex < MM_DIFFICULTY_COUNT; difficultyIndex++)
	{
		firstUnlockBit = (s16 *)((u32)(difficultyIndex * sizeof(*firstUnlockBits)) + (u32)firstUnlockBits);
		firstUnlockBitCopy = firstUnlockBit;

		// if negative (for EASY row), skip
		if (*firstUnlockBit < 0)
		{
			continue;
		}

		// assume unlocked
		shouldCheckNextTrack = 1;
		trackIndex = 0;
		innerFirstUnlockBit = firstUnlockBitCopy;

		// check 4 bits starting at bitIndex,
		// one for each track in cup
		for (/**/; trackIndex < MM_CUP_TRACK_COUNT; trackIndex++, shouldCheckNextTrack = (b16)isUnlocked)
		{
			isUnlocked = 0;

			// if not determined locked
			if (shouldCheckNextTrack)
			{
				unlockBit = (s32)*innerFirstUnlockBit + trackIndex;

				// check what is unlocked
				unlockWord = (u32 *)((u32)((unlockBit >> 5) * sizeof(*unlockWord)) + (u32)progress);
				isUnlocked = (unlockWord[1] >> (unlockBit & 0x1f)) & 1;
			}
		}

		// get current value of lng index,
		// for easy, medium, hard
		signedDifficultyIndex = (s16)difficultyIndex;
		CTR_PSX_KEEP_VALUE(signedDifficultyIndex);
		stringIndexOffset = signedDifficultyIndex * sizeof(s16);
		{
			register s16 *stringIndices CTR_PSX_REGISTER("$2");

			CTR_PSX_LOAD_SYMBOL_PAGE_AFTER(stringIndices, MM_CUP_DIFFICULTY_STRING_INDEX_ASM_NAME, stringIndexOffset);
			CTR_PSX_ADD_SYMBOL_LOW(stringIndices, stringIndices, MM_CUP_DIFFICULTY_STRING_INDEX_ASM_NAME, MM_CUP_DIFFICULTY_STRING_INDEX);
			lngIndex = *(s16 *)((u32)stringIndexOffset + (u32)stringIndices);
		}
		difficultyRow = (struct MenuRow *)((u32)(signedDifficultyIndex * sizeof(*difficultyRow)) + (u32)difficultyMenu->rows);
		finalUnlockState = shouldCheckNextTrack;
		isUnlocked = 0;

		if (
		// if locked
		    ((u32)(u16)finalUnlockState == isUnlocked) &&
		    !g_config.unlockCupDifficulties &&

		    // If you're in Arcade mode
		    ((gGT->gameMode1 & ARCADE_MODE) != isUnlocked) &&

		    // if you are in Arcade or VS cup
		    ((gGT->gameMode2 & CUP_ANY_KIND) != isUnlocked))
		{
			// use high bits for "LOCKED"
			lngIndex |= MENU_ROW_LOCKED;
		}

		// save new value
		difficultyRow->stringIndex = lngIndex;
	}

	// Extra cup levels share Hard's unlock requirement and completion rewards.
	struct MenuRow *rows = difficultyMenu->rows;
	rows[2].rowOnPressDown = g_config.extraDifficultyLevels ? 3 : 2;
	if (g_config.extraDifficultyLevels)
	{
		// Five large rows overflow the title menu; keep its title consistent
		// with the other boxes while using compact rows.
		difficultyMenu->state |= USE_SMALL_FONT | BIG_TEXT_IN_TITLE;
		s16 locked = rows[2].stringIndex & MENU_ROW_LOCKED;
		rows[3] = (struct MenuRow){LNG_EXPANDED_SUPER_HARD | locked, 2, 4, 3, 3};
		rows[4] = (struct MenuRow){LNG_EXPANDED_ULTRA_HARD | locked, 3, 4, 4, 4};
		rows[5] = (struct MenuRow){.stringIndex = RECTMENU_STRING_NONE};
	}
	else
	{
		difficultyMenu->state &= ~(USE_SMALL_FONT | BIG_TEXT_IN_TITLE);
		rows[3] = (struct MenuRow){.stringIndex = RECTMENU_STRING_NONE};
	}
}
void MM_MenuProc_Difficulty(struct RectMenu *menu)
{
	if (sdata->newLoad.step == NEWLOAD_STEP_DIFFICULTY)
	{
		MM_MenuProc_AdvDifficulty(menu);
		return;
	}
	register struct RectMenu *menuOwner CTR_PSX_REGISTER("$4") = menu;
	struct RectMenu *selectedMenu;
	s16 row;

	selectedMenu = menu;
	row = selectedMenu->rowSelected;

	// if uninitialized
	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	// if you are on a valid row
	if (row >= (g_config.extraDifficultyLevels ? MM_EXTRA_DIFFICULTY_COUNT : MM_DIFFICULTY_COUNT))
	{
		return;
	}

	// set difficulty to value, from array of fixed difficulty values
	if (row < MM_DIFFICULTY_COUNT)
	{
		GAME_TRACKER->arcadeDifficulty = MM_CUP_DIFFICULTY_SPEED[row];
	}
	else
	{
		// Ultra Hard's coefficient follows CTR Archipelago's AI difficulty preset.
		static const int extraDifficulty[] = {ARCADE_DIFFICULTY_SUPER_HARD, ARCADE_DIFFICULTY_ULTRA_HARD};
		GAME_TRACKER->arcadeDifficulty = extraDifficulty[row - MM_DIFFICULTY_COUNT];
	}

	MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;
	MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_CHARACTER_SELECT;

	selectedMenu->state |= ONLY_DRAW_TITLE;
	return;

UNINITIALIZED:
	menuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
	return;
}

void MM_MenuProc_SingleCup(struct RectMenu *menu)
{
	s16 row;

	row = menu->rowSelected;

	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	b32 expanded = menu == &s_expandedArcadeMenu;
	if (row >= (expanded ? EXPANDED_ARCADE_ROW_COUNT : MM_RACE_TYPE_SELECTABLE_ROWS))
	{
		return;
	}

	// disable Cup mode
	GAME_TRACKER->gameMode2 &= ~(CUP_ANY_KIND | TOKEN_RACE);
	GAME_TRACKER->gameMode1 &= ~(RELIC_RACE | CRYSTAL_CHALLENGE);

	// if you choose cup mode
	if (row == EXPANDED_ARCADE_CUP)
	{
		// enable cup mode
		GAME_TRACKER->gameMode2 |= CUP_ANY_KIND;
	}
	if (expanded && row >= EXPANDED_ARCADE_RELIC)
	{
		switch (row)
		{
		case EXPANDED_ARCADE_RELIC:
			GAME_TRACKER->gameMode1 |= RELIC_RACE;
			break;
		case EXPANDED_ARCADE_CTR:
			GAME_TRACKER->gameMode2 |= TOKEN_RACE;
			break;
		case EXPANDED_ARCADE_CRYSTAL:
			GAME_TRACKER->gameMode1 |= CRYSTAL_CHALLENGE;
			break;
		}
		GAME_TRACKER->numLaps = MM_DEFAULT_LAP_COUNT;
	}

	menu->state |= ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY;

	// if mode is Arcade
	if ((GAME_TRACKER->gameMode1 & ARCADE_MODE) != 0)
	{
		// set next menu to 1P+2P select
		menu->ptrNextBox_InHierarchy = &MM_MENU_PLAYERS_1P2P;
		MM_CHARACTER_SELECT_TRANSITION_STATE = IN_MENU;
		return;
	}

	// if mode is VS

	// set next menu to 2P+3P+4P (vs or battle)
	menu->ptrNextBox_InHierarchy = &MM_MENU_PLAYERS_2P3P4P;
	MM_CHARACTER_SELECT_TRANSITION_STATE = EXITING_MENU;
	return;

UNINITIALIZED:
	MM_Menu_Detach(menu);
}

void MM_MenuProc_NewLoad(struct RectMenu *menu)
{
	// row number
	s16 row;

	row = menu->rowSelected;

	switch (row)
	{
	case 0:
		// "New" enters the chain; the chain decides which screens are actually
		// in it, from the options.
		MM_NewLoad_Begin(menu);
		return;

	case 1:
		// MM_Title transitioning out
		MM_TITLE_MENU_STATE = TITLE_MENU_STATE_EXITING;

		// Load was chosen
		MM_DESIRED_MENU_INDEX = MM_EXIT_ROUTE_ADV_LOAD;

		// Loading a save is not the new-file chain, so nothing must send character
		// select back to a step of it.
		sdata->newLoad.previousMenu = NULL;

		menu->state |= ONLY_DRAW_TITLE;
		return;

	case -1:
		menu->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
		return;

	default:
		return;
	}
}

struct RectMenu *MM_AdvNewLoad_GetMenuPtr(void)
{
	// menu for new/load
	return &MM_MENU_ADVENTURE;
}

void MM_ResetAllMenus(void)
{
	u16 menuIndex;
	for (menuIndex = 0; menuIndex < MM_MENU_RESET_COUNT; menuIndex++)
	{
		struct RectMenu *menu = MM_MENU_POINTERS[(s16)menuIndex];

		// NOTE(aalhendi): Retail resets one menu per array slot; native walks
		// chained menus because overlay 230 data is not reloaded.
		do
		{
			struct RectMenu *next = menu->ptrNextBox_InHierarchy;

			menu->state |= RECTMENU_CLOSE_TRANSIENT;
			menu->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
			menu->ptrNextBox_InHierarchy = 0;
			menu->ptrPrevBox_InHierarchy = 0;

			menu = next;
		} while (menu != 0);
	}

	// unused
	sdata_static.framesRemainingInMenu = MM_MENU_RESET_DONE_FRAMES;
}

void MM_JumpTo_Title_Returning(void)
{
	// return to main menu from another menu
	MM_TITLE_MENU_STATE = TITLE_MENU_STATE_RETURNING;

	// return to main menu
	MM_DESIRED_MENU = &MM_MENU_MAIN;

	MM_TITLE_MENU_TRANSITION_FRAME = MM_TITLE_TRANSITION_DURATION;
}

void MM_JumpTo_Title_FirstTime(void)
{
	register struct GameTracker *gGT CTR_PSX_REGISTER("$4");
	register struct RectMenu *mainMenu CTR_PSX_REGISTER("$5");

	MM_ResetAllMenus();

	MainStats_ClearBattleVS();

	// open Main Menu for the first time
	mainMenu = &MM_MENU_MAIN;
	MM_ACTIVE_MENU = mainMenu;

	MM_TITLE_INTRO_FRAME = 0;
	gGT = GAME_TRACKER;

	// first time in main menu
	// (play crash trophy anim)
	MM_TITLE_MENU_STATE = TITLE_MENU_STATE_INTRO;

	// reset countdown clock for battle or crystal challenge
	gGT->originalEventTime = TITLE_INITIAL_EVENT_TIME;

	mainMenu->state &= ~(EXECUTE_FUNCPTR | ONLY_DRAW_TITLE);
	mainMenu->state |= DISABLE_INPUT_ALLOW_FUNCPTRS;

	// distance to screen (perspective)
	gGT->pushBuffer[0].distanceToScreen_PREV = TITLE_DEFAULT_DISTANCE_TO_SCREEN;
	gGT->pushBuffer[0].distanceToScreen_CURR = TITLE_DEFAULT_DISTANCE_TO_SCREEN;
	gGT->gameMode1 &= ~(TIME_TRIAL);
}

void MM_JumpTo_BattleSetup(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// Go to battle setup
	menu = &MM_MENU_BATTLE_WEAPONS;
	MM_ACTIVE_MENU = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Battle_Init();
}

void MM_JumpTo_TrackSelect(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// return to track selection
	menu = &MM_MENU_TRACK_SELECT;
	MM_ACTIVE_MENU = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_TrackSelect_Init();
}

void MM_JumpTo_Characters(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// return to character selection
	menu = &MM_MENU_CHARACTER_SELECT;
	MM_ACTIVE_MENU = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Characters_RestoreIDs();
}

void MM_JumpTo_Scrapbook(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// go to scrapbook
	menu = &MM_MENU_SCRAPBOOK;
	MM_ACTIVE_MENU = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Scrapbook_Init();
}
