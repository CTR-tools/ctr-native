#include <common.h>
#include <platform/native_assets.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/text/native_text_edit.h>
#include <text/content_text.h>
#include <custom-tracks/track_import_view.h>
#include <custom-content/content_import_view.h>
 #include <text/text_format.h>
#include <stdio.h>

#include "../menu-helpers/MM_ContentMenu.c"
#include "../menu-helpers/MM_CharacterEdit.c"
#include "../MM_TrackRelic.c"
#include "../menu-helpers/MM_TrackPreviewPage.c"
#include "../menu-helpers/MM_TrackMinimapPage.c"

CTR_STATIC_ASSERT((int)NATIVE_TRACK_DEFAULT_RETAIL_MUSIC == (int)CRASH_COVE);
CTR_STATIC_ASSERT((int)NATIVE_TRACK_RETAIL_MUSIC_COUNT == (int)LAB_BASEMENT + 1);

enum CustomContentPage
{
	CUSTOM_CONTENT_CLOSED,
	CUSTOM_CONTENT_ROOT,
	CUSTOM_CONTENT_MANAGE,
	CUSTOM_CONTENT_CHARACTERS,
	CUSTOM_TRACKS_AVAILABLE,
	CUSTOM_TRACKS_DETAIL,
	CUSTOM_TRACKS_DELETE,
	CUSTOM_CONTENT_IMPORT,
	CUSTOM_CONTENT_IMPORT_FOLDER,
	CUSTOM_CONTENT_REFRESH_RESULT,
};

enum CustomContentManageRow
{
	CUSTOM_CONTENT_MANAGE_TRACKS,
	CUSTOM_CONTENT_MANAGE_CHARACTERS,
	CUSTOM_CONTENT_MANAGE_ADVENTURES,
};

enum CustomContentImportRow
{
	CUSTOM_CONTENT_IMPORT_FOLDER_ROW,
	CUSTOM_CONTENT_IMPORT_PATCH_ROW,
};

enum
{
	CUSTOM_TRACKS_TITLE_BYTES = 128,
	CUSTOM_TRACKS_DETAIL_BYTES = 256,
	CUSTOM_TRACKS_TOGGLE_WIDTH = 70,
	CUSTOM_TRACKS_DETAIL_INDENT = 12,
	CUSTOM_TRACKS_PATH_BYTES = 1024,
};

static const struct { unsigned int bit; const char *name; } s_customTrackModes[] = {
	{NATIVE_TRACK_DETECTED_TIME_TRIAL, "TT"}, {NATIVE_TRACK_DETECTED_ARCADE, "ARC"}, {NATIVE_TRACK_DETECTED_VS, "VS"},
	{NATIVE_TRACK_DETECTED_CTR, "CTR"}, {NATIVE_TRACK_DETECTED_RELIC, "REL"}, {NATIVE_TRACK_DETECTED_CRYSTAL, "CRY"},
};

enum { CUSTOM_TRACKS_BASE_ROWS = 3 };

static enum CustomContentPage s_customContentPage;
static struct FullScreenMenu_Scroll s_customContentScroll;
static s16 s_customContentReturnRow;
static b32 s_customContentEditingEnabled;
static char s_customContentRefreshMessage[128];
static int s_customTracksIndex;
static const char *s_customTracksMessage;
static int s_customTracksEditing;
static int s_customTracksPreview;

static void CustomTracks_PreviewMusic(const struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track);

static void CustomTracks_CloseDetail(void)
{
	if (s_relicEditing) { NativeTextEdit_Close(); }
	s_relicPage = s_relicEditing = 0;
	TrackPreviewPage_Close();
	TrackMinimapPage_Close();
	if (s_customTracksEditing) { NativeTextEdit_Close(); s_customTracksEditing = 0; }
	if (s_customTracksPreview) { MusicPreview_Restore(); s_customTracksPreview = 0; }
}

void MM_CustomContent_ResetNavigation(void)
{
	MM_ContentImport_Reset();
	CustomTracks_CloseDetail();
	MM_CustomCharacters_ResetNavigation();
	s_customContentPage = CUSTOM_CONTENT_CLOSED;
	s_customContentScroll.offset = 0;
}

void MM_CustomContent_Open(struct RectMenu *menu, b32 allowImport)
{
	s_customContentEditingEnabled = allowImport;
	s_customContentReturnRow = menu->rowSelected;
	s_customContentPage = CUSTOM_CONTENT_ROOT;
	s_customContentScroll.offset = 0;
	menu->rowSelected = 0;
}

static void CustomContent_DrawMenuRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const char *const *labels = context;
	(void)selected;
	const bool needsEditing = (s_customContentPage == CUSTOM_CONTENT_ROOT && row != 0) ||
	                          (s_customContentPage == CUSTOM_CONTENT_MANAGE && row == CUSTOM_CONTENT_MANAGE_ADVENTURES);
	FullScreenMenu_DrawRowLabelEnabled(labels[row], !needsEditing || s_customContentEditingEnabled, y, ot);
}

static void CustomTracks_FormatText(char *out, size_t capacity, const char *source, int width)
{
	ContentText_Fit(out, capacity, source, width, FONT_SMALL);
}

