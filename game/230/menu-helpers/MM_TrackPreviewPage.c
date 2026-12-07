#ifndef CTR_MM_TRACK_PREVIEW_PAGE_C
#define CTR_MM_TRACK_PREVIEW_PAGE_C

#include <custom-tracks/track_import_view.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/native_folder_dialog.h>
#include "MM_ContentMenu.c"
#include "MM_PreviewPanel.c"

// The "preview image" page of one track, shared by import review and the
// installed track details. The layout matches the character model pages.
enum TrackPreviewRow
{
	TRACK_PREVIEW_ROW_FILE,
	TRACK_PREVIEW_ROW_GENERATE,
	TRACK_PREVIEW_ROW_ACQUIRE,
	TRACK_PREVIEW_ROW_BACK,
	TRACK_PREVIEW_ROW_COUNT,
};

struct TrackPreviewPageState
{
	bool open;
	bool choosing;
	bool generating;
	/* The running helper is the interactive one. */
	bool acquiring;
	/* The shown image must be read again. */
	bool stale;
	s16 row;
	const char *message;
};

static struct TrackPreviewPageState s_trackPreviewPage;

static void TrackPreviewPage_Refresh(const struct NativeTrackMetadata *track)
{
	MM_TrackPreview_LoadWindow(track);
	s_trackPreviewPage.stale = false;
}

static void TrackPreviewPage_Open(const struct NativeTrackMetadata *track)
{
	s_trackPreviewPage = (struct TrackPreviewPageState){.open = true};
	TrackPreviewPage_Refresh(track);
}

static void TrackPreviewPage_Close(void)
{
	if (s_trackPreviewPage.generating) { NativeTrackPreview_CancelCapture(); }
	s_trackPreviewPage.open = false;
	s_trackPreviewPage.choosing = false;
	s_trackPreviewPage.generating = false;
}

static void TrackPreviewPage_PollFile(const struct NativeTrackMetadata *track)
{
	enum NativeFolderDialogResult result = NativeFolderDialog_Result();
	if (result == NATIVE_FOLDER_DIALOG_PENDING) { return; }
	s_trackPreviewPage.choosing = false;
	if (result == NATIVE_FOLDER_DIALOG_CANCELLED) { return; }
	bool saved = result == NATIVE_FOLDER_DIALOG_SELECTED && NativeTrackPreview_Import(track, NativeFolderDialog_Path());
	s_trackPreviewPage.message = saved ? NULL : LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_FAILED);
	s_trackPreviewPage.stale = true;
	OtherFX_Play(saved ? 1 : 2, 1);
}

// Generate in an unseen helper, or acquire in one the player flies around in.
static void TrackPreviewPage_Capture(const struct NativeTrackMetadata *track, bool acquire)
{
	s_trackPreviewPage.message = NULL;
	// The player's request goes ahead of any capture running in the background.
	NativeTrackPreview_CancelCapture();
	s_trackPreviewPage.acquiring = acquire;
	s_trackPreviewPage.generating = acquire ? NativeTrackPreview_StartAcquire(track) : NativeTrackPreview_StartCapture(track);
	if (!s_trackPreviewPage.generating) { s_trackPreviewPage.message = LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_GENERATE_FAILED); }
}

static void TrackPreviewPage_PollCapture(void)
{
	enum NativeTrackPreviewCapture capture = NativeTrackPreview_PollCapture();
	if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING) { return; }
	s_trackPreviewPage.generating = false;
	if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_CANCELLED) { return; }
	bool saved = capture == NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	s_trackPreviewPage.message = saved ? NULL : LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_GENERATE_FAILED);
	s_trackPreviewPage.stale = true;
	OtherFX_Play(saved ? 1 : 2, 1);
}

static void TrackPreviewPage_Input(const struct NativeTrackMetadata *track, u32 buttons)
{
	if (s_trackPreviewPage.choosing)
	{
		TrackPreviewPage_PollFile(track);
		return;
	}
	if (s_trackPreviewPage.generating)
	{
		TrackPreviewPage_PollCapture();
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_trackPreviewPage.row, TRACK_PREVIEW_ROW_COUNT);
	if (FullScreenMenu_Back(buttons) || (FullScreenMenu_Confirm(buttons) && s_trackPreviewPage.row == TRACK_PREVIEW_ROW_BACK))
	{
		TrackPreviewPage_Close();
		return;
	}
	if (FullScreenMenu_Confirm(buttons) && (s_trackPreviewPage.row == TRACK_PREVIEW_ROW_GENERATE ||
	    s_trackPreviewPage.row == TRACK_PREVIEW_ROW_ACQUIRE))
	{
		TrackPreviewPage_Capture(track, s_trackPreviewPage.row == TRACK_PREVIEW_ROW_ACQUIRE);
		return;
	}
	if (FullScreenMenu_Confirm(buttons) && s_trackPreviewPage.row == TRACK_PREVIEW_ROW_FILE)
	{
		s_trackPreviewPage.message = NULL;
		// A background capture must not overwrite the chosen image.
		NativeTrackPreview_CancelCapture();
		s_trackPreviewPage.choosing = NativeFileDialog_OpenImage() != 0;
		if (!s_trackPreviewPage.choosing) { s_trackPreviewPage.message = LANG_GetString(LNG_EXPANDED_TRACKS_DIALOG_FAILED); }
	}
}

static void TrackPreviewPage_Update(const struct NativeTrackMetadata *track, u32 buttons)
{
	TrackPreviewPage_Input(track, buttons);
	if (s_trackPreviewPage.open && s_trackPreviewPage.stale) { TrackPreviewPage_Refresh(track); }
}

static void TrackPreviewPage_DrawRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	(void)context;
	(void)selected;
	static const int labels[TRACK_PREVIEW_ROW_COUNT] = {LNG_EXPANDED_TRACKS_PREVIEW_FROM_FILE, LNG_EXPANDED_TRACKS_PREVIEW_GENERATE,
	    LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRE, LNG_EXPANDED_TRACKS_BACK};
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(labels[row]), true, y, ot);
}

static inline void TrackPreviewPage_Draw(struct GameTracker *gGT, u32 *ot)
{
	// Drawn first so the message stays in front of the preview window.
	const char *prompt = s_trackPreviewPage.message;
	if (s_trackPreviewPage.choosing) { prompt = LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_CHOOSE); }
	if (s_trackPreviewPage.generating)
	{
		prompt = LANG_GetString(s_trackPreviewPage.acquiring ? LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRING : LNG_EXPANDED_TRACKS_PREVIEW_GENERATING);
	}
	if (prompt != NULL) { FullScreenMenu_DrawPrompt(prompt, ot); }
	const RECT window = PreviewPanel_Window();
	MM_TrackPreview_DrawWindow(&window);
	const struct FullScreenMenu_Scroll scroll = {0};
	PreviewPanel_DrawList(LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_IMAGE), &scroll, TRACK_PREVIEW_ROW_COUNT,
	    s_trackPreviewPage.row, TrackPreviewPage_DrawRow, NULL, gGT, ot);
}

#endif
