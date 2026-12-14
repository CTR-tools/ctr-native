#include <common.h>
#include <platform/native_assets.h>
#include <platform/native_folder_dialog.h>
#include <platform/custom-tracks/native_track_import.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-content/native_content_import.h>
#include <platform/text/native_text_edit.h>
#include <custom-tracks/track_import_view.h>
#include <custom-content/content_import_view.h>
#include <custom-characters/character_resources.h>
#include <game/adventure-rules/AdventureImport.h>
#include <text/text_format.h>
#include <stdio.h>

#include "../menu-helpers/MM_ContentMenu.c"
#include "../menu-helpers/MM_CharacterEdit.c"
#include "../menu-helpers/MM_CharacterModels.c"
#include "../menu-helpers/MM_CharacterVoices.c"

enum ContentImportState { CONTENT_IMPORT_CLOSED, CONTENT_IMPORT_CHOOSING, CONTENT_IMPORT_PATCHING, CONTENT_IMPORT_LOG, CONTENT_IMPORT_PREVIEWS, CONTENT_IMPORT_REVIEW, CONTENT_IMPORT_TRACK_REVIEW, CONTENT_IMPORT_CHARACTER_REVIEW, CONTENT_IMPORT_ADVENTURE_REVIEW, CONTENT_IMPORT_INSTALLING, CONTENT_IMPORT_DISCARDING, CONTENT_IMPORT_DISCARD_FAILED, CONTENT_IMPORT_RESULT };
static enum ContentImportState s_contentImportState;
static enum ExpandedLngString s_contentImportMessage;
/* Whether the reviewed adventure joins the library when the running job ends. */
static bool s_contentImportAddsAdventure;
/* The review's summary: every kind of content with its own review, then what to do with the import. */
enum ContentReviewRow
{
	CONTENT_REVIEW_TRACKS,
	CONTENT_REVIEW_CHARACTERS,
	CONTENT_REVIEW_ADVENTURES,
	CONTENT_REVIEW_AUTHOR,
	CONTENT_REVIEW_CONFIRM,
	CONTENT_REVIEW_CANCEL,
	CONTENT_REVIEW_ROWS,
};
static short s_contentReviewRow;
static int s_contentReviewTracks, s_contentReviewCharacters;
/* The author given to everything in the import, or empty when each keeps its own. */
static char s_contentReviewAuthor[NATIVE_ADVENTURE_TEXT_SIZE];
static bool s_contentReviewEditing;
/* Whether the author is still being written, and to how many items it has been. */
static bool s_contentReviewAuthoring;
static int s_contentReviewAuthored;
/* The import's log lines: followed while it runs, then scrolled until the user continues. */
enum { CONTENT_IMPORT_LOG_TEXT_BYTES = 96 };
static struct FullScreenMenu_Scroll s_contentImportLogScroll;
static s16 s_contentImportLogSelected;
static int s_contentImportLogResult;
static enum ContentImportSource s_contentImportSource;
/* What came of importing an adventure file, or empty. */
static char s_contentImportAdventureText[CONTENT_MENU_NOTICE_BYTES];
static const char *MM_ContentImport_ResolveMessage(enum ExpandedLngString message);
static void MM_ContentImport_ShowReview(void);

#include "MM_AdventureImportReview.c"
#include "../custom-characters/MM_CharacterImportReview.c"
#include "../custom-tracks/MM_TrackImportReview.c"

static void MM_ContentImport_ReviewClose(void)
{
	CharacterImportReview_Close();
	TrackImportReview_Close();
	NativeTextEdit_Close();
}

void MM_ContentImport_Reset(void)
{
	if (s_contentImportState == CONTENT_IMPORT_PREVIEWS || s_contentImportState == CONTENT_IMPORT_REVIEW ||
	    s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW || s_contentImportState == CONTENT_IMPORT_CHARACTER_REVIEW || s_contentImportState == CONTENT_IMPORT_ADVENTURE_REVIEW ||
	    s_contentImportState == CONTENT_IMPORT_LOG)
	{
		MM_ContentImport_ReviewClose();
		NativeContentImport_ReviewDiscard();
	}
	else if (s_contentImportState == CONTENT_IMPORT_PATCHING || s_contentImportState == CONTENT_IMPORT_INSTALLING || s_contentImportState == CONTENT_IMPORT_DISCARDING)
	{
		NativeContentImport_Shutdown();
		MM_ContentImport_ReviewClose();
	}
	s_contentImportState = CONTENT_IMPORT_CLOSED;
}

