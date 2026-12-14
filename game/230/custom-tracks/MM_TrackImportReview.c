#include "../MM_TrackRelic.c"
#include "../menu-helpers/MM_TrackPreviewPage.c"
#include "../menu-helpers/MM_TrackMinimapPage.c"

static struct NativeTrackRegistry *s_trackReviewRegistry;
static int s_trackReviewIndex, s_trackReviewRow, s_trackReviewEditing;
static struct FullScreenMenu_Scroll s_trackReviewScroll;
/* Previews generated in the background of the review. */
static struct NativeTrackRegistry *s_previewFailed;
static char s_previewCapturing[256];
static int s_previewNumber, s_previewTotal;
static bool s_previewPending;

CTR_STATIC_ASSERT((int)NATIVE_TRACK_RETAIL_MUSIC_COUNT == (int)LAB_BASEMENT + 1);

static int MM_TrackImport_CustomMusicCount(void)
{
	int count = 0;
	for (int i = 0; i < (int)NativeTrackRegistry_Count(s_trackReviewRegistry); i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + i);
		if (track != NULL && track->scaPath != NULL) { count++; }
	}
	return count;
}

static const struct NativeTrackMetadata *MM_TrackImport_CustomMusic(int index)
{
	for (int i = 0; i < (int)NativeTrackRegistry_Count(s_trackReviewRegistry); i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + i);
		if (track != NULL && track->scaPath != NULL && index-- == 0) { return track; }
	}
	return NULL;
}

static int MM_TrackImport_MusicChoice(const struct NativeTrackMetadata *track, int *custom)
{
	int retail = NativeTrackLibrary_Music(track);
	const char *selected = NativeContentImport_ReviewMusic(track->identity);
	int count = MM_TrackImport_CustomMusicCount();
	if (count == 0 || (selected == NULL && (retail >= 0 || track->scaPath == NULL)))
	{ *custom = 0; return retail >= 0 ? retail : CRASH_COVE; }
	*custom = 1;
	const char *wanted = selected != NULL ? selected : track->identity;
	for (int i = 0; i < count; i++)
	{
		if (strcmp(MM_TrackImport_CustomMusic(i)->identity, wanted) == 0) { return i; }
	}
	return 0;
}

static const struct NativeTrackMetadata *MM_TrackImport_ReviewTrack(void)
{
	return NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + s_trackReviewIndex);
}

static int MM_TrackImport_IncludedCount(void)
{
	int count = 0;
	for (int i = 0; i < (int)NativeTrackRegistry_Count(s_trackReviewRegistry); i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + i);
		if (track != NULL && NativeContentImport_ReviewIncluded(track->identity)) { count++; }
	}
	return count;
}

static void MM_TrackImport_PreviewMusic(void)
{
	const struct NativeTrackMetadata *track = MM_TrackImport_ReviewTrack();
	if (track == NULL) { return; }
	int custom;
	int choice = MM_TrackImport_MusicChoice(track, &custom);
	MusicPreview_Request(custom ? -1 : choice, custom ? MM_TrackImport_CustomMusic(choice) : NULL);
}

static void TrackImportPreviews_Open(void);

static struct NativeTrackRegistry *TrackImportReview_Prepare(const char *directory)
{
	struct NativeTrackRegistry *registry = NativeTrackLibrary_Scan(directory, NULL);
	bool changed = false;
	for (int i = 0; i < (int)NativeTrackRegistry_Count(registry); i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + i);
		changed = NativeTrackMinimap_Prepare(track, VehPhysForce_IsSlowTerrainType) || changed;
	}
	if (!changed) { return registry; }
	NativeTrackRegistry_Destroy(registry);
	return NativeTrackLibrary_Scan(directory, NULL);
}

static int TrackImportReview_Open(void)
{
	const char *directory = NativeContentImport_ReviewDirectory();
	s_trackReviewRegistry = directory != NULL ? TrackImportReview_Prepare(directory) : NULL;
	if (s_trackReviewRegistry == NULL || NativeTrackRegistry_Count(s_trackReviewRegistry) == 0) { return 0; }
	s_trackReviewIndex = s_trackReviewEditing = 0;
	TrackImportPreviews_Open();
	return 1;
}

