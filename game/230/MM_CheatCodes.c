#include <common.h>

#define CHEAT_N BTN_UP
#define CHEAT_U BTN_UP
#define CHEAT_S BTN_DOWN
#define CHEAT_D BTN_DOWN
#define CHEAT_W BTN_LEFT
#define CHEAT_L BTN_LEFT
#define CHEAT_E BTN_RIGHT
#define CHEAT_R BTN_RIGHT
#define CHEAT_A BTN_TRIANGLE
#define CHEAT_O BTN_CIRCLE
#define CHEAT_X BTN_CROSS_one

static struct MainMenuCheatCode mm_cheats[MM_CHEAT_COUNT] CTR_PSX_MATCH_SECTION(".data.mm_cheats") = {
    {4, {CHEAT_S, CHEAT_O, CHEAT_A, CHEAT_R}, MainKillGame_LaunchSpyro2},
    {5, {CHEAT_S, CHEAT_E, CHEAT_E, CHEAT_D, CHEAT_S}, MM_Cheat_MaxWumpa},
    {7, {CHEAT_R, CHEAT_O, CHEAT_O, CHEAT_D, CHEAT_U, CHEAT_D, CHEAT_E}, MM_Cheat_UnlockRoo},
    {9, {CHEAT_L, CHEAT_A, CHEAT_R, CHEAT_D, CHEAT_R, CHEAT_O, CHEAT_L, CHEAT_L, CHEAT_S}, MM_Cheat_UnlockPapu},
    {7, {CHEAT_D, CHEAT_O, CHEAT_L, CHEAT_L, CHEAT_A, CHEAT_R, CHEAT_S}, MM_Cheat_UnlockJoe},
    {6, {CHEAT_L, CHEAT_E, CHEAT_A, CHEAT_D, CHEAT_E, CHEAT_D}, MM_Cheat_UnlockPinstripe},
    {9, {CHEAT_O, CHEAT_D, CHEAT_D, CHEAT_N, CHEAT_O, CHEAT_O, CHEAT_D, CHEAT_L, CHEAT_E}, MM_Cheat_UnlockFakeCrash},
    {8, {CHEAT_W, CHEAT_A, CHEAT_R, CHEAT_L, CHEAT_O, CHEAT_R, CHEAT_D, CHEAT_S}, MM_Cheat_InfiniteMasks},
    {7, {CHEAT_A, CHEAT_X, CHEAT_E, CHEAT_L, CHEAT_W, CHEAT_A, CHEAT_X}, MM_Cheat_MaxTurbos},
    {6, {CHEAT_U, CHEAT_N, CHEAT_S, CHEAT_E, CHEAT_E, CHEAT_N}, MM_Cheat_MaxInvisibility},
    {8, {CHEAT_U, CHEAT_N, CHEAT_L, CHEAT_E, CHEAT_A, CHEAT_D, CHEAT_E, CHEAT_D}, MM_Cheat_MaxEngine},
    {7, {CHEAT_S, CHEAT_E, CHEAT_A, CHEAT_S, CHEAT_W, CHEAT_A, CHEAT_N}, MM_Cheat_UnlockPenta},
    {7, {CHEAT_S, CHEAT_L, CHEAT_E, CHEAT_N, CHEAT_D, CHEAT_E, CHEAT_R}, MM_Cheat_UnlockTropy},
    {9, {CHEAT_U, CHEAT_N, CHEAT_D, CHEAT_E, CHEAT_R, CHEAT_W, CHEAT_E, CHEAT_A, CHEAT_R}, MM_Cheat_UnlockScrapbook},
    {7, {CHEAT_R, CHEAT_E, CHEAT_W, CHEAT_A, CHEAT_R, CHEAT_D, CHEAT_S}, MM_Cheat_UnlockTracks},
    {6, {CHEAT_E, CHEAT_N, CHEAT_D, CHEAT_N, CHEAT_E, CHEAT_O}, MM_Cheat_AdvDifficulty},
    {8, {CHEAT_S, CHEAT_L, CHEAT_E, CHEAT_D, CHEAT_R, CHEAT_O, CHEAT_A, CHEAT_D}, MM_Cheat_IcyTracks},
    {5, {CHEAT_A, CHEAT_R, CHEAT_R, CHEAT_O, CHEAT_W}, MM_Cheat_SuperTurboPads},
    {6, {CHEAT_D, CHEAT_E, CHEAT_L, CHEAT_U, CHEAT_X, CHEAT_E}, MM_Cheat_SuperHard},
    {7, {CHEAT_A, CHEAT_R, CHEAT_S, CHEAT_E, CHEAT_N, CHEAT_A, CHEAT_L}, MM_Cheat_MaxBombs},
    {10, {CHEAT_S, CHEAT_U, CHEAT_D, CHEAT_D, CHEAT_E, CHEAT_N, CHEAT_D, CHEAT_E, CHEAT_A, CHEAT_D}, MM_Cheat_OneLap},
    {5, {CHEAT_A, CHEAT_D, CHEAT_D, CHEAT_O, CHEAT_N}, MM_Cheat_TurboCounter},
};
u32 mm_cheatButtonHistory[MM_CHEAT_BUTTON_HISTORY_COUNT] CTR_PSX_MATCH_SECTION(".data.mm_cheatButtonHistory") = {0};