static const char *MM_ContentImport_ResolveMessage(enum ExpandedLngString message)
{
	if (message == LNG_RESULT_OK) { return NULL; }
	if (message == LNG_EXPANDED_PATCH_READY_COUNT || message == LNG_EXPANDED_PATCH_IMPORTED_MUSIC_COUNT ||
	    message == LNG_RESULT_SKIPPED)
	{
		static char result[256];
		char tracks[32], skipped[32];
		snprintf(tracks, sizeof(tracks), "%d", NativeContentImport_ResultCount());
		snprintf(skipped, sizeof(skipped), "%d", NativeContentImport_SkippedMusicCount());
		const struct TextFormatValue values[] = {{"tracks", tracks}, {"skipped_music", skipped}};
		int key = message == LNG_RESULT_SKIPPED ? LNG_EXPANDED_PATCH_IMPORTED_SKIPPED : message;
		if (!TextFormat_Apply(result, sizeof(result), LANG_GetString(key), values, len(values)))
		{
			return LANG_GetString(key);
		}
		return result;
	}
	return LANG_GetString(message);
}

static void MM_ContentImport_ShowReview(void)
{
	// Only the detail pages change the selection.
	s_contentReviewTracks = MM_TrackImport_IncludedCount();
	s_contentReviewCharacters = (int)NativeContentImport_IncludedCharacterCount();
	s_adventureReview.missingStop = AdventureImportReview_FindMissingStop();
	s_contentImportMessage = NativeContentImport_TrackError();
	s_contentImportState = CONTENT_IMPORT_REVIEW;
}

static void MM_ContentImport_ReviewOpen(void)
{
	AdventureImportReview_Prepare();
	CharacterImportReview_Prepare();
	const bool tracks = NativeContentImport_ReviewTrackCount() != 0;
	const bool characters = NativeContentImport_CharacterCount() != 0;
	if (tracks ? !TrackImportReview_Open() : !characters && !s_adventureReview.offered)
	{
		s_contentImportMessage = tracks ? LNG_EXPANDED_TRACKS_REVIEW_FAILED : NativeContentImport_EmptyReviewError();
		MM_ContentImport_ReviewClose();
		s_contentImportState = NativeContentImport_ReviewDiscard() ? CONTENT_IMPORT_RESULT : CONTENT_IMPORT_DISCARD_FAILED;
		if (s_contentImportState == CONTENT_IMPORT_DISCARD_FAILED) { s_contentImportMessage = LNG_EXPANDED_TRACKS_CLEANUP_FAILED; }
		return;
	}
	s_contentReviewAuthor[0] = '\0';
	s_contentReviewEditing = s_contentReviewAuthoring = false;
	s_contentReviewRow = tracks ? CONTENT_REVIEW_TRACKS : characters ? CONTENT_REVIEW_CHARACTERS : CONTENT_REVIEW_ADVENTURES;
	MM_ContentImport_ShowReview();
}

static void MM_ContentImport_Discard(void)
{
	// A running capture holds files open in the folder about to be removed.
	TrackImportPreviews_Interrupt();
	s_contentImportAddsAdventure = false;
	if (NativeContentImport_ReviewDiscardStart())
	{
		MM_ContentImport_ReviewClose();
		s_contentImportState = CONTENT_IMPORT_DISCARDING;
	}
	else { s_contentImportMessage = LNG_EXPANDED_TRACKS_DISCARD_FAILED; }
}

// The reviewed folder cannot move while a capture is using it.
static void MM_ContentImport_Commit(void)
{
	s_contentImportAddsAdventure = AdventureImportReview_Included();
	if (s_previewPending)
	{
		s_contentImportState = CONTENT_IMPORT_PREVIEWS;
	}
	else if (NativeContentImport_ReviewCommitStart())
	{
		s_contentImportState = CONTENT_IMPORT_INSTALLING;
	}
	else { s_contentImportMessage = LNG_EXPANDED_TRACKS_START_FAILED; }
}