// Comes back to the track shown last.
static void TrackImportReview_Enter(void)
{
	s_trackReviewRow = 0;
	s_trackReviewScroll = (struct FullScreenMenu_Scroll){0};
	s_contentImportState = CONTENT_IMPORT_TRACK_REVIEW;
}

// The next included track still without a preview, leaving out those that failed.
static const struct NativeTrackMetadata *TrackImportPreviews_Next(int *index)
{
	while (*index < (int)NativeTrackRegistry_Count(s_trackReviewRegistry))
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + (*index)++);
		int level;
		if (track != NULL && NativeContentImport_ReviewIncluded(track->identity) && !NativeTrackPreview_Exists(track) &&
		    !NativeTrackRegistry_Find(s_previewFailed, track->identity, &level))
		{
			return track;
		}
	}
	return NULL;
}

// Recounts what is left, after opening or after the selection changes.
static void TrackImportPreviews_Count(void)
{
	int left = 0;
	for (int index = 0; TrackImportPreviews_Next(&index) != NULL;) { left++; }
	// The running capture is among those left and already numbered.
	s_previewTotal = s_previewNumber + left - (s_previewCapturing[0] != 0 ? 1 : 0);
	s_previewPending = left != 0;
}

static void TrackImportPreviews_Open(void)
{
	s_previewFailed = NativeTrackRegistry_Create();
	s_previewCapturing[0] = 0;
	s_previewNumber = 0;
	TrackImportPreviews_Count();
}

// Forgets the running capture, so its track is picked up again later.
static void TrackImportPreviews_Release(void)
{
	if (s_previewCapturing[0] == 0) { return; }
	s_previewCapturing[0] = 0;
	s_previewNumber--;
}

// Stops the running capture.
static void TrackImportPreviews_Interrupt(void)
{
	if (s_previewCapturing[0] == 0) { return; }
	NativeTrackPreview_CancelCapture();
	TrackImportPreviews_Release();
}

// An excluded track is not worth waiting for; an included one may be missing.
static void TrackImportPreviews_SelectionChanged(const char *identity)
{
	if (!NativeContentImport_ReviewIncluded(identity) && strcmp(identity, s_previewCapturing) == 0) { TrackImportPreviews_Interrupt(); }
	TrackImportPreviews_Count();
}

static void TrackImportPreviews_Fail(const char *identity)
{
	int level;
	if (NativeTrackRegistry_Find(s_trackReviewRegistry, identity, &level))
	{
		NativeTrackRegistry_Add(s_previewFailed, NativeTrackRegistry_Get(s_trackReviewRegistry, level), NULL);
	}
}

// Generates one preview at a time. A track that fails keeps no preview and can
// be retried from its preview page, which has priority over this.
static void TrackImportPreviews_Update(void)
{
	if (!s_previewPending) { return; }
	if (s_trackPreviewPage.choosing || s_trackPreviewPage.generating)
	{
		// The page has already stopped the capture.
		TrackImportPreviews_Release();
		return;
	}
	if (s_previewCapturing[0] != 0)
	{
		enum NativeTrackPreviewCapture capture = NativeTrackPreview_PollCapture();
		if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING) { return; }
		if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_SAVED) { s_trackPreviewPage.stale = true; }
		if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_FAILED) { TrackImportPreviews_Fail(s_previewCapturing); }
		// Idle means something else cancelled it, so it is tried again.
		if (capture == NATIVE_TRACK_PREVIEW_CAPTURE_IDLE) { TrackImportPreviews_Release(); }
		s_previewCapturing[0] = 0;
	}
	int index = 0;
	const struct NativeTrackMetadata *track = TrackImportPreviews_Next(&index);
	if (track == NULL)
	{
		s_previewPending = false;
		return;
	}
	s_previewNumber++;
	if (NativeTrackPreview_StartCapture(track)) { snprintf(s_previewCapturing, sizeof(s_previewCapturing), "%s", track->identity); }
	else { TrackImportPreviews_Fail(track->identity); }
}

