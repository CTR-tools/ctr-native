#ifndef CTR_NATIVE_TRACK_IMPORT_VIEW_H
#define CTR_NATIVE_TRACK_IMPORT_VIEW_H

#include <custom-content/content_limits.h>

enum TrackImportReviewRow
{
	TRACK_REVIEW_TRACK,
	TRACK_REVIEW_INCLUDE,
	TRACK_REVIEW_TITLE,
	TRACK_REVIEW_AUTHOR,
	TRACK_REVIEW_MUSIC_SOURCE,
	TRACK_REVIEW_MUSIC_TRACK,
	TRACK_REVIEW_RELIC_TIMES,
	TRACK_REVIEW_TRACKROM_LOD,
	TRACK_REVIEW_PREVIEW,
	TRACK_REVIEW_MINIMAP,
	TRACK_REVIEW_CONFIRM,
	TRACK_REVIEW_CANCEL,
	TRACK_REVIEW_ROWS,
};

struct NativeTrackMetadata;

struct TrackImportReviewView
{
	const char *title, *author, *editingValue, *message;
	const char *musicSource, *musicTrack;
	int musicIndex;
	int index, count, row, editing;
	/* First visible row of the list, kept by the screen that owns the selection. */
	int scrollOffset;
	int included, includedCount;
	// Confirming leads to the characters or the adventure, even with no track included.
	bool hasNextReview;
	int installed;
	int relicPage;
	/* The track whose preview image page is open, or NULL. */
	const struct NativeTrackMetadata *previewTrack;
	int minimapPage;
	int relicAvailable;
	unsigned int relicTimes[3];
	int trackRomLodOverride, trackRomLodEnabled;
};

int MM_TrackImport_GetReview(struct TrackImportReviewView *view);
/* Read the track's preview, after it or the shown track changed. */
void MM_TrackPreview_LoadWindow(const struct NativeTrackMetadata *track);
/* Draws the loaded preview, or its absence, inside a framed menu window. */
void MM_TrackPreview_DrawWindow(const RECT *window);
/* The same pair for the track's chosen minimap, drawn without a frame. */
void MM_TrackMinimap_LoadWindow(const struct NativeTrackMetadata *track);
void MM_TrackMinimap_DrawWindow(const RECT *window);

#endif
