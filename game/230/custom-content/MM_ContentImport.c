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

enum ContentImportState { CONTENT_IMPORT_CLOSED, CONTENT_IMPORT_CHOOSING, CONTENT_IMPORT_PATCHING, CONTENT_IMPORT_LOG, CONTENT_IMPORT_PREVIEWS, CONTENT_IMPORT_REVIEW, CONTENT_IMPORT_CHARACTER_REVIEW, CONTENT_IMPORT_ADVENTURE_REVIEW, CONTENT_IMPORT_INSTALLING, CONTENT_IMPORT_DISCARDING, CONTENT_IMPORT_DISCARD_FAILED, CONTENT_IMPORT_RESULT };
static enum ContentImportState s_contentImportState;
/* The review that was confirmed, to return to while installation waits for the previews or if it fails. */
static enum ContentImportState s_contentImportWaiting;
static enum ExpandedLngString s_contentImportMessage;
/* Whether the reviewed adventure joins the library when the running job ends. */
static bool s_contentImportAddsAdventure;
/* The import's log lines: followed while it runs, then scrolled until the user continues. */
enum { CONTENT_IMPORT_LOG_TEXT_BYTES = 96 };
static struct FullScreenMenu_Scroll s_contentImportLogScroll;
static s16 s_contentImportLogSelected;
static int s_contentImportLogResult;
static bool s_contentImportIsPatch;
static enum ContentImportFolder s_contentImportFolder;
static void MM_ContentImport_ReviewClose(void);
static const char *MM_ContentImport_ResolveMessage(enum ExpandedLngString message);
static void MM_ContentImport_Discard(void);
static void MM_ContentImport_ConfirmReview(void);
static bool ContentImport_HasSelection(void);
static int MM_TrackImport_IncludedCount(void);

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
	    s_contentImportState == CONTENT_IMPORT_CHARACTER_REVIEW || s_contentImportState == CONTENT_IMPORT_ADVENTURE_REVIEW ||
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

static void MM_ContentImport_OpenCharacterReview(void)
{
	CharacterImportReview_Open();
	s_contentImportMessage = NativeContentImport_TrackError();
	s_contentImportState = CONTENT_IMPORT_CHARACTER_REVIEW;
}

static void MM_ContentImport_ReviewOpen(void)
{
	AdventureImportReview_Prepare();
	CharacterImportReview_Prepare();
	if (NativeContentImport_ReviewTrackCount() == 0 && NativeContentImport_CharacterCount() != 0)
	{
		MM_ContentImport_OpenCharacterReview();
		return;
	}
	if (!TrackImportReview_Open())
	{
		MM_ContentImport_ReviewClose();
		NativeContentImport_ReviewDiscard();
		s_contentImportMessage = LNG_EXPANDED_TRACKS_REVIEW_FAILED;
		s_contentImportState = CONTENT_IMPORT_RESULT;
		return;
	}
	s_contentImportMessage = LNG_RESULT_OK;
	s_contentImportState = CONTENT_IMPORT_REVIEW;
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
	s_contentImportWaiting = s_contentImportState;
	s_contentImportAddsAdventure = AdventureImportReview_Included();
	if (s_previewPending)
	{
		s_contentImportState = CONTENT_IMPORT_PREVIEWS;
	}
	else if (NativeContentImport_ReviewCommitStart())
	{
		if (s_contentImportState == CONTENT_IMPORT_REVIEW) { MusicPreview_Restore(); }
		s_contentImportState = CONTENT_IMPORT_INSTALLING;
	}
	else { s_contentImportMessage = LNG_EXPANDED_TRACKS_START_FAILED; }
}

static bool ContentImport_HasSelection(void)
{
	return NativeContentImport_IncludedCharacterCount() != 0 || MM_TrackImport_IncludedCount() != 0 || AdventureImportReview_Included();
}

// Ends a job that the reviewed adventure was waiting for, with `done` as its result.
static void ContentImport_AddAdventure(enum ExpandedLngString done)
{
	if (!s_contentImportAddsAdventure) { return; }
	const enum ExpandedLngString error = AdventureImportReview_Save();
	s_contentImportAddsAdventure = false;
	s_contentImportMessage = error != LNG_RESULT_OK ? error : done;
}

