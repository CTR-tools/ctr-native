#include <common.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/native_renderer.h>

// "Generate" on the track preview page: leaves the menu for a disposable 1P
// Time Trial on the track, captures the start-line view and returns to the page.
enum TrackPreviewCaptureState
{
	TRACK_CAPTURE_IDLE,
	TRACK_CAPTURE_WAITING_AUDIO,
	TRACK_CAPTURE_LOADING,
	TRACK_CAPTURE_SETTLING,
	TRACK_CAPTURE_SAVING,
	TRACK_CAPTURE_RETURNING,
};

enum
{
	// Long enough for the fade and the camera.
	TRACK_CAPTURE_SETTLE_FRAMES = 45,
	TRACK_CAPTURE_MODE_BITS = BATTLE_MODE | ADVENTURE_MODE | TIME_TRIAL | ADVENTURE_ARENA | ARCADE_MODE | ADVENTURE_CUP,
};

static struct
{
	enum TrackPreviewCaptureState state;
	// Owns a copy of the one track, installed or still in review.
	struct NativeTrackRegistry *registry;
	int frames;
	bool saved;
	// Race setup owned by the menus, put back on return.
	u32 gameMode1;
	u32 gameMode2;
	int numLaps;
	int arcadeDifficulty;
	int originalEventTime;
	s16 characterID;
	s16 mainMenuRow;
} s_trackCapture;

enum
{
	TRACK_CAPTURE_LEVEL_ID = NATIVE_TRACK_CUSTOM_ID_BASE,
};

void MM_TrackPreviewCapture_Start(const struct NativeTrackMetadata *track)
{
	struct GameTracker *gGT = sdata->gGT;
	if (s_trackCapture.state != TRACK_CAPTURE_IDLE || track == NULL)
	{
		return;
	}
	s_trackCapture.registry = NativeTrackRegistry_Create();
	if (s_trackCapture.registry == NULL || !NativeTrackRegistry_Add(s_trackCapture.registry, track, NULL))
	{
		NativeTrackRegistry_Destroy(s_trackCapture.registry);
		s_trackCapture.registry = NULL;
		return;
	}
	s_trackCapture.state = TRACK_CAPTURE_WAITING_AUDIO;
	MusicPreview_Restore();
	s_trackCapture.saved = false;
	s_trackCapture.gameMode1 = gGT->gameMode1;
	s_trackCapture.gameMode2 = gGT->gameMode2;
	s_trackCapture.numLaps = gGT->numLaps;
	s_trackCapture.arcadeDifficulty = gGT->arcadeDifficulty;
	s_trackCapture.originalEventTime = gGT->originalEventTime;
	s_trackCapture.characterID = GAME_CHARACTER_IDS[0];
	s_trackCapture.mainMenuRow = MM_MENU_MAIN.rowSelected;
}

bool MM_TrackPreviewCapture_Pending(void)
{
	return s_trackCapture.state == TRACK_CAPTURE_WAITING_AUDIO;
}

static void TrackPreviewCapture_Load(struct GameTracker *gGT)
{
	// Restoring the menu music after the track's own loads sound banks over the
	// next frames. A level load started meanwhile gets its memory freed.
	if (MusicPreview_Busy())
	{
		return;
	}
	s_trackCapture.state = TRACK_CAPTURE_LOADING;

	// Unwind the title screen as the other routes out of the main menu do.
	MM_TITLE_MENU_STATE = TITLE_MENU_STATE_IN_MENU;
	MM_Title_CameraReset();
	MM_Title_KillThread();
	MM_QuickRace_SetupRace();
	// Time Trial needs no bot paths, which a custom track may lack.
	gGT->gameMode1 &= ~ARCADE_MODE;
	gGT->gameMode1 |= TIME_TRIAL;
	sdata->boolReplayHumanGhost = 0;
	NativeTrackLibrary_Override(s_trackCapture.registry);
	gGT->currLEV = TRACK_CAPTURE_LEVEL_ID;
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = NULL;
	RECTMENU_Hide(&g_configMenu);
	MainRaceTrack_RequestLoad(TRACK_CAPTURE_LEVEL_ID);
}

