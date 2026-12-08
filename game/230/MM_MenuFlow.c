#include <common.h>

static struct MenuRow mm_rowsMainBasic[7] CTR_PSX_MATCH_SECTION(".data.mm_rowsMainBasic") = {
    {0x4C, 0, 1, 0, 0}, {0x4D, 0, 2, 1, 1}, {0x4E, 1, 3, 2, 2}, {0x4F, 2, 4, 3, 3}, {0x50, 3, 5, 4, 4}, {0x51, 4, 5, 5, 5}, {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct MenuRow mm_rowsMainWithScrapbook[8] CTR_PSX_MATCH_SECTION(".data.mm_rowsMainWithScrapbook") = {
    {0x4C, 0, 1, 0, 0}, {0x4D, 0, 2, 1, 1}, {0x4E, 1, 3, 2, 2},  {0x4F, 2, 4, 3, 3},
    {0x50, 3, 5, 4, 4}, {0x51, 4, 6, 5, 5}, {0x234, 5, 6, 6, 6}, {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuMain CTR_PSX_MATCH_SECTION(".data.mm_menuMain") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .posX_curr = 0x180,
    .posY_curr = 0x6c,

    .state = EXECUTE_FUNCPTR | CENTER_ON_COORDS,
    .rows = &mm_rowsMainBasic[0],
    .funcPtr = MM_MenuProc_Main,

};
struct MenuRow mm_rowsPlayers1P2P[MM_PLAYER_1P2P_SELECTABLE_ROWS + 1] CTR_PSX_MATCH_SECTION(".data.mm_rowsPlayers1P2P") = {
    {0x54, 0, 1, 0, 0},
    {0x55, 0, 1, 1, 1},
    {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuPlayers1P2P CTR_PSX_MATCH_SECTION(".data.mm_menuPlayers1P2P") = {
    .stringIndexTitle = LNG_PLAYERS,

    .state = CENTER_ON_X,
    .rows = &mm_rowsPlayers1P2P[0],
    .funcPtr = MM_MenuProc_1p2p,
};
struct MenuRow mm_rowsPlayers2P3P4P[MM_PLAYER_2P3P4P_SELECTABLE_ROWS + 1] CTR_PSX_MATCH_SECTION(".data.mm_rowsPlayers2P3P4P") = {
    {0x55, 0, 1, 0, 0},
    {0x56, 0, 2, 1, 1},
    {0x57, 1, 2, 2, 2},
    {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuPlayers2P3P4P CTR_PSX_MATCH_SECTION(".data.mm_menuPlayers2P3P4P") = {
    .stringIndexTitle = LNG_PLAYERS,

    .state = CENTER_ON_X,
    .rows = &mm_rowsPlayers2P3P4P[0],
    .funcPtr = MM_MenuProc_2p3p4p,
};
struct MenuRow mm_rowsDifficulty[4] CTR_PSX_MATCH_SECTION(".data.mm_rowsDifficulty") = {
    {0x15A, 0, 1, 0, 0},
    {0x15B, 0, 2, 1, 1},
    {0x15C, 1, 2, 2, 2},
    {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuDifficulty CTR_PSX_MATCH_SECTION(".data.mm_menuDifficulty") = {
    .stringIndexTitle = LNG_DIFFICULTY,

    .state = CENTER_ON_X,
    .rows = &mm_rowsDifficulty[0],
    .funcPtr = MM_MenuProc_Difficulty,
};
static struct MenuRow mm_rowsRaceType[3] CTR_PSX_MATCH_SECTION(".data.mm_rowsRaceType") = {
    {0x15E, 0, 1, 0, 0},
    {0x15F, 0, 1, 1, 1},
    {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuRaceType CTR_PSX_MATCH_SECTION(".data.mm_menuRaceType") = {
    .stringIndexTitle = LNG_RACE_TYPE,

    .state = CENTER_ON_X,
    .rows = &mm_rowsRaceType[0],
    .funcPtr = MM_MenuProc_SingleCup,
};
static struct MenuRow mm_rowsAdventure[3] CTR_PSX_MATCH_SECTION(".data.mm_rowsAdventure") = {
    {0x8d, 0, 1, 0, 0},
    {0x8e, 0, 1, 1, 1},
    {RECTMENU_STRING_NONE, 0, 0, 0, 0},
};
struct RectMenu mm_menuAdventure CTR_PSX_MATCH_SECTION(".data.mm_menuAdventure") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = CENTER_ON_X,
    .rows = &mm_rowsAdventure[0],
    .funcPtr = MM_MenuProc_NewLoad,
};
struct RectMenu mm_menuCharacterSelect CTR_PSX_MATCH_SECTION(".data.mm_menuCharacterSelect") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_Characters_MenuProc,
};
struct RectMenu mm_menuTrackSelect CTR_PSX_MATCH_SECTION(".data.mm_menuTrackSelect") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_TrackSelect_MenuProc,
};
static struct MenuRow mm_rowsCupSelect[5] CTR_PSX_MATCH_SECTION(".data.mm_rowsCupSelect") = {
    {0, 0, 2, 0, 1}, {0, 1, 3, 0, 1}, {0, 0, 2, 2, 3}, {0, 1, 3, 2, 3}, {RECTMENU_STRING_NONE, 0, 0, 0, 0}};
struct RectMenu mm_menuCupSelect CTR_PSX_MATCH_SECTION(".data.mm_menuCupSelect") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = INVISIBLE | EXECUTE_FUNCPTR,
    .rows = &mm_rowsCupSelect[0],
    .funcPtr = MM_CupSelect_MenuProc,
};
struct RectMenu mm_menuBattleWeapons CTR_PSX_MATCH_SECTION(".data.mm_menuBattleWeapons") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_Battle_MenuProc,
};
struct RectMenu mm_menuHighScores CTR_PSX_MATCH_SECTION(".data.mm_menuHighScores") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_HighScore_MenuProc,
};
struct RectMenu mm_menuScrapbook CTR_PSX_MATCH_SECTION(".data.mm_menuScrapbook") = {
    .stringIndexTitle = RECTMENU_STRING_NONE,

    .state = DISABLE_INPUT_ALLOW_FUNCPTRS,
    .funcPtr = MM_Scrapbook_PlayMovie,
};
static struct RectMenu *mm_menuPointers[MM_MENU_RESET_COUNT] CTR_PSX_MATCH_SECTION(".data.mm_menuPointers") = {
    &mm_menuMain,        &mm_menuPlayers1P2P, &mm_menuPlayers2P3P4P, &mm_menuAdventure, &mm_menuCharacterSelect,
    &mm_menuTrackSelect, &mm_menuCupSelect,   &mm_menuBattleWeapons, &mm_menuHighScores};
static s16 mm_cupDifficultyFirstUnlockBit[4] CTR_PSX_MATCH_SECTION(".data.mm_cupDifficultyFirstUnlockBit") = {-1, 0xC, 0x10, 0};
s16 mm_cupDifficultyStringIndex[4] CTR_PSX_MATCH_SECTION(".data.mm_cupDifficultyStringIndex") = {0x15A, 0x15B, 0x15C, 0};
static s16 mm_cupDifficultySpeed[4] CTR_PSX_MATCH_SECTION(".data.mm_cupDifficultySpeed") = {0x50, 0xA0, 0xF0, 0};
s16 mm_cupTransitionState CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = ENTERING_MENU;
s16 mm_cupTransitionStartAfterExit CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = 0;
s16 mm_cupTransitionFrame CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = 0;
s16 mm_battleTransitionState CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = ENTERING_MENU;
s16 mm_battleTransitionStartAfterExit CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = 0;
s16 mm_battleTransitionFrame CTR_PSX_MATCH_SECTION(".data.mm_cup_battle_state") = 0;
s16 mm_desiredMenuIndex CTR_PSX_MATCH_SECTION(".data.mm_desiredMenuIndex") = MM_EXIT_ROUTE_ADV_NEW;
s16 mm_characterSelectTransitionState CTR_PSX_MATCH_SECTION(".data.mm_characterSelectTransitionState") = ENTERING_MENU;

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

		if ((framesLeft == MM_TRANSITION_SWISH_FRAME) && (transitionIndex == 0))
		{
			// Play "swoosh" sound for menu transition
			OtherFX_Play(MM_TRANSITION_SWISH_SFX, 0);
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

	// if scrapbook is unlocked, change "rows" to extended array
	if ((gameSave.progress.unlocks[MEMCARD_BIT_WORD(GAME_UNLOCK_BIT_SCRAPBOOK)] & MEMCARD_BIT_MASK(GAME_UNLOCK_BIT_SCRAPBOOK)) != 0)
	{
		mm_menuMain.rows = mm_rowsMainWithScrapbook;
	}

	MM_ParseCheatCodes();
	MM_ToggleRows_Difficulty();
	MM_ToggleRows_PlayerCount();

	// If you are at the highest hierarchy level of main menu
	if (mainMenu->funcState == RECTMENU_FUNC_STATE_UPDATE)
	{
		MM_Title_MenuUpdate();

		if (
		    // main menu, "title" exists, and timer >= 230
		    (mm_titleMenuState == TITLE_MENU_STATE_IN_MENU) && (mm_titleObject != NULL) && (TITLE_INTRO_TM_DRAW_MIN_FRAME < (s16)mm_titleIntroFrame))
		{
			DecalFont_DrawLineOT(lngStrings[LNG_TM], MM_TITLE_TM_X, MM_TITLE_TM_Y, FONT_SMALL, ORANGE,
			                     &GAME_TRACKER->backBuffer->otMem.uiOT[MM_TITLE_TM_OT_INDEX]);
		}

		if ((mm_menuMain.state & DRAW_NEXT_MENU_IN_HIERARCHY) == 0)
		{
			GAME_TRACKER->numPlyrNextGame = 1;

			// if button pressed, reset timer
			if (g_gamepadsPtr->anyoneHeldCurr != 0)
			{
				GAME_TRACKER->demoCountdownTimer = TITLE_DEMO_IDLE_FRAMES;
			}

			// if no buttons pressed, check demo mode
			else
			{
				GAME_TRACKER->demoCountdownTimer--;

				// If time runs out
				if (GAME_TRACKER->demoCountdownTimer < 1)
				{
					// Transition out of main menu
					mm_titleMenuState = TITLE_MENU_STATE_EXITING;

					// Go to a cutscene of some kind, either the Oxide intro
					// or a demo-mode race.
					mm_desiredMenuIndex = MM_EXIT_ROUTE_DEMO;
				}
			}
		}
	}

	MM_Title_Init();

	// if drawing ptrNextBox_InHierarchy
	if ((mainMenu->state & DRAW_NEXT_MENU_IN_HIERARCHY) != 0)
	{
		mm_titleIntroFrame = TITLE_INTRO_SKIP_FRAME;
	}

	// if funcPtr is null
	if ((mainMenu->state & EXECUTE_FUNCPTR) == 0)
	{
		return;
	}

	titleObj = mm_titleObject;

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
	GAME_TRACKER->gameMode1 &= ~(BATTLE_MODE | ADVENTURE_MODE | TIME_TRIAL | ADVENTURE_ARENA | ARCADE_MODE | ADVENTURE_CUP);

	// clear more game mode flags
	GAME_TRACKER->gameMode2 &= ~(CUP_ANY_KIND);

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
		mainMenu->ptrNextBox_InHierarchy = &mm_menuAdventure;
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
			mm_titleMenuState = TITLE_MENU_STATE_EXITING;

			// Leave through the normal character-select flow.
			mm_desiredMenuIndex = MM_EXIT_ROUTE_CHARACTER_SELECT;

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

		// set next menu
		mainMenu->ptrNextBox_InHierarchy = &mm_menuRaceType;
		mainMenu->state |= DRAW_NEXT_MENU_IN_HIERARCHY;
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
		mainMenu->ptrNextBox_InHierarchy = &mm_menuRaceType;
		mainMenu->state |= DRAW_NEXT_MENU_IN_HIERARCHY;
		return;
	}

	// Battle
	case LNG_BATTLE:
	{
		mm_characterSelectTransitionState = EXITING_MENU;

		// set game mode to Battle Mode
		GAME_TRACKER->gameMode1 |= BATTLE_MODE;

		// set next menu to 2P,3P,4P
		mainMenu->ptrNextBox_InHierarchy = &mm_menuPlayers2P3P4P;
		mainMenu->state |= DRAW_NEXT_MENU_IN_HIERARCHY;
		return;
	}
		CTR_PSX_CLOBBER("$7");

	// High Score
	case LNG_HIGH_SCORE:
		// Leave main menu hierarchy
		mm_titleMenuState = TITLE_MENU_STATE_EXITING;

		// Set next stage to high score menu
		mm_desiredMenuIndex = MM_EXIT_ROUTE_HIGH_SCORE;
		return;

	// Scrapbook
	case LNG_SCRAPBOOK:
		// Leave main menu hierarchy
		mm_titleMenuState = TITLE_MENU_STATE_EXITING;

		// Set next stage to Scrapbook
		mm_desiredMenuIndex = MM_EXIT_ROUTE_SCRAPBOOK;
		return;

	default:
		return;
	}
}

void MM_ToggleRows_PlayerCount(void)
{
	struct MenuRow *row;
	s16 rowIndex;

	for (rowIndex = 0; rowIndex < MM_PLAYER_1P2P_SELECTABLE_ROWS; rowIndex++)
	{
		row = &mm_rowsPlayers1P2P[rowIndex];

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
		row = &mm_rowsPlayers2P3P4P[rowIndex];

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
	struct RectMenu *previousMenuOwner;
	s16 row;

	previousMenuOwner = menu;
	row = menu->rowSelected;

	// if uninitialized
	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	// if on row 0 or 1
	if (row >= MM_PLAYER_1P2P_SELECTABLE_ROWS)
	{
		return;
	}

	// row 0 is 1P, row 1 is 2P
	GAME_TRACKER->numPlyrNextGame = menu->rowSelected + 1;

	// go to difficulty box
	menu->ptrNextBox_InHierarchy = &mm_menuDifficulty;

	menu->state |= ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY;
	return;

UNINITIALIZED:
	previousMenuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);

	GAME_TRACKER->numPlyrNextGame = 1;

	mm_characterSelectTransitionState = ENTERING_MENU;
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

	mm_titleMenuState = TITLE_MENU_STATE_EXITING;
	mm_desiredMenuIndex = MM_EXIT_ROUTE_CHARACTER_SELECT;

	selectedMenu->state |= ONLY_DRAW_TITLE;
	return;

UNINITIALIZED:
	menuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);

	GAME_TRACKER->numPlyrNextGame = 1;

	mm_characterSelectTransitionState = ENTERING_MENU;
	return;
}

void MM_ToggleRows_Difficulty(void)
{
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

	difficultyMenu = &mm_menuDifficulty;
	difficultyIndex = 0;
	firstUnlockBits = mm_cupDifficultyFirstUnlockBit;
	progress = &gameSave.progress;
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
			CTR_PSX_ADD_SYMBOL_LOW(stringIndices, stringIndices, MM_CUP_DIFFICULTY_STRING_INDEX_ASM_NAME, mm_cupDifficultyStringIndex);
			lngIndex = *(s16 *)((u32)stringIndexOffset + (u32)stringIndices);
		}
		difficultyRow = (struct MenuRow *)((u32)(signedDifficultyIndex * sizeof(*difficultyRow)) + (u32)difficultyMenu->rows);
		finalUnlockState = shouldCheckNextTrack;
		isUnlocked = 0;

		if (
		// if locked
#ifdef CTR_NATIVE
		    ((u32)(u16)finalUnlockState == isUnlocked) &&
#else
		    (finalUnlockState == isUnlocked) &&
#endif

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
}
void MM_MenuProc_Difficulty(struct RectMenu *menu)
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

	// if you are on a valid row
	if (row >= MM_DIFFICULTY_COUNT)
	{
		return;
	}

	// set difficulty to value, from array of fixed difficulty values
	GAME_TRACKER->arcadeDifficulty = mm_cupDifficultySpeed[row];

	mm_titleMenuState = TITLE_MENU_STATE_EXITING;
	mm_desiredMenuIndex = MM_EXIT_ROUTE_CHARACTER_SELECT;

	selectedMenu->state |= ONLY_DRAW_TITLE;
	return;

UNINITIALIZED:
	menuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
	return;
}

void MM_MenuProc_SingleCup(struct RectMenu *menu)
{
	struct RectMenu *previousMenuOwner;
	s16 row;

	previousMenuOwner = menu;
	row = menu->rowSelected;

	if (row == -1)
	{
		goto UNINITIALIZED;
	}

	if (row < -1)
	{
		return;
	}

	if (row >= MM_RACE_TYPE_SELECTABLE_ROWS)
	{
		return;
	}

	// disable Cup mode
	GAME_TRACKER->gameMode2 &= ~(CUP_ANY_KIND);

	// if you choose cup mode
	if (menu->rowSelected != 0)
	{
		// enable cup mode
		GAME_TRACKER->gameMode2 |= CUP_ANY_KIND;
	}

	menu->state |= ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY;

	// if mode is Arcade
	if ((GAME_TRACKER->gameMode1 & ARCADE_MODE) != 0)
	{
		// set next menu to 1P+2P select
		menu->ptrNextBox_InHierarchy = &mm_menuPlayers1P2P;
		mm_characterSelectTransitionState = IN_MENU;
		return;
	}

	// if mode is VS

	// set next menu to 2P+3P+4P (vs or battle)
	menu->ptrNextBox_InHierarchy = &mm_menuPlayers2P3P4P;
	mm_characterSelectTransitionState = EXITING_MENU;
	return;

UNINITIALIZED:
	previousMenuOwner->ptrPrevBox_InHierarchy->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
}

void MM_MenuProc_NewLoad(struct RectMenu *menu)
{
	// row number
	s16 row;

	row = menu->rowSelected;

	switch (row)
	{
	case 0:
		// MM_Title transitioning out
		mm_titleMenuState = TITLE_MENU_STATE_EXITING;

		// New was chosen
		mm_desiredMenuIndex = MM_EXIT_ROUTE_ADV_NEW;

		menu->state |= ONLY_DRAW_TITLE;
		return;

	case 1:
		// MM_Title transitioning out
		mm_titleMenuState = TITLE_MENU_STATE_EXITING;

		// Load was chosen
		mm_desiredMenuIndex = MM_EXIT_ROUTE_ADV_LOAD;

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
	return &mm_menuAdventure;
}

void MM_ResetAllMenus(void)
{
	u16 menuIndex;
	for (menuIndex = 0; menuIndex < MM_MENU_RESET_COUNT; menuIndex++)
	{
#ifdef CTR_NATIVE
		struct RectMenu *menu = mm_menuPointers[(s16)menuIndex];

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
#else
		mm_menuPointers[(s16)menuIndex]->state |= RECTMENU_CLOSE_TRANSIENT;
		mm_menuPointers[(s16)menuIndex]->state &= ~(ONLY_DRAW_TITLE | DRAW_NEXT_MENU_IN_HIERARCHY);
		mm_menuPointers[(s16)menuIndex]->ptrNextBox_InHierarchy = 0;
		mm_menuPointers[(s16)menuIndex]->ptrPrevBox_InHierarchy = 0;
#endif
	}

	// unused
	framesRemainingInMenu = MM_MENU_RESET_DONE_FRAMES;
}

void MM_JumpTo_Title_Returning(void)
{
	// return to main menu from another menu
	mm_titleMenuState = TITLE_MENU_STATE_RETURNING;

	// return to main menu
	ptrDesiredMenu = &mm_menuMain;

	mm_titleMenuTransitionFrame = mm_titleTransitionDuration;
}

void MM_JumpTo_Title_FirstTime(void)
{
	register struct GameTracker *gGT CTR_PSX_REGISTER("$4");
	register struct RectMenu *mainMenu CTR_PSX_REGISTER("$5");

	MM_ResetAllMenus();

	MainStats_ClearBattleVS();

	// open Main Menu for the first time
	mainMenu = &mm_menuMain;
	ptrActiveMenu = mainMenu;

	mm_titleIntroFrame = 0;
	gGT = GAME_TRACKER;

	// first time in main menu
	// (play crash trophy anim)
	mm_titleMenuState = TITLE_MENU_STATE_INTRO;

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
	menu = &mm_menuBattleWeapons;
	ptrActiveMenu = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Battle_Init();
}

void MM_JumpTo_TrackSelect(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// return to track selection
	menu = &mm_menuTrackSelect;
	ptrActiveMenu = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_TrackSelect_Init();
}

void MM_JumpTo_Characters(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// return to character selection
	menu = &mm_menuCharacterSelect;
	ptrActiveMenu = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Characters_RestoreIDs();
}

void MM_JumpTo_Scrapbook(void)
{
	register struct RectMenu *menu CTR_PSX_REGISTER("$4");

	// go to scrapbook
	menu = &mm_menuScrapbook;
	ptrActiveMenu = menu;

	menu->state &= ~(ONLY_DRAW_TITLE);

	MM_Scrapbook_Init();
}