static void CustomTracks_DrawDetail(const char *label, const char *value, int y, uint32_t *ot)
{
	ContentMenu_DrawMetadata(label, value, FULLSCREEN_MENU_LABEL_X + CUSTOM_TRACKS_DETAIL_INDENT,
	                         FULLSCREEN_MENU_CONTENT_W - 2 * CUSTOM_TRACKS_DETAIL_INDENT, y, ot);
}

static void CustomTracks_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct NativeTrackRegistry *registry = context;
	if (row < 0) { return; }
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + row / CUSTOM_TRACKS_BASE_ROWS);
	row %= CUSTOM_TRACKS_BASE_ROWS;
	if (track == NULL)
	{
		return;
	}
	switch (row)
	{
	case 0:
	{
		char title[CUSTOM_TRACKS_TITLE_BYTES];
		CustomTracks_FormatText(title, sizeof(title), track->title, FULLSCREEN_MENU_CONTENT_W - CUSTOM_TRACKS_TOGGLE_WIDTH);
		FullScreenMenu_DrawRowLabel(title, y, ot);
		FullScreenMenu_DrawOnOff(NativeTrackLibrary_IsEnabled(track), y, ot);
		break;
	}
	case 1:
		CustomTracks_DrawDetail(LANG_GetString(LNG_EXPANDED_TRACKS_AUTHOR), track->author, y, ot);
		break;
	case 2:
	{
		char modes[CUSTOM_TRACKS_DETAIL_BYTES] = "";
		if (track->detectionKnown)
		{
			for (size_t i = 0; i < len(s_customTrackModes); i++)
			{
				if ((track->detectedModes & s_customTrackModes[i].bit) != 0)
				{
					if (modes[0] != '\0') { strcat(modes, ", "); }
					strcat(modes, s_customTrackModes[i].name);
				}
			}
		}
		CustomTracks_DrawDetail(LANG_GetString(LNG_EXPANDED_TRACKS_MODES), modes, y, ot);
		break;
	}
	}
}

static void CustomTracks_DrawAvailable(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	const struct NativeTrackRegistry *registry = NativeTrackLibrary_Current();
	int count = (int)NativeTrackRegistry_Count(registry);
	if (count == 0)
	{
		FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_TRACKS_AVAILABLE), LANG_GetString(LNG_EXPANDED_TRACKS_NONE_IMPORTED), gGT, ot);
		return;
	}
	struct FullScreenMenu_Scroll scroll = FullScreenMenu_GroupedScroll(CUSTOM_TRACKS_BASE_ROWS * FULLSCREEN_MENU_ROW_SPACING);
	FullScreenMenu_NavScroll(pad, &scroll, &menu->rowSelected, count);
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + menu->rowSelected);
	FullScreenMenu_DrawGroupedScreen(LANG_GetString(LNG_EXPANDED_TRACKS_AVAILABLE), CUSTOM_TRACKS_BASE_ROWS, count,
	                                 menu->rowSelected, CustomTracks_DrawRow, registry, gGT, ot);
	if (track != NULL && FullScreenMenu_Confirm((u32)pad->buttonsTapped))
	{
		s_customTracksIndex = menu->rowSelected;
		menu->rowSelected = TRACK_REVIEW_INCLUDE;
		s_customTracksMessage = NULL;
		s_customContentPage = CUSTOM_TRACKS_DETAIL;
		if (s_customContentEditingEnabled) { CustomTracks_PreviewMusic(registry, track); }
	}
}