bool MM_TrackPreviewCapture_SceneOnly(void)
{
	return s_trackCapture.state >= TRACK_CAPTURE_LOADING && s_trackCapture.state <= TRACK_CAPTURE_SAVING &&
	       sdata->gGT->levelID == TRACK_CAPTURE_LEVEL_ID;
}

// The same exit as quitting a race from the pause menu.
static void TrackPreviewCapture_Leave(struct GameTracker *gGT)
{
	s_trackCapture.state = TRACK_CAPTURE_RETURNING;
	GhostTape_Destroy();
	sdata->Loading.OnBegin.AddBitsConfig0 |= MAIN_MENU;
	sdata->mainMenuState = MAIN_MENU_TITLE;
	gGT->gameMode1 &= ~PAUSE_1;
	MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
}

static void TrackPreviewCapture_Return(struct GameTracker *gGT)
{
	if (gGT->levelID != MAIN_MENU_LEVEL || sdata->ptrActiveMenu != &MM_MENU_MAIN)
	{
		return;
	}
	if (MM_TITLE_MENU_STATE != TITLE_MENU_STATE_IN_MENU)
	{
		// Skip the trophy intro.
		MM_TITLE_INTRO_FRAME = TITLE_INTRO_SKIP_FRAME;
		return;
	}
	gGT->gameMode1 = (gGT->gameMode1 & ~TRACK_CAPTURE_MODE_BITS) | (s_trackCapture.gameMode1 & TRACK_CAPTURE_MODE_BITS);
	gGT->gameMode2 = s_trackCapture.gameMode2;
	gGT->numLaps = s_trackCapture.numLaps;
	gGT->arcadeDifficulty = s_trackCapture.arcadeDifficulty;
	gGT->originalEventTime = s_trackCapture.originalEventTime;
	GAME_CHARACTER_IDS[0] = s_trackCapture.characterID;
	MM_MENU_MAIN.rowSelected = s_trackCapture.mainMenuRow;
	s_trackCapture.state = TRACK_CAPTURE_IDLE;
	NativeTrackLibrary_Override(NULL);
	NativeTrackRegistry_Destroy(s_trackCapture.registry);
	s_trackCapture.registry = NULL;
	MM_ConfigMenu_Resume(&MM_MENU_MAIN);
	MM_CustomContent_PreviewCaptured(s_trackCapture.saved);
}

void MM_TrackPreviewCapture_Update(struct GameTracker *gGT)
{
	if (s_trackCapture.state == TRACK_CAPTURE_IDLE || sdata->Loading.stage != LOAD_IDLE || sdata->mainGameState != 3)
	{
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_WAITING_AUDIO)
	{
		TrackPreviewCapture_Load(gGT);
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_RETURNING)
	{
		TrackPreviewCapture_Return(gGT);
		return;
	}
	if (gGT->levelID != TRACK_CAPTURE_LEVEL_ID)
	{
		// Quit from the pause menu before the capture.
		if (s_trackCapture.state != TRACK_CAPTURE_LOADING) { s_trackCapture.state = TRACK_CAPTURE_RETURNING; }
		return;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_LOADING)
	{
		s_trackCapture.state = TRACK_CAPTURE_SETTLING;
		s_trackCapture.frames = 0;
	}
	if (s_trackCapture.state == TRACK_CAPTURE_SETTLING)
	{
		if ((gGT->gameMode1 & PAUSE_ALL) != 0 || !RaceFlag_IsFullyOffScreen())
		{
			return;
		}
		if (++s_trackCapture.frames >= TRACK_CAPTURE_SETTLE_FRAMES)
		{
			NativeRenderer_RequestFrameCapture();
			s_trackCapture.state = TRACK_CAPTURE_SAVING;
		}
		return;
	}
	s_trackCapture.saved = NativeTrackPreview_SaveCapture(NativeTrackRegistry_Get(s_trackCapture.registry, TRACK_CAPTURE_LEVEL_ID));
	TrackPreviewCapture_Leave(gGT);
}