static bool ContentReview_HasInstallables(void)
{
	return s_contentReviewTracks != 0 || s_contentReviewCharacters != 0;
}

static bool ContentImport_HasSelection(void)
{
	return ContentReview_HasInstallables() || AdventureImportReview_Included();
}

// Ends a job that the reviewed adventure was waiting for, with `done` as its result.
static void ContentImport_AddAdventure(enum ExpandedLngString done)
{
	if (!s_contentImportAddsAdventure) { return; }
	const enum ExpandedLngString error = AdventureImportReview_Save();
	s_contentImportAddsAdventure = false;
	s_contentImportMessage = error != LNG_RESULT_OK ? error : done;
}

static void ContentReview_Confirm(void)
{
	if (!ContentImport_HasSelection())
	{
		s_contentImportMessage = LNG_EXPANDED_CONTENT_SELECT_ONE;
		OtherFX_Play(2, 1);
	}
	else if (!ContentReview_HasInstallables())
	{
		// The adventure alone has nothing to install.
		MM_ContentImport_Discard();
		s_contentImportAddsAdventure = s_contentImportState == CONTENT_IMPORT_DISCARDING;
	}
	else { MM_ContentImport_Commit(); }
}

static int ContentReview_IncludedCount(int row)
{
	return row == CONTENT_REVIEW_TRACKS ? s_contentReviewTracks :
	       row == CONTENT_REVIEW_CHARACTERS ? s_contentReviewCharacters : AdventureImportReview_Included();
}

static int ContentReview_TotalCount(int row)
{
	return row == CONTENT_REVIEW_TRACKS ? (int)NativeTrackRegistry_Count(s_trackReviewRegistry) :
	       row == CONTENT_REVIEW_CHARACTERS ? (int)NativeContentImport_CharacterCount() : s_adventureReview.offered;
}

static void ContentReview_Enter(int row)
{
	if (ContentReview_TotalCount(row) == 0)
	{
		OtherFX_Play(2, 1);
		return;
	}
	s_contentImportMessage = LNG_RESULT_OK;
	switch (row)
	{
	case CONTENT_REVIEW_TRACKS: TrackImportReview_Enter(); break;
	case CONTENT_REVIEW_CHARACTERS: CharacterImportReview_Enter(); break;
	case CONTENT_REVIEW_ADVENTURES: AdventureImportReview_Enter(); break;
	}
}

static void ContentReview_AuthorFailed(void)
{
	s_contentReviewAuthor[0] = '\0';
	s_contentReviewAuthoring = false;
	s_contentImportMessage = LNG_EXPANDED_PATCH_WRITE_METADATA_FAILED;
	OtherFX_Play(2, 1);
}

// Replaces every author; an empty one leaves them as they are.
static void ContentReview_SetAuthor(const char *author)
{
	snprintf(s_contentReviewAuthor, sizeof(s_contentReviewAuthor), "%s", author);
	s_contentImportMessage = LNG_RESULT_OK;
	s_contentReviewAuthored = 0;
	s_contentReviewAuthoring = author[0] != '\0';
	if (s_contentReviewAuthoring && !MM_AdventureLibrary_SetText(&s_adventureReview.details, false, author))
	{
		ContentReview_AuthorFailed();
	}
}

// Each item has a file to write, so a few are done in every frame: first the tracks, then the characters.
static void ContentReview_ApplyAuthor(void)
{
	enum { ITEMS_PER_FRAME = 3 };
	const int tracks = ContentReview_TotalCount(CONTENT_REVIEW_TRACKS);
	const int total = tracks + ContentReview_TotalCount(CONTENT_REVIEW_CHARACTERS);
	for (int i = 0; i < ITEMS_PER_FRAME && s_contentReviewAuthored < total; i++)
	{
		const int item = s_contentReviewAuthored++;
		if (!(item < tracks ? TrackImportReview_SetAuthor(item, s_contentReviewAuthor) :
		                      CharacterImportReview_SetAuthor((size_t)(item - tracks), s_contentReviewAuthor)))
		{
			ContentReview_AuthorFailed();
			return;
		}
	}
	s_contentReviewAuthoring = s_contentReviewAuthored < total;
}