static void CustomTracks_DrawImportReviewRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct TrackImportReviewView *view = context;
	static const int labels[] = {LNG_EXPANDED_TRACKS_TRACK, LNG_EXPANDED_TRACKS_IMPORT, LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_TRACKS_MUSIC_SOURCE, LNG_EXPANDED_TRACKS_MUSIC_TRACK, LNG_EXPANDED_TRACKS_RELIC_TIMES, LNG_EXPANDED_TRACKS_TRACKROM_LOD, LNG_EXPANDED_TRACKS_PREVIEW_IMAGE, LNG_EXPANDED_TRACKS_MINIMAP, LNG_EXPANDED_TRACKS_CONFIRM_IMPORT, LNG_EXPANDED_TRACKS_CANCEL_IMPORT};
	static const int installedLabels[] = {LNG_EXPANDED_TRACKS_TRACK, LNG_EXPANDED_TRACKS_ACTIVE, LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_TRACKS_MUSIC_SOURCE, LNG_EXPANDED_TRACKS_MUSIC_TRACK, LNG_EXPANDED_TRACKS_RELIC_TIMES, LNG_EXPANDED_TRACKS_TRACKROM_LOD, LNG_EXPANDED_TRACKS_PREVIEW_IMAGE, LNG_EXPANDED_TRACKS_MINIMAP, LNG_EXPANDED_TRACKS_DELETE, LNG_EXPANDED_TRACKS_BACK};
	const char *label = LANG_GetString(view->installed ? installedLabels[row] : labels[row]);
	if (!view->installed && row == TRACK_REVIEW_CONFIRM && view->hasNextReview)
	{
		label = LANG_GetString(LNG_EXPANDED_CONTENT_NEXT);
	}
	if ((row == TRACK_REVIEW_RELIC_TIMES && !view->relicAvailable) ||
	    (!view->installed && row == TRACK_REVIEW_CONFIRM && view->includedCount == 0 && !view->hasNextReview) ||
	    (view->installed && !s_customContentEditingEnabled && row >= TRACK_REVIEW_TITLE && row <= TRACK_REVIEW_CONFIRM))
	{
		FullScreenMenu_DrawRowLabelEnabled(label, false, y, ot);
	}
	else { FullScreenMenu_DrawRowLabelEnabled(label, true, y, ot); }
	char value[CUSTOM_TRACKS_DETAIL_BYTES];
	if (row == TRACK_REVIEW_TRACK)
	{
		snprintf(value, sizeof(value), "%d / %d", view->index + 1, view->count);
	}
	else if (row == TRACK_REVIEW_TITLE || row == TRACK_REVIEW_AUTHOR)
	{
		const char *text = view->editing && view->row == row ? view->editingValue :
		                   row == TRACK_REVIEW_TITLE ? view->title : view->author;
		if (view->editing && view->row == row)
		{
			ContentText_Copy(value, sizeof(value), text != NULL ? text : "");
			FullScreenMenu_DrawEditableValue(value, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
			return;
		}
		CustomTracks_FormatText(value, sizeof(value), text != NULL ? text : "", FULLSCREEN_MENU_CONTENT_W / 2);
	}
	else if (row == TRACK_REVIEW_MUSIC_SOURCE || row == TRACK_REVIEW_MUSIC_TRACK)
	{
		if (row == TRACK_REVIEW_MUSIC_TRACK && view->musicIndex > 0)
		{
			snprintf(value, sizeof(value), "%d", view->musicIndex);
		}
		else
		{
			const char *text = row == TRACK_REVIEW_MUSIC_SOURCE ? view->musicSource : view->musicTrack;
			CustomTracks_FormatText(value, sizeof(value), text != NULL ? text : "", FULLSCREEN_MENU_CONTENT_W / 2);
		}
	}
	else if (row == TRACK_REVIEW_INCLUDE)
	{
		snprintf(value, sizeof(value), "%s", LANG_GetString(view->included ? LNG_EXPANDED_TRACKS_YES : LNG_EXPANDED_TRACKS_NO));
	}
	else if (row == TRACK_REVIEW_TRACKROM_LOD)
	{
		snprintf(value, sizeof(value), "%s%s", view->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_AUTO ? "AUTO: " : "",
		         LANG_GetString(view->trackRomLodEnabled ? LNG_EXPANDED_TRACKS_YES : LNG_EXPANDED_TRACKS_NO));
	}
	else if (row == TRACK_REVIEW_CONFIRM && !view->installed)
	{
		snprintf(value, sizeof(value), "%d / %d", view->includedCount, view->count);
		FullScreenMenu_DrawValueTextColored(value, y, view->includedCount == 0 && !view->hasNextReview ? GRAY : WHITE, ot);
		return;
	}
	else { return; }
	FullScreenMenu_DrawValueText(value, y, ot);
}

static void CustomTracks_DrawReviewRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const struct TrackImportReviewView *view = context;
	CustomTracks_DrawImportReviewRow(context, row + view->installed, y, selected, ot);
}

static void CustomTracks_DrawRelicRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)selected;
	const struct TrackImportReviewView *view = context;
	static const int labels[] = {LNG_SAPPHIRE, LNG_GOLD, LNG_PLATINUM, LNG_EXPANDED_TRACKS_BACK};
	FullScreenMenu_DrawRowLabel(LANG_GetString(labels[row]), y, ot);
	if (row < NATIVE_TRACK_RELIC_COUNT)
	{
		char value[NATIVE_TRACK_RELIC_TEXT_BYTES];
		if (view->editing && view->row == row)
		{
			ContentText_Copy(value, sizeof(value), view->editingValue);
			FullScreenMenu_DrawEditableValue(value, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
		}
		else
		{
			NativeTrackLibrary_FormatRelicTime(view->relicTimes[row], value, sizeof(value));
			FullScreenMenu_DrawValueText(value, y, ot);
		}
	}
}

static void CustomTracks_DrawImportReview(const struct TrackImportReviewView *view, struct GameTracker *gGT, uint32_t *ot)
{
	struct FullScreenMenu_Scroll scroll = {0};
	if (view->editing)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT), ot);
	}
	else if (view->message != NULL && view->previewTrack == NULL && !view->minimapPage)
	{
		FullScreenMenu_DrawPrompt(view->message, ot);
	}
	if (view->previewTrack != NULL)
	{
		TrackPreviewPage_Draw(gGT, ot);
		return;
	}
	if (view->minimapPage)
	{
		TrackMinimapPage_Draw(gGT, ot);
		return;
	}
	if (view->relicPage)
	{
		FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_TRACKS_RELIC_TIMES), 0, &scroll, NATIVE_TRACK_RELIC_COUNT + 1,
		                          view->row, CustomTracks_DrawRelicRow, view, gGT, ot);
		return;
	}
	scroll.offset = view->scrollOffset;
	FullScreenMenu_DrawScreen(LANG_GetString(view->installed ? LNG_EXPANDED_TRACKS_DETAILS : LNG_EXPANDED_TRACKS_REVIEW_IMPORT), 0, &scroll,
	                          TRACK_REVIEW_ROWS - view->installed, view->row - view->installed,
	                          CustomTracks_DrawReviewRow, view, gGT, ot);
}

