#include <common.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/native_renderer.h>

// The preview helper process: boots straight into a disposable 1P Time Trial
// on the track, saves the start-line view or one the player picks, and exits.
enum TrackPreviewCaptureState
{
	TRACK_CAPTURE_IDLE,
	TRACK_CAPTURE_LOADING,
	TRACK_CAPTURE_SETTLING,
	TRACK_CAPTURE_ACQUIRING,
	TRACK_CAPTURE_SHOOTING,
	TRACK_CAPTURE_SAVING,
};

enum
{
	// Enough for the camera to be in place.
	TRACK_CAPTURE_SETTLE_FRAMES = 8,
	// Lets the menu leave the screen before the shot.
	TRACK_CAPTURE_SHOOT_DELAY_FRAMES = 2,
	// A track that never gets to the shot must not leave a hidden process behind.
	TRACK_CAPTURE_FRAME_LIMIT = 30 * 60,
	TRACK_CAPTURE_LEVEL_ID = NATIVE_TRACK_CUSTOM_ID_BASE,
};

static struct
{
	enum TrackPreviewCaptureState state;
	// Owns the one track being captured.
	struct NativeTrackRegistry *registry;
	int frames;
	int totalFrames;
} s_trackCapture;

bool MM_TrackPreviewCapture_SceneOnly(void)
{
	return s_trackCapture.state != TRACK_CAPTURE_IDLE && sdata->gGT->levelID == TRACK_CAPTURE_LEVEL_ID;
}

bool MM_TrackPreviewCapture_BootProcess(struct GameTracker *gGT)
{
	if (NativeTrackPreview_CaptureDirectory() == NULL)
	{
		return false;
	}
	s_trackCapture.registry = NativeTrackPreview_CaptureRegistry();
	if (s_trackCapture.registry == NULL)
	{
		printf("[Track Preview] Not a usable track folder\n");
		exit(NATIVE_TRACK_PREVIEW_EXIT_FAILED);
	}
	s_trackCapture.state = TRACK_CAPTURE_LOADING;
	NativeTrackLibrary_Override(s_trackCapture.registry);
	// Time Trial needs no bot paths, which a custom track may lack.
	MM_QuickRace_SetupRace();
	gGT->gameMode1 &= ~ARCADE_MODE;
	gGT->gameMode1 |= TIME_TRIAL;
	sdata->boolReplayHumanGhost = 0;
	gGT->levelID = TRACK_CAPTURE_LEVEL_ID;
	gGT->currLEV = TRACK_CAPTURE_LEVEL_ID;
	return true;
}

static void TrackPreviewCapture_Exit(int status)
{
	printf("[Track Preview] Exit %d\n", status);
	fflush(stdout);
	// Leaves without the shutdown path, so nothing of the player's is written.
	_Exit(status);
}

void MM_TrackPreviewCapture_Update(struct GameTracker *gGT)
{
	if (s_trackCapture.state == TRACK_CAPTURE_IDLE)
	{
		return;
	}
	if (!NativeTrackPreview_Acquiring() && ++s_trackCapture.totalFrames > TRACK_CAPTURE_FRAME_LIMIT)
	{
		TrackPreviewCapture_Exit(NATIVE_TRACK_PREVIEW_EXIT_FAILED);
	}
	if (sdata->Loading.stage != LOAD_IDLE || sdata->mainGameState != 3 || gGT->levelID != TRACK_CAPTURE_LEVEL_ID)
	{
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_LOADING)
	{
		s_trackCapture.state = TRACK_CAPTURE_SETTLING;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_SETTLING)
	{
		if ((gGT->gameMode1 & PAUSE_ALL) == 0 && RaceFlag_IsFullyOffScreen() && ++s_trackCapture.frames >= TRACK_CAPTURE_SETTLE_FRAMES)
		{
			s_trackCapture.frames = 0;
			s_trackCapture.state = NativeTrackPreview_Acquiring() ? TRACK_CAPTURE_ACQUIRING : TRACK_CAPTURE_SHOOTING;
		}
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_ACQUIRING)
	{
		enum TrackPreviewAcquireResult result = TrackPreviewAcquire_Update(gGT);
		if (result == TRACK_ACQUIRE_CANCEL)
		{
			TrackPreviewCapture_Exit(NATIVE_TRACK_PREVIEW_EXIT_CANCELLED);
		}
		if (result == TRACK_ACQUIRE_SHOOT)
		{
			s_trackCapture.state = TRACK_CAPTURE_SHOOTING;
		}
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_SHOOTING)
	{
		if (!NativeTrackPreview_Acquiring() || ++s_trackCapture.frames >= TRACK_CAPTURE_SHOOT_DELAY_FRAMES)
		{
			NativeRenderer_RequestFrameCapture();
			s_trackCapture.state = TRACK_CAPTURE_SAVING;
		}
		return;
	}
	bool saved = NativeTrackPreview_SaveCapture(NativeTrackRegistry_Get(s_trackCapture.registry, TRACK_CAPTURE_LEVEL_ID));
	TrackPreviewCapture_Exit(saved ? NATIVE_TRACK_PREVIEW_EXIT_SAVED : NATIVE_TRACK_PREVIEW_EXIT_FAILED);
}

void MM_TrackPreviewCapture_Draw(void)
{
	if (s_trackCapture.state == TRACK_CAPTURE_ACQUIRING)
	{
		TrackPreviewAcquire_Draw();
	}
}