static void ContentReview_PollAuthor(void)
{
	const enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE)
	{
		return;
	}
	if (result == NATIVE_TEXT_EDIT_ACCEPTED)
	{
		ContentReview_SetAuthor(NativeTextEdit_Value());
	}
	NativeTextEdit_Close();
	s_contentReviewEditing = false;
}

static void ContentReview_EditAuthor(void)
{
	s_contentReviewEditing = ContentMenu_BeginTextEdit(s_contentReviewAuthor, sizeof(s_contentReviewAuthor)) != 0;
	s_contentImportMessage = s_contentReviewEditing ? LNG_RESULT_OK : LNG_EXPANDED_TRACKS_EDITOR_FAILED;
}

static void ContentReview_Update(u32 buttons)
{
	if (s_contentReviewEditing)
	{
		ContentReview_PollAuthor();
		return;
	}
	if (s_contentReviewAuthoring)
	{
		ContentReview_ApplyAuthor();
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_contentReviewRow, CONTENT_REVIEW_ROWS);
	if (FullScreenMenu_Back(buttons))
	{
		// One press too many while leaving a review must not lose the import.
		s_contentReviewRow = CONTENT_REVIEW_CANCEL;
		return;
	}
	if (!FullScreenMenu_Confirm(buttons))
	{
		return;
	}
	switch (s_contentReviewRow)
	{
	case CONTENT_REVIEW_AUTHOR: ContentReview_EditAuthor(); break;
	case CONTENT_REVIEW_CONFIRM: ContentReview_Confirm(); break;
	case CONTENT_REVIEW_CANCEL: MM_ContentImport_Discard(); break;
	default: ContentReview_Enter(s_contentReviewRow); break;
	}
}

static void ContentReview_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)context;
	(void)selected;
	static const int labels[CONTENT_REVIEW_ROWS] = {LNG_EXPANDED_CONTENT_TRACKS, LNG_EXPANDED_CONTENT_CHARACTERS, LNG_EXPANDED_CONTENT_ADVENTURES,
	                                                LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_TRACKS_CONFIRM_IMPORT, LNG_EXPANDED_TRACKS_CANCEL_IMPORT};
	const char *label = LANG_GetString(labels[row]);
	if (row == CONTENT_REVIEW_AUTHOR)
	{
		FullScreenMenu_DrawRowLabel(label, y, ot);
		ContentMenu_DrawTextValue(s_contentReviewAuthor, s_contentReviewEditing ? NativeTextEdit_Value() : NULL, y, ot);
		return;
	}
	if (row >= CONTENT_REVIEW_CONFIRM)
	{
		FullScreenMenu_DrawRowLabelEnabled(label, row != CONTENT_REVIEW_CONFIRM || ContentImport_HasSelection(), y, ot);
		return;
	}
	const int total = ContentReview_TotalCount(row);
	char count[32];
	snprintf(count, sizeof(count), "%d / %d", ContentReview_IncludedCount(row), total);
	FullScreenMenu_DrawRowLabelEnabled(label, total != 0, y, ot);
	FullScreenMenu_DrawValueTextColored(count, y, total != 0 ? WHITE : GRAY, ot);
}

bool MM_ContentImport_DrawReview(struct GameTracker *gGT, uint32_t *ot)
{
	if (s_contentImportState != CONTENT_IMPORT_REVIEW)
	{
		return false;
	}
	const struct FullScreenMenu_Scroll scroll = {0};
	const char *message = MM_ContentImport_ResolveMessage(s_contentImportMessage);
	if (s_contentReviewEditing) { message = LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT); }
	else if (message == NULL) { message = TrackImportPreviews_Progress(); }
	if (message != NULL) { ContentMenu_DrawNotice(message, ot); }
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_TRACKS_REVIEW_IMPORT), 0, &scroll, CONTENT_REVIEW_ROWS, s_contentReviewRow,
	                          ContentReview_DrawRow, NULL, gGT, ot);
	return true;
}