static int CustomTracks_Rescan(const char *identity)
{
	char saved[CUSTOM_TRACKS_DETAIL_BYTES + 16], path[CUSTOM_TRACKS_PATH_BYTES];
	int id;
	int length = snprintf(path, sizeof(path), "%s/tracks", NativeAssets_GetAssetDir());
	snprintf(saved, sizeof(saved), "%s", identity);
	if (length < 0 || (size_t)length >= sizeof(path) || !NativeTrackLibrary_Refresh(path, NULL) ||
	    !NativeTrackRegistry_Find(NativeTrackLibrary_Current(), saved, &id)) { return 0; }
	s_customTracksIndex = id - NATIVE_TRACK_CUSTOM_ID_BASE;
	return 1;
}

static int CustomTracks_MusicChoice(const struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track, int *custom)
{
	(void)registry;
	int retail = NativeTrackLibrary_Music(track);
	*custom = retail < 0 && track->scaPath != NULL;
	if (!*custom) { return retail >= 0 ? retail : CRASH_COVE; }
	return 0;
}

static void CustomTracks_PreviewMusic(const struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track)
{
	int custom;
	int choice = CustomTracks_MusicChoice(registry, track, &custom);
	MusicPreview_Request(custom ? -1 : choice, custom ? track : NULL);
	s_customTracksPreview = 1;
}

static void CustomTracks_Detail(struct RectMenu *menu, struct GamepadBuffer *pad, struct GameTracker *gGT, uint32_t *ot)
{
	const struct NativeTrackRegistry *registry = NativeTrackLibrary_Current();
	int count = (int)NativeTrackRegistry_Count(registry);
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + s_customTracksIndex);
	if (track == NULL) { CustomTracks_CloseDetail(); s_customContentPage = CUSTOM_TRACKS_AVAILABLE; menu->rowSelected = 0; return; }
	u32 buttons = (u32)pad->buttonsTapped;
	if (s_relicPage)
	{
		int result = TrackRelic_Update(track, buttons, &s_relicMessage);
		if (result < 0) { s_relicPage = 0; s_relicMessage = NULL; }
		else if (result > 0 && !CustomTracks_Rescan(track->identity)) { s_relicMessage = LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED); }
		if (s_relicPage)
		{
			track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), NATIVE_TRACK_CUSTOM_ID_BASE + s_customTracksIndex);
			if (track == NULL) { return; }
			struct TrackImportReviewView view = {.relicPage = 1, .row = s_relicRow, .editing = s_relicEditing,
			    .editingValue = s_relicEditing ? NativeTextEdit_Value() : NULL, .message = s_relicMessage};
			for (int i = 0; i < NATIVE_TRACK_RELIC_COUNT; i++) { view.relicTimes[i] = NativeTrackLibrary_RelicTime(track, i); }
			CustomTracks_DrawImportReview(&view, gGT, ot);
			return;
		}
		goto draw;
	}
	if (s_trackPreviewPage.open)
	{
		TrackPreviewPage_Update(track, buttons);
	}
	else if (s_trackMinimapPage.open)
	{
		if (TrackMinimapPage_Update(track, buttons) && !CustomTracks_Rescan(track->identity))
		{
			s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED);
		}
	}
	else if (s_customTracksEditing)
	{
		enum NativeTextEditResult result = NativeTextEdit_Result();
		if (result != NATIVE_TEXT_EDIT_ACTIVE)
		{
			if (result == NATIVE_TEXT_EDIT_ACCEPTED)
			{
				const char *value = NativeTextEdit_Value();
				if (!NativeTrackLibrary_SetDetails(track, menu->rowSelected == TRACK_REVIEW_TITLE ? value : track->title,
				    menu->rowSelected == TRACK_REVIEW_AUTHOR ? value : (track->author != NULL ? track->author : "")))
				{ s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED); OtherFX_Play(2, 1); }
				else if (!CustomTracks_Rescan(track->identity)) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED); }
				else { s_customTracksMessage = NULL; }
			}
			NativeTextEdit_Close();
			s_customTracksEditing = 0;
			goto draw;
		}
	}
	else
	{
		struct FullScreenMenu_Scroll scroll = {0};
		s16 selected = menu->rowSelected - 1;
		FullScreenMenu_NavTapped(buttons, &scroll, &selected, TRACK_REVIEW_ROWS - 1);
		menu->rowSelected = selected + 1;
		int back = FullScreenMenu_Back(buttons);
		int confirm = !back && FullScreenMenu_Confirm(buttons);
		if (back || (confirm && menu->rowSelected == TRACK_REVIEW_CANCEL))
		{
			CustomTracks_CloseDetail();
			s_customContentPage = CUSTOM_TRACKS_AVAILABLE;
			menu->rowSelected = s_customTracksIndex;
			return;
		}
		const int choiceDirection = FullScreenMenu_ChoiceDirection(buttons);
		if (menu->rowSelected == TRACK_REVIEW_INCLUDE && choiceDirection != 0)
		{
			if (!NativeTrackLibrary_SetEnabled(track, !NativeTrackLibrary_IsEnabled(track))) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_STATUS_FAILED); OtherFX_Play(2, 1); }
			else { s_customTracksMessage = NULL; if (!confirm) { OtherFX_Play(0, 1); } }
		}
		else if (confirm && menu->rowSelected == TRACK_REVIEW_CONFIRM && s_customContentEditingEnabled)
		{
			s_customContentPage = CUSTOM_TRACKS_DELETE;
			return;
		}
		else if (s_customContentEditingEnabled && menu->rowSelected == TRACK_REVIEW_TRACKROM_LOD && choiceDirection != 0)
		{
			int mode = FullScreenMenu_CycleChoice(track->trackRomLodOverride, NATIVE_TRACK_ROM_LOD_COUNT, choiceDirection);
			if (!NativeTrackLibrary_SetTrackRomLod(track, mode)) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_SAVE_DETAILS_FAILED); }
			else if (!CustomTracks_Rescan(track->identity)) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED); }
			else { s_customTracksMessage = NULL; }
		}
		else if (confirm && s_customContentEditingEnabled && (menu->rowSelected == TRACK_REVIEW_TITLE || menu->rowSelected == TRACK_REVIEW_AUTHOR))
		{
			const char *value = menu->rowSelected == TRACK_REVIEW_TITLE ? track->title : track->author;
			s_customTracksEditing = ContentMenu_BeginTextEdit(value, 256);
			if (!s_customTracksEditing) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_EDITOR_FAILED); }
		}
		else if (confirm && s_customContentEditingEnabled && menu->rowSelected == TRACK_REVIEW_PREVIEW)
		{
			TrackPreviewPage_Open(track);
		}
		else if (confirm && s_customContentEditingEnabled && menu->rowSelected == TRACK_REVIEW_MINIMAP)
		{
			TrackMinimapPage_Open(track);
		}
		else if (confirm && s_customContentEditingEnabled && menu->rowSelected == TRACK_REVIEW_RELIC_TIMES &&
		         NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_RELIC))
		{
			s_relicPage = 1; s_relicRow = 0; s_relicMessage = NULL;
		}
		else if (s_customContentEditingEnabled && (menu->rowSelected == TRACK_REVIEW_MUSIC_SOURCE || menu->rowSelected == TRACK_REVIEW_MUSIC_TRACK) &&
		         choiceDirection != 0)
		{
			int custom, choice = CustomTracks_MusicChoice(registry, track, &custom);
			if (menu->rowSelected == TRACK_REVIEW_MUSIC_SOURCE)
			{
				if (track->scaPath == NULL) { goto draw; }
				custom = !custom;
				choice = custom ? 0 : CRASH_COVE;
			}
			else
			{
				if (custom) { goto draw; }
				choice = FullScreenMenu_CycleChoice(choice, NATIVE_TRACK_RETAIL_MUSIC_COUNT, choiceDirection);
			}
			int ok = NativeTrackLibrary_SetMusic(track, custom ? -1 : choice, custom);
			if (!ok) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_MUSIC_FAILED); OtherFX_Play(2, 1); }
			else if (!CustomTracks_Rescan(track->identity)) { s_customTracksMessage = LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_DETAILS_FAILED); }
			else
			{
				s_customTracksMessage = NULL;
				registry = NativeTrackLibrary_Current();
				track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + s_customTracksIndex);
				if (track != NULL) { CustomTracks_PreviewMusic(registry, track); }
				if (!confirm) { OtherFX_Play(0, 1); }
			}
			goto draw;
		}
	}