static const char *TrackImportPreviews_Message(void)
{
	static char message[256];
	char current[32], total[32];
	snprintf(current, sizeof(current), "%d", s_previewNumber);
	snprintf(total, sizeof(total), "%d", s_previewTotal);
	const struct TextFormatValue values[] = {{"current", current}, {"total", total}};
	if (!TextFormat_Apply(message, sizeof(message), LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_PROGRESS), values, len(values)))
	{
		return LANG_GetString(LNG_EXPANDED_TRACKS_PREVIEW_GENERATING);
	}
	return message;
}

// What to show while previews are generated, or NULL.
static const char *TrackImportPreviews_Progress(void)
{
	return s_previewPending && s_previewNumber > 0 ? TrackImportPreviews_Message() : NULL;
}

static void TrackImportReview_Close(void)
{
	TrackImportPreviews_Interrupt();
	s_previewPending = false;
	NativeTrackRegistry_Destroy(s_previewFailed);
	s_previewFailed = NULL;
	s_relicPage = s_relicEditing = 0;
	TrackPreviewPage_Close();
	TrackMinimapPage_Close();
	MusicPreview_Restore();
	NativeTrackRegistry_Destroy(s_trackReviewRegistry);
	s_trackReviewRegistry = NULL;
}

static int MM_TrackImport_ReviewRescan(const char *identity)
{
	char saved[256];
	snprintf(saved, sizeof(saved), "%s", identity);
	struct NativeTrackRegistry *updated = NativeTrackLibrary_Scan(NativeContentImport_ReviewDirectory(), NULL);
	int level;
	if (updated == NULL || !NativeTrackRegistry_Find(updated, saved, &level))
	{
		NativeTrackRegistry_Destroy(updated);
		return 0;
	}
	NativeTrackRegistry_Destroy(s_trackReviewRegistry);
	s_trackReviewRegistry = updated;
	s_trackReviewIndex = level - NATIVE_TRACK_CUSTOM_ID_BASE;
	return 1;
}

static bool TrackImportReview_SetAuthor(const char *author)
{
	const int count = (int)NativeTrackRegistry_Count(s_trackReviewRegistry);
	bool saved = true;
	for (int i = 0; i < count; i++)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(s_trackReviewRegistry, NATIVE_TRACK_CUSTOM_ID_BASE + i);
		saved = NativeTrackLibrary_SetDetails(track, track->title, author) && saved;
	}
	return (count == 0 || MM_TrackImport_ReviewRescan(MM_TrackImport_ReviewTrack()->identity)) && saved;
}

int MM_TrackImport_GetReview(struct TrackImportReviewView *view)
{
	if (view == NULL || s_contentImportState != CONTENT_IMPORT_TRACK_REVIEW) { return 0; }
	const struct NativeTrackMetadata *track = MM_TrackImport_ReviewTrack();
	if (track == NULL) { return 0; }
	int custom;
	int choice = MM_TrackImport_MusicChoice(track, &custom);
	*view = (struct TrackImportReviewView){
	    .title = track->title, .author = track->author,
	    .editingValue = s_trackReviewEditing ? NativeTextEdit_Value() : NULL,
	    .message = MM_ContentImport_ResolveMessage(s_contentImportMessage), .index = s_trackReviewIndex,
	    .count = (int)NativeTrackRegistry_Count(s_trackReviewRegistry), .row = s_trackReviewRow,
	    .scrollOffset = s_trackReviewScroll.offset,
	    .editing = s_trackReviewEditing,
	    .musicSource = LANG_GetString(custom ? LNG_EXPANDED_TRACKS_CUSTOM : LNG_EXPANDED_TRACKS_RETAIL),
	    .musicTrack = custom ? NULL : sdata->lngStrings[data.metaDataLEV[choice].name_LNG],
	    .musicIndex = custom ? choice + 1 : 0,
	    .trackRomLodOverride = track->trackRomLodOverride, .trackRomLodEnabled = NativeTrackLibrary_TrackRomLod(track),
	    .included = NativeContentImport_ReviewIncluded(track->identity),
	    .relicAvailable = NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_RELIC),
	};
	// Why it starts out excluded.
	if (view->message == NULL && !view->included && NativeTrackRegistry_Find(NativeTrackLibrary_Current(), track->identity, NULL))
	{
		view->message = LANG_GetString(LNG_EXPANDED_IMPORT_DUPLICATE);
	}
	if (view->message == NULL) { view->message = TrackImportPreviews_Progress(); }
	if (s_trackPreviewPage.open) { view->previewTrack = track; }
	view->minimapPage = s_trackMinimapPage.open;
	if (s_relicPage)
	{
		view->relicPage = 1;
		view->row = s_relicRow;
		view->editing = s_relicEditing;
		view->editingValue = s_relicEditing ? NativeTextEdit_Value() : NULL;
		view->message = s_relicMessage;
		for (int i = 0; i < NATIVE_TRACK_RELIC_COUNT; i++) { view->relicTimes[i] = NativeTrackLibrary_RelicTime(track, i); }
	}
	return 1;
}