void MM_ContentImport_Open(enum ContentImportSource source)
{
	const bool patch = source == CONTENT_IMPORT_PATCH;
	const bool adventure = source == CONTENT_IMPORT_ADVENTURE_FILE;
	const int opened = patch ? NativeFileDialog_OpenPatch() : adventure ? NativeFileDialog_OpenAdventureRules() : NativeFolderDialog_Open();
	s_contentImportSource = source;
	s_contentImportAdventureText[0] = '\0';
	s_contentImportState = opened ? CONTENT_IMPORT_CHOOSING : CONTENT_IMPORT_RESULT;
	s_contentImportMessage = patch ? LNG_EXPANDED_TRACKS_PATCH_DIALOG_FAILED :
	                         adventure ? LNG_EXPANDED_ADVENTURE_DIALOG_FAILED : LNG_EXPANDED_TRACKS_FOLDER_DIALOG_FAILED;
}

static void MM_ContentImport_PrepareFolder(const char *path)
{
	enum ExpandedLngString error = s_contentImportSource == CONTENT_IMPORT_CHARACTER_FOLDER ?
	    NativeContentImport_PrepareCharacterFolder(NativeAssets_GetAssetDir(), path, CustomCharacter_ImportSource) :
	    NativeContentImport_PrepareFolder(NativeAssets_GetAssetDir(), path, VehPhysForce_IsSlowTerrainType);
	if (error == LNG_RESULT_OK) { MM_ContentImport_ReviewOpen(); }
	else { s_contentImportMessage = error; s_contentImportState = CONTENT_IMPORT_RESULT; }
}

static void MM_ContentImport_StartPatch(const char *path)
{
	if (NativeContentImport_StartReview(NativeAssets_GetAssetDir(), path, CustomCharacter_ImportSource, VehPhysForce_IsSlowTerrainType))
	{
		s_contentImportState = CONTENT_IMPORT_PATCHING;
	}
	else
	{
		s_contentImportState = CONTENT_IMPORT_RESULT;
		s_contentImportMessage = LNG_EXPANDED_TRACKS_START_PATCH_FAILED;
	}
}

static void MM_ContentImport_UseSelection(const char *path)
{
	switch (s_contentImportSource)
	{
	case CONTENT_IMPORT_TRACK_FOLDER:
	case CONTENT_IMPORT_CHARACTER_FOLDER: MM_ContentImport_PrepareFolder(path); break;
	case CONTENT_IMPORT_PATCH: MM_ContentImport_StartPatch(path); break;
	case CONTENT_IMPORT_ADVENTURE_FILE:
		MM_AdventureLibrary_ImportFile(path, s_contentImportAdventureText, sizeof(s_contentImportAdventureText));
		s_contentImportState = CONTENT_IMPORT_RESULT;
		break;
	}
}

// Opens the review of a successful patch import, or shows why it failed.
static void MM_ContentImport_FinishPatching(int result)
{
	if (result > 0) { MM_ContentImport_ReviewOpen(); }
	else { s_contentImportState = CONTENT_IMPORT_RESULT; }
}

// Keeps the newest log line selected, so the list follows the import.
static void MM_ContentImport_FollowLog(void)
{
	const int count = (int)NativeContentImport_LogCount();
	s_contentImportLogSelected = (s16)(count - 1);
	FullScreenMenu_FollowScroll(&s_contentImportLogScroll, &s_contentImportLogSelected, count);
}

static void MM_ContentImport_LogRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)context;
	(void)selected;
	static char text[CONTENT_IMPORT_LOG_TEXT_BYTES];
	char count[16];
	snprintf(count, sizeof(count), "%d", NativeContentImport_LogValue((size_t)row));
	const struct TextFormatValue values[] = {{"count", count}};
	const char *format = LANG_GetString(NativeContentImport_LogMessage((size_t)row));
	if (!TextFormat_Apply(text, sizeof(text), format, values, len(values))) { snprintf(text, sizeof(text), "%s", format); }
	FullScreenMenu_DrawRowLabel(text, y, ot);
}