draw:
	registry = NativeTrackLibrary_Current();
	count = (int)NativeTrackRegistry_Count(registry);
	track = NativeTrackRegistry_Get(registry, NATIVE_TRACK_CUSTOM_ID_BASE + s_customTracksIndex);
	if (track == NULL) { CustomTracks_CloseDetail(); s_customContentPage = CUSTOM_TRACKS_AVAILABLE; menu->rowSelected = 0; return; }
	int custom, music = CustomTracks_MusicChoice(registry, track, &custom);
	struct TrackImportReviewView view = {
		.title = track->title, .author = track->author, .index = s_customTracksIndex, .count = count,
		.row = menu->rowSelected, .included = NativeTrackLibrary_IsEnabled(track), .installed = 1,
	    .editing = s_customTracksEditing, .editingValue = s_customTracksEditing ? NativeTextEdit_Value() : NULL,
	    .relicAvailable = NativeTrackLibrary_AllowsDetectedMode(track, NATIVE_TRACK_DETECTED_RELIC),
		.message = s_customTracksMessage, .musicSource = LANG_GetString(custom ? LNG_EXPANDED_TRACKS_CUSTOM : LNG_EXPANDED_TRACKS_RETAIL),
		.trackRomLodOverride = track->trackRomLodOverride, .trackRomLodEnabled = NativeTrackLibrary_TrackRomLod(track),
		.previewTrack = s_trackPreviewPage.open ? track : NULL,
		.minimapPage = s_trackMinimapPage.open,
		.musicTrack = custom ? LANG_GetString(LNG_EXPANDED_TRACKS_AUDIO) : sdata->lngStrings[data.metaDataLEV[music].name_LNG],
	};
	CustomTracks_DrawImportReview(&view, gGT, ot);
}

