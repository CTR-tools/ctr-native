#include <common.h>
#if defined(CTR_INTERNAL)
#include <platform/native_replay_scheduler.h>
#endif

enum
{
	// Far above the steps and files of one level, so only a stalled step reaches it.
	LOAD_MAX_STEPS_PER_FRAME = 128,
	// The graphics driver finishes its setup over the first frames it presents,
	// with a stall that the black screen of the boot load hides.
	LOAD_DRIVER_WARMUP_FRAMES = 4,
};

static int s_warmupFrames;

// Retail takes one step a frame, which is mostly waiting on a host. Only a fade
// leaves a still screen, where running steps back to back cuts no animation short.
static bool LOAD_MayContinueInFrame(const struct GameTracker *gGT)
{
#if defined(CTR_INTERNAL)
	// Replays count loading frames.
	if (NativeReplayScheduler_IsCapturing())
	{
		return false;
	}
#endif
	// XA fades and starts advance with real frames, and the intro holds its
	// copyright screen for the length of the load.
	if (g_config.loadingScreen != LOADING_SCREEN_FADE || gGT->levelID == NAUGHTY_DOG_CRATE || sdata->XA_State != XA_IDLE)
	{
		return false;
	}
	if (s_warmupFrames < LOAD_DRIVER_WARMUP_FRAMES)
	{
		s_warmupFrames++;
		return false;
	}
	return true;
}

void LOAD_AdvanceStages(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	for (int step = 0; step < LOAD_MAX_STEPS_PER_FRAME; step++)
	{
		sdata->Loading.stage = LOAD_TenStages(gGT, sdata->Loading.stage, bigfile);
		if (sdata->Loading.stage < LOAD_TEN_STAGES_0 || !LOAD_MayContinueInFrame(gGT))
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