// Every review leads to the next one: tracks, characters, adventure. The last installs them all.
static void MM_ContentImport_ConfirmReview(void)
{
	const bool hasCharacters = NativeContentImport_CharacterCount() != 0;
	if (s_contentImportState == CONTENT_IMPORT_REVIEW && hasCharacters)
	{
		MusicPreview_Restore();
		MM_ContentImport_OpenCharacterReview();
	}
	else if (s_contentImportState != CONTENT_IMPORT_ADVENTURE_REVIEW && s_adventureReview.offered)
	{
		MusicPreview_Restore();
		s_contentImportMessage = LNG_RESULT_OK;
		s_contentImportState = CONTENT_IMPORT_ADVENTURE_REVIEW;
	}
	else if (!ContentImport_HasSelection())
	{
		s_contentImportMessage = hasCharacters || s_adventureReview.offered ? LNG_EXPANDED_CONTENT_SELECT_ONE : LNG_EXPANDED_TRACKS_SELECT_ONE;
		OtherFX_Play(2, 1);
	}
	else if (NativeContentImport_IncludedCharacterCount() == 0 && MM_TrackImport_IncludedCount() == 0)
	{
		// The adventure alone has nothing to install.
		MM_ContentImport_Discard();
		s_contentImportAddsAdventure = s_contentImportState == CONTENT_IMPORT_DISCARDING;
	}
	else { MM_ContentImport_Commit(); }
}

void MM_ContentImport_OpenFolder(enum ContentImportFolder folder)
{
	s_contentImportIsPatch = false;
	s_contentImportFolder = folder;
	if (NativeFolderDialog_Open())
	{
		s_contentImportState = CONTENT_IMPORT_CHOOSING;
	}
	else
	{
		s_contentImportState = CONTENT_IMPORT_RESULT;
		s_contentImportMessage = LNG_EXPANDED_TRACKS_FOLDER_DIALOG_FAILED;
	}
}

void MM_ContentImport_OpenPatch(void)
{
	s_contentImportIsPatch = true;
	if (NativeFileDialog_OpenPatch())
	{
		s_contentImportState = CONTENT_IMPORT_CHOOSING;
	}
	else
	{
		s_contentImportState = CONTENT_IMPORT_RESULT;
		s_contentImportMessage = LNG_EXPANDED_TRACKS_PATCH_DIALOG_FAILED;
	}
}

static void MM_ContentImport_PrepareFolder(const char *path)
{
	enum ExpandedLngString error = s_contentImportFolder == CONTENT_IMPORT_FOLDER_CHARACTER ?
	    NativeContentImport_PrepareCharacterFolder(NativeAssets_GetAssetDir(), path, CustomCharacter_ImportSource) :
	    NativeContentImport_PrepareFolder(NativeAssets_GetAssetDir(), path);
	if (error == LNG_RESULT_OK) { MM_ContentImport_ReviewOpen(); }
	else { s_contentImportMessage = error; s_contentImportState = CONTENT_IMPORT_RESULT; }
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
			if (s_contentImportIsPatch)
			{
				if (NativeContentImport_StartReview(NativeAssets_GetAssetDir(), NativeFolderDialog_Path(), CustomCharacter_ImportSource))
				{
					s_contentImportState = CONTENT_IMPORT_PATCHING;
				}
				else
				{
					s_contentImportState = CONTENT_IMPORT_RESULT;
					s_contentImportMessage = LNG_EXPANDED_TRACKS_START_PATCH_FAILED;
				}
			}
			else
			{
				MM_ContentImport_PrepareFolder(NativeFolderDialog_Path());
			}
		}
		else if (result == NATIVE_FOLDER_DIALOG_CANCELLED)
		{
			s_contentImportState = CONTENT_IMPORT_CLOSED;
			OtherFX_Play(2, 1);
		}
		else if (result == NATIVE_FOLDER_DIALOG_ERROR)
		{
			s_contentImportState = CONTENT_IMPORT_RESULT;
			s_contentImportMessage = LNG_EXPANDED_TRACKS_DIALOG_FAILED;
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
		if (FullScreenMenu_Back(buttons)) { s_contentImportState = s_contentImportWaiting; }
		else if (!s_previewPending)
		{
			s_contentImportState = s_contentImportWaiting;
			MM_ContentImport_Commit();
		}
	}
	else if (s_contentImportState == CONTENT_IMPORT_REVIEW)
	{
		MM_TrackImport_ReviewUpdate(buttons);
		if (s_contentImportState == CONTENT_IMPORT_REVIEW)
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
				s_contentImportState = s_contentImportWaiting;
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
	const int choose = s_contentImportIsPatch ? LNG_EXPANDED_TRACKS_CHOOSE_PATCH :
	                   s_contentImportFolder == CONTENT_IMPORT_FOLDER_CHARACTER ? LNG_EXPANDED_CONTENT_CHOOSE_CHARACTER_FOLDER : LNG_EXPANDED_TRACKS_CHOOSE_FOLDER;
	return s_contentImportState == CONTENT_IMPORT_CHOOSING ? LANG_GetString(choose) :
	       (s_contentImportState == CONTENT_IMPORT_RESULT || s_contentImportState == CONTENT_IMPORT_DISCARD_FAILED) ? MM_ContentImport_ResolveMessage(s_contentImportMessage) : "";
}