static void ContentImport_DrawCharacterRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	const struct CharacterImportReviewView *view = context;
	const struct NativeCharacterMetadata *entry = &view->candidate->metadata;
	if (row >= CHARACTER_MENU_NAME && row <= CHARACTER_MENU_VOICES)
	{
		CharacterEdit_DrawField(entry, row, true,
		    selected && view->editing ? view->editingValue : NULL, y, ot);
		return;
	}
	int label = row == CHARACTER_MENU_SELECTOR ? LNG_EXPANDED_CONTENT_CHARACTERS :
	    row == CHARACTER_MENU_STATUS ? LNG_EXPANDED_TRACKS_IMPORT :
	    row != CHARACTER_MENU_ACTION ? LNG_EXPANDED_TRACKS_CANCEL_IMPORT :
	    view->hasNextReview ? LNG_EXPANDED_CONTENT_NEXT : LNG_EXPANDED_TRACKS_CONFIRM_IMPORT;
	bool nothingSelected = view->includedCount == 0 && !view->tracksIncluded && !view->hasNextReview;
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(label), row != CHARACTER_MENU_ACTION || !nothingSelected, y, ot);
	char position[32];
	const char *value = NULL;
	if (row == CHARACTER_MENU_SELECTOR)
	{
		snprintf(position, sizeof(position), "%d / %d", view->index + 1, view->count);
		value = position;
	}
	else if (row == CHARACTER_MENU_ACTION)
	{
		snprintf(position, sizeof(position), "%d / %d", view->includedCount, view->count);
		FullScreenMenu_DrawValueTextColored(position, y, nothingSelected ? GRAY : WHITE, ot);
		return;
	}
	else if (row == CHARACTER_MENU_STATUS) { value = LANG_GetString(view->candidate->included ? LNG_EXPANDED_TRACKS_YES : LNG_EXPANDED_TRACKS_NO); }
	if (value != NULL) { ContentMenu_DrawValue(value, y, ot); }
}

static void ContentImport_DrawCharacters(const struct CharacterImportReviewView *view, struct GameTracker *gGT, u32 *ot)
{
	if (view->skinOpen)
	{
		CharacterEdit_DrawSkinChoices(&view->candidate->metadata, view->skinRow, gGT, ot);
		return;
	}
	if (view->modelsPage != NULL)
	{
		MM_CharacterModels_Draw(view->modelsPage, &view->candidate->metadata, gGT, ot);
		return;
	}
	if (view->colorPage != NULL)
	{
		MM_CharacterColor_Draw(view->colorPage, gGT, ot);
		return;
	}
	if (view->voicesPage != NULL)
	{
		MM_CharacterVoices_Draw(view->voicesPage, &view->candidate->metadata, gGT, ot);
		return;
	}
	struct FullScreenMenu_Scroll scroll = {.offset = view->scrollOffset};
	const char *prompt = view->editing ? LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT) : view->message;
	if (prompt != NULL)
	{
		FullScreenMenu_DrawPrompt(prompt, ot);
	}
	CharacterEdit_DrawTitleIcon(&view->candidate->metadata, CHARACTER_MENU_ROWS, gGT, ot);
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CONTENT_REVIEW_CHARACTERS), 0, &scroll,
	    CHARACTER_MENU_ROWS, view->row, ContentImport_DrawCharacterRow, view, gGT, ot);
}

static void ContentImport_DrawAdventureRow(const void *context, int row, int y, bool selected, u32 *ot)
{
	static const int labels[ADVENTURE_REVIEW_ROWS] = {LNG_EXPANDED_TRACKS_IMPORT, LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_TRACKS_AUTHOR,
	                                                  LNG_EXPANDED_TRACKS_CONFIRM_IMPORT, LNG_EXPANDED_TRACKS_CANCEL_IMPORT};
	const struct AdventureImportReviewView *view = context;
	const char *editing = selected ? view->editingValue : NULL;
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(labels[row]), row != ADVENTURE_REVIEW_CONFIRM || view->canConfirm, y, ot);
	if (row == ADVENTURE_REVIEW_INCLUDE)
	{
		ContentMenu_DrawValue(LANG_GetString(view->included ? LNG_EXPANDED_TRACKS_YES : LNG_EXPANDED_TRACKS_NO), y, ot);
	}
	else if (row == ADVENTURE_REVIEW_NAME || row == ADVENTURE_REVIEW_AUTHOR)
	{
		ContentMenu_DrawTextValue(row == ADVENTURE_REVIEW_NAME ? view->details->name : view->details->author, editing, y, ot);
	}
}

static void ContentImport_DrawAdventure(const struct AdventureImportReviewView *view, struct GameTracker *gGT, u32 *ot)
{
	const struct FullScreenMenu_Scroll scroll = {0};
	if (view->editingValue != NULL)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT), ot);
	}
	else if (view->message != NULL)
	{
		ContentMenu_DrawNotice(view->message, ot);
	}
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CONTENT_REVIEW_ADVENTURE), 0, &scroll, ADVENTURE_REVIEW_ROWS, view->row,
	                          ContentImport_DrawAdventureRow, view, gGT, ot);
}

