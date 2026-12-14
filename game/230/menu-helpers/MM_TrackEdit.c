#ifndef CTR_MM_TRACK_EDIT_C
#define CTR_MM_TRACK_EDIT_C

#include <custom-tracks/track_import_view.h>
#include <platform/custom-tracks/native_track_library.h>
#include "MM_ContentMenu.c"

static bool TrackEdit_Begin(const struct NativeTrackMetadata *track, int row)
{
	return ContentMenu_BeginTextEdit(row == TRACK_REVIEW_TITLE ? track->title : track->author, NATIVE_TEXT_EDIT_MAX) != 0;
}

static enum ExpandedLngString TrackEdit_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track)
{
	if (NativeTrackLibrary_Reload(registry, track)) { return LNG_RESULT_OK; }
	return registry == NULL ? LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED : LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED;
}

static enum ExpandedLngString TrackEdit_SaveText(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track,
                                                 int row, const char *value)
{
	const char *title = row == TRACK_REVIEW_TITLE ? value : track->title;
	const char *author = row == TRACK_REVIEW_AUTHOR ? value : track->author;
	if (!NativeTrackLibrary_SetDetails(track, title, author != NULL ? author : "")) { return LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED; }
	return TrackEdit_Reload(registry, track);
}

static enum ExpandedLngString TrackEdit_StepLod(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track, int direction)
{
	const int mode = FullScreenMenu_CycleChoice(track->trackRomLodOverride, NATIVE_TRACK_ROM_LOD_COUNT, direction);
	if (!NativeTrackLibrary_SetTrackRomLod(track, mode)) { return LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED; }
	return TrackEdit_Reload(registry, track);
}

#endif
