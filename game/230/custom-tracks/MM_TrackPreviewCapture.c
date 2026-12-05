#include <common.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/native_renderer.h>

// The "--capture-preview" process: boots straight into a disposable 1P Time
// Trial on the track, saves the start-line view and exits.
enum TrackPreviewCaptureState
{
	TRACK_CAPTURE_IDLE,
	TRACK_CAPTURE_LOADING,
	TRACK_CAPTURE_SETTLING,
	TRACK_CAPTURE_SAVING,
};

enum
{
	// Enough for the camera to be in place.
	TRACK_CAPTURE_SETTLE_FRAMES = 8,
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
		exit(EXIT_FAILURE);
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

static void TrackPreviewCapture_Exit(bool saved)
{
	printf("[Track Preview] %s\n", saved ? "Saved" : "Failed");
	fflush(stdout);
	// Leaves without the shutdown path, so nothing of the player's is written.
	_Exit(saved ? EXIT_SUCCESS : EXIT_FAILURE);
}

void MM_TrackPreviewCapture_Update(struct GameTracker *gGT)
{
	if (s_trackCapture.state == TRACK_CAPTURE_IDLE)
	{
		return;
	}
	if (++s_trackCapture.totalFrames > TRACK_CAPTURE_FRAME_LIMIT)
	{
		TrackPreviewCapture_Exit(false);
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
			NativeRenderer_RequestFrameCapture();
			s_trackCapture.state = TRACK_CAPTURE_SAVING;
		}
		return;
	}
	TrackPreviewCapture_Exit(NativeTrackPreview_SaveCapture(NativeTrackRegistry_Get(s_trackCapture.registry, TRACK_CAPTURE_LEVEL_ID)));
}