// Uses the caller's row while open, restoring it when returning to Options.
b32 MM_CustomContent_Update(struct RectMenu *menu)
{
	if (s_customContentPage == CUSTOM_CONTENT_CLOSED)
	{
		return false;
	}
	struct GameTracker *gGT = sdata->gGT;
	uint32_t *ot = gGT->backBuffer->otMem.uiOT;
	struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	if (s_customContentPage == CUSTOM_CONTENT_CHARACTERS)
	{
		if (!MM_CustomCharacters_Update(menu, pad, gGT, ot))
		{
			s_customContentPage = CUSTOM_CONTENT_MANAGE;
			menu->rowSelected = CUSTOM_CONTENT_MANAGE_CHARACTERS;
		}
		return true;
	}
	if (MM_ContentImport_Update((u32)pad->buttonsTapped))
	{
		struct TrackImportReviewView view;
		struct CharacterImportReviewView characterView;
		struct AdventureImportReviewView adventureView;
		if (MM_TrackImport_GetReview(&view)) { CustomTracks_DrawImportReview(&view, gGT, ot); }
		else if (MM_ContentImport_GetCharacterReview(&characterView)) { ContentImport_DrawCharacters(&characterView, gGT, ot); }
		else if (MM_ContentImport_GetAdventureReview(&adventureView)) { ContentImport_DrawAdventure(&adventureView, gGT, ot); }
		else if (!MM_ContentImport_DrawLog(gGT, ot)) { FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_CONTENT_IMPORT_TITLE), MM_ContentImport_Message(), gGT, ot); }
		return true;
	}
	if (s_customContentPage == CUSTOM_CONTENT_REFRESH_RESULT)
	{
		if (FullScreenMenu_Back((u32)pad->buttonsTapped) || FullScreenMenu_Confirm((u32)pad->buttonsTapped))
		{
			s_customContentPage = CUSTOM_CONTENT_ROOT;
			menu->rowSelected = 2;
		}
		else
		{
			FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH), s_customContentRefreshMessage, gGT, ot);
		}
		return true;
	}
	if (s_customContentPage == CUSTOM_TRACKS_DETAIL)
	{
		CustomTracks_Detail(menu, pad, gGT, ot);
		return true;
	}
	if (s_customContentPage == CUSTOM_TRACKS_DELETE)
	{
		if (FullScreenMenu_Back((u32)pad->buttonsTapped)) { s_customContentPage = CUSTOM_TRACKS_DETAIL; }
		else if (FullScreenMenu_Confirm((u32)pad->buttonsTapped))
		{
			CustomTracks_CloseDetail();
			char path[CUSTOM_TRACKS_PATH_BYTES];
			const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), NATIVE_TRACK_CUSTOM_ID_BASE + s_customTracksIndex);
			int length = snprintf(path, sizeof(path), "%s/tracks", NativeAssets_GetAssetDir());
			int ok = length >= 0 && (size_t)length < sizeof(path) && NativeTrackLibrary_Delete(track, path);
			s_customContentPage = CUSTOM_TRACKS_AVAILABLE;
			int count = (int)NativeTrackRegistry_Count(NativeTrackLibrary_Current());
			menu->rowSelected = count > 0 && s_customTracksIndex >= count ? count - 1 : s_customTracksIndex;
			if (!ok) { OtherFX_Play(2, 1); s_customContentPage = CUSTOM_CONTENT_REFRESH_RESULT; snprintf(s_customContentRefreshMessage, sizeof(s_customContentRefreshMessage), "%.*s", (int)sizeof(s_customContentRefreshMessage) - 1, LANG_GetString(LNG_EXPANDED_TRACKS_DELETE_FAILED)); }
		}
		else { FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_TRACKS_DELETE), LANG_GetString(LNG_EXPANDED_TRACKS_DELETE_PROMPT), gGT, ot); }
		return true;
	}
	if (FullScreenMenu_Back((u32)pad->buttonsTapped))
	{
		if (s_customContentPage == CUSTOM_TRACKS_AVAILABLE)
		{
			menu->rowSelected = 0;
			s_customContentPage = CUSTOM_CONTENT_MANAGE;
		}
		else if (s_customContentPage == CUSTOM_CONTENT_IMPORT_FOLDER)
		{
			menu->rowSelected = CUSTOM_CONTENT_IMPORT_FOLDER_ROW;
			s_customContentPage = CUSTOM_CONTENT_IMPORT;
		}
		else if (s_customContentPage == CUSTOM_CONTENT_MANAGE || s_customContentPage == CUSTOM_CONTENT_IMPORT)
		{
			menu->rowSelected = s_customContentPage == CUSTOM_CONTENT_IMPORT ? 1 : 0;
			s_customContentPage = CUSTOM_CONTENT_ROOT;
		}
		else
		{
			s_customContentPage = CUSTOM_CONTENT_CLOSED;
			menu->rowSelected = s_customContentReturnRow;
		}
		s_customContentScroll.offset = 0;
		return true;
	}
	if (s_customContentPage == CUSTOM_TRACKS_AVAILABLE)
	{
		CustomTracks_DrawAvailable(menu, pad, gGT, ot);
		return true;
	}
	const char *rootItems[] = {LANG_GetString(LNG_EXPANDED_CONTENT_MANAGE), LANG_GetString(LNG_EXPANDED_TRACKS_IMPORT), LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH)};
	const char *manageItems[] = {
		[CUSTOM_CONTENT_MANAGE_TRACKS] = LANG_GetString(LNG_EXPANDED_CONTENT_TRACKS),
		[CUSTOM_CONTENT_MANAGE_CHARACTERS] = LANG_GetString(LNG_EXPANDED_CONTENT_CHARACTERS),
		[CUSTOM_CONTENT_MANAGE_ADVENTURES] = LANG_GetString(LNG_EXPANDED_CONTENT_ADVENTURES),
	};
	// A folder holds one track or one character.
	const char *folderItems[] = {
		[CONTENT_IMPORT_FOLDER_TRACK] = LANG_GetString(LNG_EXPANDED_CONTENT_TRACK),
		[CONTENT_IMPORT_FOLDER_CHARACTER] = LANG_GetString(LNG_EXPANDED_CONTENT_CHARACTER),
	};
	const char *importItems[] = {
		[CUSTOM_CONTENT_IMPORT_FOLDER_ROW] = LANG_GetString(LNG_EXPANDED_TRACKS_FOLDER),
		[CUSTOM_CONTENT_IMPORT_PATCH_ROW] = LANG_GetString(LNG_EXPANDED_TRACKS_XDELTA_PATCH),
	};
	if (s_customContentPage == CUSTOM_CONTENT_MANAGE || s_customContentPage == CUSTOM_CONTENT_IMPORT_FOLDER)
	{
		const bool folder = s_customContentPage == CUSTOM_CONTENT_IMPORT_FOLDER;
		const int rows = folder ? (int)len(folderItems) : (int)len(manageItems);
		FullScreenMenu_NavScroll(pad, &s_customContentScroll, &menu->rowSelected, rows);
		FullScreenMenu_DrawScreen(LANG_GetString(folder ? LNG_EXPANDED_TRACKS_FOLDER : LNG_EXPANDED_CONTENT_MANAGE), 0, &s_customContentScroll,
		                          rows, menu->rowSelected, CustomContent_DrawMenuRow, folder ? folderItems : manageItems, gGT, ot);
		if (folder && FullScreenMenu_Confirm((u32)pad->buttonsTapped))
		{
			MM_ContentImport_OpenFolder((enum ContentImportFolder)menu->rowSelected);
		}
		else if (FullScreenMenu_Confirm((u32)pad->buttonsTapped))
		{
			if (menu->rowSelected == CUSTOM_CONTENT_MANAGE_ADVENTURES)
			{
				if (s_customContentEditingEnabled)
				{
					sdata->ptrDesiredMenu = MM_AdventureLibrary_Manage(menu);
				}
			}
			else if (menu->rowSelected == CUSTOM_CONTENT_MANAGE_TRACKS)
			{
				s_customContentPage = CUSTOM_TRACKS_AVAILABLE;
				menu->rowSelected = 0;
			}
			else
			{
				s_customContentPage = CUSTOM_CONTENT_CHARACTERS;
				MM_CustomCharacters_Open(menu, s_customContentEditingEnabled);
			}
			s_customContentScroll.offset = 0;
		}
		return true;
	}
	const bool choosingImport = s_customContentPage == CUSTOM_CONTENT_IMPORT;
	const char *const *items = choosingImport ? importItems : rootItems;
	const int count = choosingImport ? (int)len(importItems) : (int)len(rootItems);
	FullScreenMenu_NavScroll(pad, &s_customContentScroll, &menu->rowSelected, count);
	FullScreenMenu_DrawScreen(LANG_GetString(choosingImport ? LNG_EXPANDED_TRACKS_IMPORT : LNG_EXPANDED_CONFIG_CUSTOM_TRACKS), 0, &s_customContentScroll, count,
	                          menu->rowSelected, CustomContent_DrawMenuRow, items, gGT, ot);
	const bool canOpen = choosingImport || menu->rowSelected == 0 || s_customContentEditingEnabled;
	if (canOpen && FullScreenMenu_Confirm((u32)pad->buttonsTapped))
	{
		if (choosingImport && menu->rowSelected == CUSTOM_CONTENT_IMPORT_FOLDER_ROW)
		{
			s_customContentPage = CUSTOM_CONTENT_IMPORT_FOLDER;
			menu->rowSelected = 0;
			s_customContentScroll.offset = 0;
		}
		else if (choosingImport)
		{
			MM_ContentImport_OpenPatch();
		}
		else if (menu->rowSelected == 2)
		{
			char path[CUSTOM_TRACKS_PATH_BYTES];
			struct NativeTrackScanResult result;
			int length = snprintf(path, sizeof(path), "%s/tracks", NativeAssets_GetAssetDir());
			if (length >= 0 && (size_t)length < sizeof(path) && NativeTrackLibrary_Refresh(path, &result))
			{
				char tracks[32], rejected[32];
				snprintf(tracks, sizeof(tracks), "%zu", result.installed);
				snprintf(rejected, sizeof(rejected), "%zu", result.rejected);
				const struct TextFormatValue values[] = {{"tracks", tracks}, {"rejected", rejected}};
				if (!TextFormat_Apply(s_customContentRefreshMessage, sizeof(s_customContentRefreshMessage),
				                      LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_SUMMARY), values, len(values)))
				{
					s_customContentRefreshMessage[0] = '\0';
				}
			}
			else
			{
				snprintf(s_customContentRefreshMessage, sizeof(s_customContentRefreshMessage), "%.*s", (int)sizeof(s_customContentRefreshMessage) - 1, LANG_GetString(LNG_EXPANDED_TRACKS_REFRESH_FAILED));
			}
			s_customContentPage = CUSTOM_CONTENT_REFRESH_RESULT;
		}
		else
		{
			s_customContentPage = menu->rowSelected == 1 ? CUSTOM_CONTENT_IMPORT : CUSTOM_CONTENT_MANAGE;
			menu->rowSelected = 0;
			s_customContentScroll.offset = 0;
		}
		return true;
	}
	return true;
}