static void MM_TrackImport_ReviewUpdate(u32 buttons)
{
	const struct NativeTrackMetadata *track = MM_TrackImport_ReviewTrack();
	if (track == NULL) { return; }
	if (s_trackPreviewPage.open)
	{
		TrackPreviewPage_Update(track, buttons);
		return;
	}
	if (s_trackMinimapPage.open)
	{
		if (TrackMinimapPage_Update(track, buttons) && !MM_TrackImport_ReviewRescan(track->identity))
		{
			s_contentImportMessage = LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED;
		}
		return;
	}
	if (s_relicPage)
	{
		int result = TrackRelic_Update(track, buttons, &s_relicMessage);
		if (result < 0) { s_relicPage = 0; s_relicMessage = NULL; }
		else if (result > 0 && !MM_TrackImport_ReviewRescan(track->identity)) { s_contentImportMessage = LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED; }
		return;
	}
	if (s_trackReviewEditing)
	{
		enum NativeTextEditResult result = NativeTextEdit_Result();
		if (result == NATIVE_TEXT_EDIT_ACTIVE) { return; }
		if (result == NATIVE_TEXT_EDIT_ACCEPTED)
		{
			const char *value = NativeTextEdit_Value();
			enum ExpandedLngString error = NativeContentImport_ReviewUpdate(track->identity,
			    s_trackReviewRow == TRACK_REVIEW_TITLE ? value : track->title,
			    s_trackReviewRow == TRACK_REVIEW_AUTHOR ? value : (track->author != NULL ? track->author : ""));
			if (error == LNG_RESULT_OK)
			{
				if (!MM_TrackImport_ReviewRescan(track->identity)) { s_contentImportMessage = LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED; }
			}
			else { s_contentImportMessage = error; OtherFX_Play(2, 1); }
		}
		NativeTextEdit_Close();
		s_trackReviewEditing = 0;
		return;
	}
	short selected = (short)s_trackReviewRow;
	FullScreenMenu_NavTapped(buttons, &s_trackReviewScroll, &selected, TRACK_REVIEW_ROWS);
	s_trackReviewRow = selected;
	int back = FullScreenMenu_Back(buttons);
	int confirm = !back && FullScreenMenu_Confirm(buttons);
	int count = (int)NativeTrackRegistry_Count(s_trackReviewRegistry);
	const int direction = FullScreenMenu_ChoiceDirection(buttons);
	if (!back && s_trackReviewRow == TRACK_REVIEW_TRACKROM_LOD && direction != 0)
	{
		int mode = FullScreenMenu_CycleChoice(track->trackRomLodOverride, NATIVE_TRACK_ROM_LOD_COUNT, direction);
		if (!NativeTrackLibrary_SetTrackRomLod(track, mode)) { s_contentImportMessage = LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED; }
		else if (!MM_TrackImport_ReviewRescan(track->identity)) { s_contentImportMessage = LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED; }
		else { s_contentImportMessage = LNG_RESULT_OK; }
		return;
	}
	if (!back && s_trackReviewRow == TRACK_REVIEW_INCLUDE && direction != 0)
	{
		if (!NativeContentImport_ReviewSetIncluded(track->identity, !NativeContentImport_ReviewIncluded(track->identity)))
		{
			s_contentImportMessage = LNG_EXPANDED_TRACKS_SELECTION_FAILED;
			OtherFX_Play(2, 1);
		}
		else
		{
			s_contentImportMessage = LNG_RESULT_OK;
			TrackImportPreviews_SelectionChanged(track->identity);
			if (!confirm) { OtherFX_Play(0, 1); }
		}
	}
	if (!back && (s_trackReviewRow == TRACK_REVIEW_MUSIC_SOURCE || s_trackReviewRow == TRACK_REVIEW_MUSIC_TRACK) &&
	    direction != 0)
	{
		int custom;
		int choice = MM_TrackImport_MusicChoice(track, &custom);
		int customCount = MM_TrackImport_CustomMusicCount();
		if (s_trackReviewRow == TRACK_REVIEW_MUSIC_SOURCE)
		{
			if (customCount == 0) { return; }
			custom = !custom;
			choice = custom ? 0 : CRASH_COVE;
		}
		else
		{
			int choices = custom ? customCount : NATIVE_TRACK_RETAIL_MUSIC_COUNT;
			choice = FullScreenMenu_CycleChoice(choice, choices, direction);
		}
		const struct NativeTrackMetadata *music = custom ? MM_TrackImport_CustomMusic(choice) : NULL;
		int saved = custom ? NativeContentImport_ReviewSetMusic(track->identity, music->identity) :
		    NativeTrackLibrary_SetMusic(track, choice, 0) && NativeContentImport_ReviewSetMusic(track->identity, NULL);
		if (!saved)
		{
			s_contentImportMessage = LNG_EXPANDED_TRACKS_MUSIC_FAILED;
			OtherFX_Play(2, 1);
		}
		else if (!custom && !MM_TrackImport_ReviewRescan(track->identity)) { s_contentImportMessage = LNG_EXPANDED_TRACKS_REFRESH_REVIEW_FAILED; }
		else if (!confirm) { OtherFX_Play(0, 1); }
	}
	if (s_trackReviewRow == TRACK_REVIEW_TRACK && count > 0)
	{
		s_trackReviewIndex = FullScreenMenu_CycleChoice(s_trackReviewIndex, count, direction);
		if (direction != 0 && !confirm) { OtherFX_Play(0, 1); }
	}
	if (back || (confirm && s_trackReviewRow == TRACK_REVIEW_BACK))
	{
		MusicPreview_Restore();
		MM_ContentImport_ShowReview();
	}
	else if (confirm && (s_trackReviewRow == TRACK_REVIEW_TITLE || s_trackReviewRow == TRACK_REVIEW_AUTHOR))
	{
		const char *value = s_trackReviewRow == TRACK_REVIEW_TITLE ? track->title : track->author;
		s_trackReviewEditing = NativeTextEdit_BeginForGame(value != NULL ? value : "", 256);
		if (s_trackReviewEditing) { NativeTextEdit_LimitCharacters(CONTENT_METADATA_TEXT_CHARACTERS); }
	}
	else if (confirm && s_trackReviewRow == TRACK_REVIEW_PREVIEW)
	{
		TrackPreviewPage_Open(track);
	}
	else if (confirm && s_trackReviewRow == TRACK_REVIEW_MINIMAP)
	{
		TrackMinimapPage_Open(track);
	}
	else if (confirm && s_trackReviewRow == TRACK_REVIEW_RELIC_TIMES &&
	         NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_RELIC))
	{
		s_relicPage = 1; s_relicRow = 0; s_relicMessage = NULL;
	}
}

