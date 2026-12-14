#include <common.h>
#include <platform.h>
#include <platform/native_audio.h>
#if defined(CTR_INTERNAL)
#include <platform/native_replay_scheduler.h>
#endif

enum
{
	// Far above the steps and files of one level, so only a stalled step reaches it.
	LOAD_MAX_STEPS_PER_FRAME = 128,
	// Leaves the rest of the 33 ms frame to draw a waving flag.
	LOAD_FLAG_BUDGET_MS = 20,
};

// The vanilla screen keeps the retail pace, which gives its flying text the time
// to play.
static bool LOAD_IsHurried(int levelID)
{
#if defined(CTR_INTERNAL)
	// Replays count loading frames.
	if (NativeReplayScheduler_IsCapturing())
	{
		return false;
	}
#endif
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

static void LOAD_RunStages(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	// A fade leaves a still screen, so it loads all at once.
	const bool waving = g_config.loadingScreen != LOADING_SCREEN_FADE;
	const uint32_t start = Platform_GetTicksMS();
	for (int step = 0; step < LOAD_MAX_STEPS_PER_FRAME; step++)
	{
		sdata->Loading.stage = LOAD_TenStages(gGT, sdata->Loading.stage, bigfile);
		if (sdata->Loading.stage < LOAD_TEN_STAGES_0 || !LOAD_MayContinueInFrame(gGT))
		{
			return;
		}

		if (waving && (Platform_GetTicksMS() - start >= LOAD_FLAG_BUDGET_MS || LOAD_CharacterModelBuildsRunning()))
		{
			return;
		}

		LOAD_FinishVramUploadNow();
		LOAD_FinishCharacterModelBuilds();
		LOAD_NextQueuedFile();

		// A custom track that fails to load requests the menu instead.
		if (sdata->Loading.stage < LOAD_TEN_STAGES_0)
		{
			return;
		}
	}
}

void LOAD_AdvanceStages(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	LOAD_RunStages(gGT, bigfile);
	if (!LOAD_IsHurried(gGT->levelID) || sdata->Loading.stage >= LOAD_TEN_STAGES_0)
	{
		return;
	}

	// The sounds of the new level start right after this, so they must play
	// from here on: audible, and without the VBlanks owed by the stages run.
	LOAD_UpdateSoundFade(gGT);
	Platform_RebaseVBlanks();
}