#undef CHEAT_N
#undef CHEAT_U
#undef CHEAT_S
#undef CHEAT_D
#undef CHEAT_W
#undef CHEAT_L
#undef CHEAT_E
#undef CHEAT_R
#undef CHEAT_A
#undef CHEAT_O
#undef CHEAT_X

void MM_Cheat_MaxWumpa(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_WUMPA;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockRoo(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_ROO;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockPapu(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_PAPU;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockJoe(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_JOE;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockPinstripe(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_PINSTRIPE;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockFakeCrash(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_FAKE_CRASH;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockPenta(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_PENTA;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockTropy(void)
{
	gameSave.progress.unlocks[0] |= UNLOCK_TROPY;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockScrapbook(void)
{
	UNLOCK_ADV_BIT(gameSave.progress.unlocks, GAME_UNLOCK_BIT_SCRAPBOOK);
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_UnlockTracks(void)
{
	gameSave.progress.unlocks[0] |= GAME_UNLOCK_TRACKS_MASK;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_InfiniteMasks(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_MASK;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_MaxTurbos(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_TURBO;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_MaxInvisibility(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_INVISIBLE;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_MaxEngine(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_ENGINE;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_MaxBombs(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_BOMBS;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_AdvDifficulty(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_ADV;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_SuperHard(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_SUPERHARD;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_IcyTracks(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_ICY;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_SuperTurboPads(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_TURBOPAD;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_OneLap(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_ONELAP;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_Cheat_TurboCounter(void)
{
	GAME_TRACKER->gameMode2 |= CHEAT_TURBOCOUNT;
	OtherFX_Play(MM_CHEAT_SUCCESS_SFX, 1);
}

void MM_ParseCheatCodes(void)
{
	struct GamepadBuffer *gpad;
	struct MainMenuCheatCode *cheat;
	struct MainMenuCheatCode *cheats;
	u32 *buttonHistory;
	u32 cheatOffset;
	s32 expectedButtonIndex;
	s32 historyIndex;
	b32 cheatMatches;

	// if not holding L1 and R1
	if (((g_gamepadsPtr->gamepad[0].buttonsHeldCurrFrame & (BTN_L1 | BTN_R1)) ^ (BTN_L1 | BTN_R1)) != 0)
	{
		// skip function
		return;
	}

	if (g_gamepadsPtr->gamepad[0].buttonsTapped == 0)
	{
		return;
	}

	// at this point, must be holding L1 and R1,
	// and also must have tapped a buttons

	// shift the loop
	for (historyIndex = MM_CHEAT_BUTTON_HISTORY_COUNT - 1; historyIndex > 0; historyIndex--)
	{
		mm_cheatButtonHistory[historyIndex] = mm_cheatButtonHistory[historyIndex - 1];
	}

	buttonHistory = mm_cheatButtonHistory;
	gpad = &g_gamepadsPtr->gamepad[0];
	cheats = mm_cheats;

	// add to input
	mm_cheatButtonHistory[0] = (u32)gpad->buttonsTapped;

	// loop through all cheats
	cheat = cheats;
	cheatOffset = 0;
	do
	{
		cheatMatches = true;
		expectedButtonIndex = cheat->buttonCount - 1;
		historyIndex = 0;

		// check if buttons match this cheat
		while ((expectedButtonIndex >= 0) && cheatMatches)
		{
			// remember, inputButtons is backward
			if ((buttonHistory[historyIndex] &
			     *(u32 *)(cheatOffset + (expectedButtonIndex * sizeof(u32)) + (u32)cheats + OFFSETOF(struct MainMenuCheatCode, buttons))) == 0)
			{
				cheatMatches = false;
			}

			expectedButtonIndex--;
			historyIndex++;
		}

		// skip to next cheat if needed
		if (cheatMatches && (cheat->handler != NULL))
		{
			cheat->handler();
		}

		cheat++;
		cheatOffset += sizeof(*cheat);
	} while (cheat < &cheats[MM_CHEAT_COUNT]);

	return;
}
