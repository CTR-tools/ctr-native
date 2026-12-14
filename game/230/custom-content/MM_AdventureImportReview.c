#include <platform/adventure-rules/native_adventure_library.h>

// The adventure an imported patch plays, which joins the library once the tracks and characters
// are installed.
static struct
{
	// False when the patch has no adventure of its own.
	bool offered;
	bool included;
	int missingStop;
	bool editing;
	short row;
	struct NativeAdventureDetails details;
	struct AdventureRules rules;
} s_adventureReview;

static void AdventureImportReview_Prepare(void)
{
	const struct NativeImportAdventure *adventure = NativeContentImport_Adventure();
	s_adventureReview.offered = adventure != NULL && AdventureImport_Build(adventure, &s_adventureReview.rules) != ADV_IMPORT_UNCHANGED;
	s_adventureReview.included = true;
	s_adventureReview.editing = false;
	s_adventureReview.details = (struct NativeAdventureDetails){0};
	if (s_adventureReview.offered)
	{
		snprintf(s_adventureReview.details.name, sizeof(s_adventureReview.details.name), "%.*s", NATIVE_ADVENTURE_TEXT_SIZE - 1, adventure->name);
	}
}

static void AdventureImportReview_Enter(void)
{
	s_adventureReview.row = ADVENTURE_REVIEW_INCLUDE;
	s_contentImportState = CONTENT_IMPORT_ADVENTURE_REVIEW;
}

// The first track that is neither installed nor about to be.
static int AdventureImportReview_FindMissingStop(void)
{
	if (!s_adventureReview.offered) { return -1; }
	const struct NativeImportAdventure *adventure = NativeContentImport_Adventure();
	for (int stop = 0; stop < NATIVE_IMPORT_ADVENTURE_STOPS; stop++)
	{
		const struct NativeImportAdventureTrack *track = &adventure->stops[stop];
		if (track->retailLevel < 0 && !NativeTrackRegistry_Find(NativeTrackLibrary_Current(), track->identity, NULL) &&
		    !NativeContentImport_ReviewIncluded(track->identity))
		{
			return stop;
		}
	}
	return -1;
}

static const char *AdventureImportReview_MissingMessage(const char *missing)
{
	static char message[2 * NATIVE_IMPORT_ADVENTURE_TRACK_BYTES];
	char title[NATIVE_IMPORT_ADVENTURE_TRACK_BYTES];
	const char *format = LANG_GetString(LNG_EXPANDED_ADVENTURE_TRACK_MISSING);
	ContentText_Copy(title, sizeof(title), missing);
	const struct TextFormatValue track[] = {{"track", title}};
	return TextFormat_Apply(message, sizeof(message), format, track, len(track)) ? message : format;
}

static bool AdventureImportReview_Included(void)
{
	return s_adventureReview.offered && s_adventureReview.included && s_adventureReview.missingStop < 0;
}

// Adds the adventure to the library, after everything it plays is installed.
static enum ExpandedLngString AdventureImportReview_Save(void)
{
	char id[NATIVE_FILE_NAME_SIZE] = "";
	const enum AdventureImportResult result = AdventureImport_Build(NativeContentImport_Adventure(), &s_adventureReview.rules);
	if (result == ADV_IMPORT_BLOCKED)
	{
		return LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED;
	}
	const bool saved = result == ADV_IMPORT_READY &&
	                   NativeAdventureLibrary_Save(id, &s_adventureReview.rules, &s_adventureReview.details) == NATIVE_ADVENTURE_RULES_OK;
	return saved ? LNG_RESULT_OK : LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED;
}

bool MM_ContentImport_GetAdventureReview(struct AdventureImportReviewView *view)
{
	if (s_contentImportState != CONTENT_IMPORT_ADVENTURE_REVIEW)
	{
		return false;
	}
	*view = (struct AdventureImportReviewView){
		.details = &s_adventureReview.details,
		.editingValue = s_adventureReview.editing ? NativeTextEdit_Value() : NULL,
		.message = MM_ContentImport_ResolveMessage(s_contentImportMessage),
		.row = s_adventureReview.row,
		.included = AdventureImportReview_Included(),
	};
	if (view->message == NULL && s_adventureReview.missingStop >= 0)
	{
		view->message = AdventureImportReview_MissingMessage(NativeContentImport_Adventure()->stops[s_adventureReview.missingStop].title);
	}
	return true;
}

static void AdventureImportReview_PollText(void)
{
	const enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE)
	{
		return;
	}
	if (result == NATIVE_TEXT_EDIT_ACCEPTED)
	{
		MM_AdventureLibrary_SetText(&s_adventureReview.details, s_adventureReview.row == ADVENTURE_REVIEW_NAME, NativeTextEdit_Value());
	}
	NativeTextEdit_Close();
	s_adventureReview.editing = false;
}

static void AdventureImportReview_EditText(const char *text)
{
	s_adventureReview.editing = ContentMenu_BeginTextEdit(text, NATIVE_ADVENTURE_TEXT_SIZE) != 0;
	s_contentImportMessage = s_adventureReview.editing ? LNG_RESULT_OK : LNG_EXPANDED_TRACKS_EDITOR_FAILED;
}

static void AdventureImportReview_Update(u32 buttons)
{
	if (s_adventureReview.editing)
	{
		AdventureImportReview_PollText();
		return;
	}
	struct FullScreenMenu_Scroll scroll = {0};
	FullScreenMenu_NavTapped(buttons, &scroll, &s_adventureReview.row, ADVENTURE_REVIEW_ROWS);
	if (FullScreenMenu_Back(buttons))
	{
		MM_ContentImport_ShowReview();
		return;
	}
	if (s_adventureReview.row == ADVENTURE_REVIEW_INCLUDE && FullScreenMenu_ChoiceDirection(buttons) != 0)
	{
		const bool available = s_adventureReview.missingStop < 0;
		if (available)
		{
			s_adventureReview.included = !s_adventureReview.included;
		}
		s_contentImportMessage = LNG_RESULT_OK;
		OtherFX_Play(available ? 0 : 2, 1);
		return;
	}
	if (!FullScreenMenu_Confirm(buttons))
	{
		return;
	}
	switch (s_adventureReview.row)
	{
	case ADVENTURE_REVIEW_NAME: AdventureImportReview_EditText(s_adventureReview.details.name); break;
	case ADVENTURE_REVIEW_AUTHOR: AdventureImportReview_EditText(s_adventureReview.details.author); break;
	case ADVENTURE_REVIEW_BACK: MM_ContentImport_ShowReview(); break;
	}
}