bool MM_ContentImport_DrawLog(struct GameTracker *gGT, uint32_t *ot)
{
	const int count = (int)NativeContentImport_LogCount();
	if ((s_contentImportState != CONTENT_IMPORT_PATCHING && s_contentImportState != CONTENT_IMPORT_LOG) || count == 0)
	{
		return false;
	}
	if (s_contentImportState == CONTENT_IMPORT_LOG)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_CONTENT_IMPORT_CONTINUE), ot);
	}
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_CONTENT_IMPORT_TITLE), 0, &s_contentImportLogScroll, count,
	                          s_contentImportLogSelected, MM_ContentImport_LogRow, NULL, gGT, ot);
	return true;
}

int MM_ContentImport_Update(u32 buttons)
{
	if (s_contentImportState == CONTENT_IMPORT_CLOSED)
	{
		return 0;
	}
	if (s_contentImportState == CONTENT_IMPORT_CHOOSING)
	{
		enum NativeFolderDialogResult result = NativeFolderDialog_Result();
		if (result == NATIVE_FOLDER_DIALOG_SELECTED)
		{
			MM_ContentImport_UseSelection(NativeFolderDialog_Path());
		}
		else if (result == NATIVE_FOLDER_DIALOG_CANCELLED)
		{
			s_contentImportState = CONTENT_IMPORT_CLOSED;
			OtherFX_Play(2, 1);
		}
		else if (result == NATIVE_FOLDER_DIALOG_ERROR)
		{
			s_contentImportState = CONTENT_IMPORT_RESULT;
			s_contentImportMessage = s_contentImportSource == CONTENT_IMPORT_ADVENTURE_FILE ? LNG_EXPANDED_ADVENTURE_DIALOG_FAILED : LNG_EXPANDED_TRACKS_DIALOG_FAILED;
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_PATCHING)
	{
		if ((buttons & (BTN_TRIANGLE | BTN_START)) != 0)
		{
			NativeContentImport_Cancel();
		}
		int result = NativeContentImport_Poll();
		if (result != 0)
		{
			s_contentImportMessage = NativeContentImport_Message();
			if (s_contentImportMessage != LNG_EXPANDED_PATCH_CANCELLED && NativeContentImport_LogCount() != 0)
			{
				s_contentImportLogResult = result;
				s_contentImportState = CONTENT_IMPORT_LOG;
			}
			else { MM_ContentImport_FinishPatching(result); }
		}
		MM_ContentImport_FollowLog();
	}
	else if (s_contentImportState == CONTENT_IMPORT_LOG)
	{
		FullScreenMenu_NavTapped(buttons, &s_contentImportLogScroll, &s_contentImportLogSelected, (int)NativeContentImport_LogCount());
		if (FullScreenMenu_Confirm(buttons)) { MM_ContentImport_FinishPatching(s_contentImportLogResult); }
	}
	else if (s_contentImportState == CONTENT_IMPORT_PREVIEWS)
	{
		TrackImportPreviews_Update();
		if (FullScreenMenu_Back(buttons)) { MM_ContentImport_ShowReview(); }
		else if (!s_previewPending)
		{
			MM_ContentImport_ShowReview();
			MM_ContentImport_Commit();
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_REVIEW)
	{
		ContentReview_Update(buttons);
		if (s_contentImportState == CONTENT_IMPORT_REVIEW) { TrackImportPreviews_Update(); }
	}
	else if (s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW)
	{
		MM_TrackImport_ReviewUpdate(buttons);
		if (s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW)
		{
			MM_TrackImport_PreviewMusic();
			TrackImportPreviews_Update();
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_CHARACTER_REVIEW)
	{
		ContentImport_UpdateCharacter(buttons);
		if (s_contentImportState == CONTENT_IMPORT_CHARACTER_REVIEW) { TrackImportPreviews_Update(); }
	}
	else if (s_contentImportState == CONTENT_IMPORT_ADVENTURE_REVIEW)
	{
		AdventureImportReview_Update(buttons);
		if (s_contentImportState == CONTENT_IMPORT_ADVENTURE_REVIEW) { TrackImportPreviews_Update(); }
	}
	else if (s_contentImportState == CONTENT_IMPORT_INSTALLING)
	{
		int result = NativeContentImport_Poll();
		if (result != 0)
		{
			s_contentImportMessage = NativeContentImport_Message();
			if (result < 0 && NativeContentImport_ReviewDirectory() != NULL)
			{
				s_contentImportState = CONTENT_IMPORT_REVIEW;
			}
			else
			{
				struct NativeTrackRegistry *replacement = NativeContentImport_TakeRegistry();
				if (replacement != NULL) { NativeTrackLibrary_Replace(replacement); }
				if (result > 0)
				{
					CharacterImportReview_RefreshInstalled();
					ContentImport_AddAdventure(s_contentImportMessage);
				}
				MM_ContentImport_ReviewClose();
				s_contentImportState = CONTENT_IMPORT_RESULT;
			}
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_DISCARDING)
	{
		int result = NativeContentImport_Poll();
		if (result < 0 && NativeContentImport_ReviewDirectory() != NULL)
		{
			s_contentImportMessage = LNG_EXPANDED_TRACKS_CLEANUP_FAILED;
			s_contentImportState = CONTENT_IMPORT_DISCARD_FAILED;
		}
		else if (result != 0)
		{
			s_contentImportMessage = NativeContentImport_Message();
			ContentImport_AddAdventure(LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED);
			s_contentImportState = CONTENT_IMPORT_RESULT;
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_DISCARD_FAILED)
	{
		if (FullScreenMenu_Confirm(buttons) && NativeContentImport_ReviewDiscardStart())
		{
			s_contentImportState = CONTENT_IMPORT_DISCARDING;
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_RESULT && !MusicPreview_Busy() && (buttons & (BTN_CROSS | BTN_CIRCLE | BTN_TRIANGLE | BTN_START)) != 0)
	{
		OtherFX_Play((buttons & (BTN_TRIANGLE | BTN_START)) != 0 ? 2 : 1, 1);
		s_contentImportState = CONTENT_IMPORT_CLOSED;
	}
	return 1;
}

const char *MM_ContentImport_Message(void)
{
	if (s_contentImportState == CONTENT_IMPORT_PREVIEWS) { return TrackImportPreviews_Message(); }
	if (s_contentImportState == CONTENT_IMPORT_PATCHING || s_contentImportState == CONTENT_IMPORT_INSTALLING || s_contentImportState == CONTENT_IMPORT_DISCARDING)
	{
		return MM_ContentImport_ResolveMessage(NativeContentImport_Message());
	}
	if (s_contentImportState == CONTENT_IMPORT_RESULT && s_contentImportAdventureText[0] != '\0')
	{
		// A refusal can name a track or a field of any length.
		static char text[CONTENT_MENU_NOTICE_BYTES];
		snprintf(text, sizeof(text), "%s", s_contentImportAdventureText);
		ContentText_Scroll(text, FULLSCREEN_MENU_CONTENT_W, FONT_SMALL, (u32)sdata->gGT->timer);
		return text;
	}
	static const int choose[] = {
		[CONTENT_IMPORT_TRACK_FOLDER] = LNG_EXPANDED_TRACKS_CHOOSE_FOLDER,
		[CONTENT_IMPORT_CHARACTER_FOLDER] = LNG_EXPANDED_CONTENT_CHOOSE_CHARACTER_FOLDER,
		[CONTENT_IMPORT_PATCH] = LNG_EXPANDED_TRACKS_CHOOSE_PATCH,
		[CONTENT_IMPORT_ADVENTURE_FILE] = LNG_EXPANDED_ADVENTURE_CHOOSE_FILE,
	};
	return s_contentImportState == CONTENT_IMPORT_CHOOSING ? LANG_GetString(choose[s_contentImportSource]) :
	       (s_contentImportState == CONTENT_IMPORT_RESULT || s_contentImportState == CONTENT_IMPORT_DISCARD_FAILED) ? MM_ContentImport_ResolveMessage(s_contentImportMessage) : "";
}
