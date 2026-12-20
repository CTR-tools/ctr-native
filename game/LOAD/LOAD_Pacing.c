#include <common.h>
#include <platform.h>
#include <platform/native_audio.h>
#include <platform/native_bench.h>
#include <platform/native_replay_scheduler.h>

enum
{
	// Far above the steps and files of one level, so only a stalled step reaches it.
	LOAD_MAX_STEPS_PER_FRAME = 128,
	// Leaves the rest of the 33 ms frame to draw a waving flag.
	LOAD_FLAG_BUDGET_MS = 20,
};

// Both runs count loading frames. Neither can depend on worker or audio timing.
bool LOAD_RequiresFixedPacing(void)
{
	return NativeReplayScheduler_IsCapturing() || NativeBench_Unpaced();
}

// The vanilla screen keeps the retail pace, which gives its flying text the time
// to play.
static bool LOAD_IsHurried(int levelID)
{
	if (LOAD_RequiresFixedPacing())
	{
		return false;
	}
	// The intro holds its copyright screen and music for the length of the load.
	return g_config.loadingScreen != LOADING_SCREEN_VANILLA && levelID != NAUGHTY_DOG_CRATE;
}

// New sound banks overwrite samples that are read live, so a hurried load that
// replaces them, too quick for the retail fades, is silent.
void LOAD_UpdateSoundFade(const struct GameTracker *gGT)
{
	const bool requested = sdata->Loading.stage == LOAD_REQUESTED;
	const bool loading = requested || sdata->Loading.stage >= LOAD_TEN_STAGES_0;
	const int levelID = requested ? (int)sdata->Loading.Lev_ID_To_Load : gGT->levelID;
	NativeAudio_SetSpuFadedOut(loading && LOAD_IsHurried(levelID) && !LOAD_KeepsSoundBanks(levelID));
}

// Retail takes one step a frame, which is mostly waiting on a host.
static bool LOAD_MayContinueInFrame(const struct GameTracker *gGT)
{
	// XA fades and starts advance with real frames, and the sounds need theirs
	// to fade out. At boot those frames also hide the stall the graphics driver
	// has after its first presents.
	return LOAD_IsHurried(gGT->levelID) && sdata->XA_State == XA_IDLE && (LOAD_KeepsSoundBanks(gGT->levelID) || NativeAudio_IsSpuSilent());
}

static void LOAD_RunStages(struct GameTracker *gGT, struct BigHeader *bigfile, uint32_t startMS)
{
	const bool budgeted = g_config.loadingScreen == LOADING_SCREEN_NO_TEXT && LOAD_IsHurried(gGT->levelID);
	for (int step = 0; step < LOAD_MAX_STEPS_PER_FRAME; step++)
	{
		// The main loop and each previous step can spend the remaining time on a file.
		if (budgeted && Platform_GetTicksMS() - startMS >= LOAD_FLAG_BUDGET_MS)
		{
			return;
		}

		sdata->Loading.stage = LOAD_TenStages(gGT, sdata->Loading.stage, bigfile);
		if (sdata->Loading.stage < LOAD_TEN_STAGES_0 || !LOAD_MayContinueInFrame(gGT))
		{
			return;
		}

		if (budgeted && (Platform_GetTicksMS() - startMS >= LOAD_FLAG_BUDGET_MS || LOAD_CharacterModelBuildsRunning()))
		{
			return;
		}

		LOAD_FinishVramUploadNow();
		LOAD_NextQueuedFile();

		// A custom track that fails to load requests the menu instead.
		if (sdata->Loading.stage < LOAD_TEN_STAGES_0)
		{
			return;
		}
	}
}

void LOAD_AdvanceStages(struct GameTracker *gGT, struct BigHeader *bigfile, uint32_t startMS)
{
	LOAD_RunStages(gGT, bigfile, startMS);
	if (!LOAD_IsHurried(gGT->levelID) || sdata->Loading.stage >= LOAD_TEN_STAGES_0)
	{
		return;
	}

	// The sounds of the new level start right after this, so they must play
	// from here on: audible, and without the VBlanks owed by the stages run.
	LOAD_UpdateSoundFade(gGT);
	Platform_RebaseVBlanks();
}
