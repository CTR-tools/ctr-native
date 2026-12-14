#ifndef CTR_MM_TRACK_MINIMAP_PAGE_C
#define CTR_MM_TRACK_MINIMAP_PAGE_C

#include <custom-tracks/track_import_view.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include "MM_ContentMenu.c"
#include "MM_PreviewPanel.c"

// The "minimap" page of one track, shared by import review and the installed
// track details.
enum TrackMinimapRow
{
	TRACK_MINIMAP_ROW_STYLE,
	TRACK_MINIMAP_ROW_GENERATE,
	TRACK_MINIMAP_ROW_BACK,
	TRACK_MINIMAP_ROW_COUNT,
};

struct TrackMinimapPageState
{
	bool open;
	/* The shown map must be read again, possibly after the track is reloaded. */
	bool stale;
	bool hasOriginal;
	/* Generated styles are offered only once their image exists. */
	bool offered[NATIVE_TRACK_MAP_CHOICES];
	int choice;
	s16 row;
	const char *message;
};

static struct TrackMinimapPageState s_trackMinimapPage;
/* Only to learn which images exist. */
static struct NativeTrackMap s_trackMinimapProbe;

static void TrackMinimapPage_Refresh(const struct NativeTrackMetadata *track)
{
	s_trackMinimapPage.offered[NATIVE_TRACK_MAP_ORIGINAL] = true;
	for (int choice = NATIVE_TRACK_MAP_DETAILED; choice < NATIVE_TRACK_MAP_CHOICES; choice++)
	{
		s_trackMinimapPage.offered[choice] = NativeTrackMinimap_Load(track, choice, &s_trackMinimapProbe);
	}
	MM_TrackMinimap_LoadWindow(track);
	s_trackMinimapPage.choice = track->minimap;
	s_trackMinimapPage.stale = false;
}

static void TrackMinimapPage_Open(const struct NativeTrackMetadata *track)
{
	s_trackMinimapPage = (struct TrackMinimapPageState){.open = true,
	    .hasOriginal = NativeTrackMinimap_Load(track, NATIVE_TRACK_MAP_ORIGINAL, &s_trackMinimapProbe)};
	TrackMinimapPage_Refresh(track);
}

static void TrackMinimapPage_Close(void)
{
	s_trackMinimapPage.open = false;
}

static bool TrackMinimapPage_Choose(const struct NativeTrackMetadata *track, int choice)
{
	bool saved = NativeTrackLibrary_SetMinimap(track, choice) != 0;
	s_trackMinimapPage.message = saved ? NULL : LANG_GetString(LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED);
	s_trackMinimapPage.stale = saved;
	return saved;
}

static int TrackMinimapPage_NextChoice(int choice, int direction)
{
	do
	{
		choice = FullScreenMenu_CycleChoice(choice, NATIVE_TRACK_MAP_CHOICES, direction);
	} while (!s_trackMinimapPage.offered[choice]);
	return choice;
}

// Returns true when the track's details changed, so the caller must reload it.
static bool TrackMinimapPage_Update(const struct NativeTrackMetadata *track, u32 buttons)
{
	if (s_trackMinimapPage.stale) { TrackMinimapPage_Refresh(track); }
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_trackMinimapPage.row, TRACK_MINIMAP_ROW_COUNT);
	const bool confirm = FullScreenMenu_Confirm(buttons);
	if (FullScreenMenu_Back(buttons) || (confirm && s_trackMinimapPage.row == TRACK_MINIMAP_ROW_BACK))
	{
		TrackMinimapPage_Close();
		return false;
	}
	const int direction = FullScreenMenu_ChoiceDirection(buttons);
	if (s_trackMinimapPage.row == TRACK_MINIMAP_ROW_STYLE && direction != 0)
	{
		int choice = TrackMinimapPage_NextChoice(track->minimap, direction);
		if (choice == (int)track->minimap)
		{
			return false;
		}
		OtherFX_Play(0, 1);
		return TrackMinimapPage_Choose(track, choice);
	}
	if (s_trackMinimapPage.row == TRACK_MINIMAP_ROW_GENERATE && confirm)
	{
		bool generated = NativeTrackMinimap_GenerateTrack(track, VehPhysForce_IsSlowTerrainType);
		s_trackMinimapPage.message = generated ? NULL : LANG_GetString(LNG_EXPANDED_TRACKS_MINIMAP_FAILED);
		s_trackMinimapPage.stale = true;
		OtherFX_Play(generated ? 1 : 2, 1);
		// Show what was asked for.
		return generated && track->minimap == NATIVE_TRACK_MAP_ORIGINAL && TrackMinimapPage_Choose(track, NATIVE_TRACK_MAP_DETAILED);
	}
	return false;
}

static void TrackMinimapPage_DrawRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	(void)context;
	(void)selected;
	static const int labels[TRACK_MINIMAP_ROW_COUNT] = {LNG_EXPANDED_TRACKS_MINIMAP_STYLE, LNG_EXPANDED_TRACKS_PREVIEW_GENERATE,
	    LNG_EXPANDED_TRACKS_BACK};
	static const int choices[NATIVE_TRACK_MAP_CHOICES] = {LNG_EXPANDED_TRACKS_MINIMAP_ORIGINAL, LNG_EXPANDED_TRACKS_MINIMAP_DETAILED,
	    LNG_EXPANDED_TRACKS_MINIMAP_SIMPLE};
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(labels[row]), true, y, ot);
	if (row == TRACK_MINIMAP_ROW_STYLE)
	{
		bool none = s_trackMinimapPage.choice == NATIVE_TRACK_MAP_ORIGINAL && !s_trackMinimapPage.hasOriginal;
		FullScreenMenu_DrawValueText(LANG_GetString(none ? LNG_EXPANDED_TRACKS_MINIMAP_NONE : choices[s_trackMinimapPage.choice]), y, ot);
	}
}

static inline void TrackMinimapPage_Draw(struct GameTracker *gGT, u32 *ot)
{
	if (s_trackMinimapPage.message != NULL) { FullScreenMenu_DrawPrompt(s_trackMinimapPage.message, ot); }
	const RECT window = PreviewPanel_Window();
	MM_TrackMinimap_DrawWindow(&window);
	const struct FullScreenMenu_Scroll scroll = {0};
	PreviewPanel_DrawList(LANG_GetString(LNG_EXPANDED_TRACKS_MINIMAP), &scroll, TRACK_MINIMAP_ROW_COUNT, s_trackMinimapPage.row,
	    TrackMinimapPage_DrawRow, NULL, gGT, ot);
}

#endif
