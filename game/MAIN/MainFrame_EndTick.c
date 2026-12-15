#include <common.h>
#include <platform.h>
#include <platform/native_perf.h>
#include <platform/native_pgxp.h>

// Developer hacks that cut an event short: L3 ends it as it stands, R3 wins it.
// They run outside the lap stats so battle and lapless arenas get them too, and
// pressing one during the intro or countdown skips what is left of it.
static void MainFrame_UpdateRaceEndHacks(struct GameTracker *gGT, const struct GamepadSystem *gGamepads)
{
	// Menus, the adventure hub and cutscenes are not events to end, a pause menu
	// belongs to the event it interrupted, and an attract demo has to run its
	// own length.
	if ((gGT->gameMode1 & (MAIN_MENU | ADVENTURE_ARENA | GAME_CUTSCENE | PAUSE_ALL | END_OF_RACE)) != 0 || gGT->boolDemoMode != 0)
	{
		return;
	}

	const bool isBattle = (gGT->gameMode1 & BATTLE_MODE) != 0;
	const bool isCrystalChallenge = (gGT->gameMode1 & CRYSTAL_CHALLENGE) != 0;

	if (g_config.endRaceWithL3 && (gGamepads->anyoneTapped & BTN_L3) != 0)
	{
		MainGameStart_FinishIntro(gGT);

		if (isCrystalChallenge)
		{
			UI_Crystal_FinishChallenge(gGT);
		}
		else
		{
			// Battle has no VS blast on an early ending
			PlayLevel_EndRace(gGT, isBattle);
		}
		return;
	}

	// Winning is not defined for battle.
	if (!g_config.winRaceWithR3 || isBattle)
	{
		return;
	}

	for (int playerIndex = 0; playerIndex < gGT->numPlyrCurrGame; playerIndex++)
	{
		struct Driver *winner = gGT->drivers[playerIndex];

		if ((gGamepads->gamepad[playerIndex].buttonsTapped & BTN_R3) == 0 || (winner->actionsFlagSet & ACTION_RACE_FINISHED) != 0)
		{
			continue;
		}

		MainGameStart_FinishIntro(gGT);

		if (isCrystalChallenge)
		{
			UI_Crystal_WinChallenge(gGT);
			return;
		}

		MainGameEnd_CollectAllCTRLetters(gGT, winner);

		// The presser takes the better place; co-op and arcade wait for every human.
		const bool coopRace = MainGameEnd_IsCoopRace(gGT);
		PlayLevel_FinishRaceNow(winner, coopRace);

		if (coopRace || (gGT->gameMode1 & ARCADE_MODE) != 0)
		{
			for (int otherIndex = 0; otherIndex < gGT->numPlyrCurrGame; otherIndex++)
			{
				struct Driver *other = gGT->drivers[otherIndex];

				if ((other->actionsFlagSet & ACTION_RACE_FINISHED) == 0)
				{
					PlayLevel_FinishRaceNow(other, coopRace);
				}
			}
		}
		return;
	}
}

static void MainFrame_AdvanceRace(struct GameTracker *game, const struct GamepadSystem *pads)
{
	if (sdata->Loading.stage != LOAD_IDLE)
	{
		return;
	}
	if ((game->gameMode1 & PAUSE_ALL) == 0 && !Chaos_IsTimeStopped())
	{
		PickupBots_Update();
	}
	MainFrame_UpdateRaceEndHacks(game, pads);

	// An early finish can change the event. Battle ranks need no restart table.
	const struct Level *level = game->level1;
	if (level && ((game->gameMode1 & BATTLE_MODE) || (level->ptr_restart_points && level->cnt_restart_points != 0)))
	{
		PlayLevel_UpdateLapStats();
	}
}

void MainFrame_EndTick(struct GameTracker *game, struct GamepadSystem *pads)
{
	game->vSync_between_drawSync = 0;
	Platform_BeginFrame();
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDER_FRAME);
	MM_TrackPreviewCapture_Draw();

	// Keep the level selected before menu processing for the clear pass.
	struct Level *level = game->level1;
	const bool reachedPostLevel = MainFrame_BuildScene(game, pads, level);
	if (reachedPostLevel)
	{
		NativePerf_BeginScope(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
		MainFrame_AdvanceRace(game, pads);
		NativePerf_EndScope(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
	}

	NativePgxp_SetWorldPhase(0);
	if (game->gameMode1 & (ADVENTURE_ARENA | END_OF_RACE | MAIN_MENU))
	{
		NativePerf_BeginScope(NATIVE_PERF_BUCKET_MAINFRAME_REFRESHCARD);
		RefreshCard_Entry();
		NativePerf_EndScope(NATIVE_PERF_BUCKET_MAINFRAME_REFRESHCARD);
	}

	MainFrame_FinishScene(game, level);
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_MAINFRAME_RENDER_VSYNC);
	RenderVSYNC(game);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_MAINFRAME_RENDER_VSYNC);
	RenderSubmit(game);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDER_FRAME);
	Platform_EndFrame();

	if (sdata->boolDraw3D_AdvMask)
	{
		AH_MaskHint_Update();
	}
}
