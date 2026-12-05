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
	bool stale;
	s16 row;
	const char *message;
};

static struct TrackPreviewPageState s_trackPreviewPage;

// Back from the level: the load reused the VRAM holding the shown image.
static void TrackPreviewPage_Captured(bool saved)
{
	s_trackPreviewPage.stale = true;
	s_trackPreviewPage.message = saved ? NULL : LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_FAILED);
}

static void TrackPreviewPage_Open(void)
{
	s_trackPreviewPage = (struct TrackPreviewPageState){.open = true, .stale = true};
}

static void TrackPreviewPage_Close(void)
{
	s_trackPreviewPage.open = false;
	s_trackPreviewPage.choosing = false;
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

// Returns true when the player asks to generate the preview from the track.
static bool TrackPreviewPage_Update(const struct NativeTrackMetadata *track, u32 buttons)
{
	if (s_trackPreviewPage.choosing)
	{
		TrackPreviewPage_PollFile(track);
		return false;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_trackPreviewPage.row, TRACK_PREVIEW_ROW_COUNT);
	if (FullScreenMenu_Back(buttons) || (FullScreenMenu_Confirm(buttons) && s_trackPreviewPage.row == TRACK_PREVIEW_ROW_BACK))
	{
		TrackPreviewPage_Close();
		return false;
	}
	if (FullScreenMenu_Confirm(buttons) && s_trackPreviewPage.row == TRACK_PREVIEW_ROW_GENERATE)
	{
		return true;
	}
	if (FullScreenMenu_Confirm(buttons) && s_trackPreviewPage.row == TRACK_PREVIEW_ROW_FILE)
	{
		s_trackPreviewPage.message = NULL;
		s_trackPreviewPage.choosing = NativeFileDialog_OpenImage() != 0;
		if (!s_trackPreviewPage.choosing) { s_trackPreviewPage.message = LANG_GetString(LNG_EXPANDED_TRACKS_DIALOG_FAILED); }
	}
	return false;
}

static void TrackPreviewPage_DrawRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	(void)context;
	(void)selected;
	static const int labels[TRACK_PREVIEW_ROW_COUNT] = {LNG_EXPANDED_TRACKS_PREVIEW_FROM_FILE, LNG_EXPANDED_TRACKS_PREVIEW_GENERATE,
	    LNG_EXPANDED_TRACKS_PREVIEW_ACQUIRE, LNG_EXPANDED_TRACKS_BACK};
	// Free camera capture is not available yet.
	bool enabled = row != TRACK_PREVIEW_ROW_ACQUIRE;
	ContentMenu_DrawLabel(LANG_GetString(labels[row]), enabled, y, ot);
}

static inline void TrackPreviewPage_Draw(const struct NativeTrackMetadata *track, struct GameTracker *gGT, u32 *ot)
{
	// Drawn first so the message stays in front of the preview window.
	const char *prompt = s_trackPreviewPage.choosing ? LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_CHOOSE) : s_trackPreviewPage.message;
	if (prompt != NULL) { FullScreenMenu_DrawPrompt(prompt, ot); }
	const RECT window = PreviewPanel_Window();
	MM_TrackPreview_DrawWindow(&window, track, s_trackPreviewPage.stale);
	s_trackPreviewPage.stale = false;
	const struct FullScreenMenu_Scroll scroll = {0};
	PreviewPanel_DrawList(LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_IMAGE), &scroll, TRACK_PREVIEW_ROW_COUNT,
	    s_trackPreviewPage.row, TrackPreviewPage_DrawRow, NULL, gGT, ot);
}

#endif
