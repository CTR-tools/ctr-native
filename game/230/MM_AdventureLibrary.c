#include <common.h>
#include "menu-helpers/MM_ContentMenu.c"

#include <game/adventure-rules/AdventureRulesFiles.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/adventure-rules/native_adventure_library.h>
#include <platform/native_ini.h>
#include <text/text_format.h>

// The player's custom adventures. Adventure Options picks one to play or adds the new Adventure;
// Custom Content renames, edits and deletes them.

enum AdventureLibraryPurpose
{
	ADV_LIBRARY_LOAD,
	ADV_LIBRARY_SAVE,
	ADV_LIBRARY_MANAGE,
};

enum AdventureLibraryPage
{
	ADV_LIBRARY_PAGE_LIST,
	ADV_LIBRARY_PAGE_DETAILS,
	ADV_LIBRARY_PAGE_DELETE,
};

// The last row of a new entry saves it; one of the library has rules to edit and can be deleted.
enum AdventureLibraryRow
{
	ADV_LIBRARY_ROW_NAME,
	ADV_LIBRARY_ROW_AUTHOR,
	ADV_LIBRARY_ROW_SAVE,
	ADV_LIBRARY_NEW_ROW_COUNT,
	ADV_LIBRARY_ROW_CUSTOMIZE = ADV_LIBRARY_ROW_SAVE,
	ADV_LIBRARY_ROW_DELETE,
	ADV_LIBRARY_SAVED_ROW_COUNT,
};

enum
{
	ADV_LIBRARY_LIST_LINES = 2,
	ADV_LIBRARY_INDENT = 12,
	ADV_LIBRARY_NUMBER_BYTES = 16,
};

static struct
{
	enum AdventureLibraryPurpose purpose;
	enum AdventureLibraryPage page;
	struct NativeAdventureEntry *entries;
	int count;
	s16 listRow;
	s16 detailsRow;
	bool editing;
	char notice[CONTENT_MENU_NOTICE_BYTES];
	// The entry on the details page, or the new one to save with an empty ID.
	char id[NATIVE_FILE_ID_SIZE];
	bool readable;
	struct AdventureRules rules;
	struct NativeAdventureDetails details;
	struct RectMenu menu;
	struct RectMenu *returnMenu;
} s_library;

// What the new Adventure was last called, offered again when it is saved.
static struct NativeAdventureDetails s_libraryNewDetails;

// Why a rules file cannot be used.
static void AdventureLibrary_DescribeRefusal(const struct NativeAdventureRulesError *error, char *text, size_t capacity)
{
	char line[ADV_LIBRARY_NUMBER_BYTES];
	char reason[NATIVE_ADVENTURE_RULES_ERROR_SIZE];
	const bool missing = error->missingTrack[0] != '\0';
	ContentText_Copy(reason, sizeof(reason), missing ? error->missingTrack : error->message);
	snprintf(line, sizeof(line), "%d", error->line);
	const struct TextFormatValue values[] = {{"track", reason}, {"line", line}, {"reason", reason}};
	if (missing)
	{
		TextFormat_Apply(text, capacity, LANG_GetString(LNG_EXPANDED_ADVENTURE_TRACK_MISSING), values, len(values));
	}
	else if (error->line > 0)
	{
		TextFormat_Apply(text, capacity, LANG_GetString(LNG_EXPANDED_ADVENTURE_RULES_LINE), values, len(values));
	}
	else
	{
		ContentText_Copy(text, capacity, reason[0] != '\0' ? reason : LANG_GetString(LNG_EXPANDED_ADVENTURE_RULES_UNUSABLE));
	}
}

// Says what came of loading rules. The new Adventure keeps the name it was loaded with.
static bool AdventureLibrary_ReportLoad(enum AdventureRulesImport result, const struct NativeAdventureDetails *details,
                                        const struct NativeAdventureRulesError *error, char *text, size_t capacity)
{
	switch (result)
	{
	case ADV_RULES_IMPORTED:
		s_libraryNewDetails = *details;
		ContentText_Copy(text, capacity, LANG_GetString(LNG_EXPANDED_ADVENTURE_CONFIGURATION_LOADED));
		break;
	case ADV_RULES_IMPORT_UNREADABLE: AdventureLibrary_DescribeRefusal(error, text, capacity); break;
	case ADV_RULES_IMPORT_BLOCKED: ContentText_Copy(text, capacity, LANG_GetString(LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED)); break;
	}
	return result == ADV_RULES_IMPORTED;
}

void MM_AdventureLibrary_LoadFile(const char *path, char *text, size_t capacity)
{
	struct NativeAdventureDetails details;
	struct NativeAdventureRulesError error;
	const enum AdventureRulesImport result = AdventureRulesFiles_Import(path, &details, &error);
	AdventureLibrary_ReportLoad(result, &details, &error, text, capacity);
}

// ================= entries =================

static void AdventureLibrary_Notify(int text)
{
	ContentText_Copy(s_library.notice, sizeof(s_library.notice), LANG_GetString(text));
}

// Reads the folder again, staying on the entry of the details page if it is still there.
static void AdventureLibrary_Refresh(void)
{
	free(s_library.entries);
	if (!NativeAdventureLibrary_List(&s_library.entries, &s_library.count))
	{
		AdventureLibrary_Notify(LNG_EXPANDED_ADVENTURE_LIBRARY_FAILED);
	}
	for (int i = 0; i < s_library.count; i++)
	{
		if (strcmp(s_library.entries[i].id, s_library.id) == 0)
		{
			s_library.listRow = (s16)i;
		}
	}
	s_library.listRow = (s16)FullScreenMenu_ClampRow(s_library.listRow, s_library.count);
}

static void AdventureLibrary_Leave(void)
{
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = s_library.returnMenu;
}

static void AdventureLibrary_LoadEntry(const struct NativeAdventureEntry *entry)
{
	struct NativeAdventureDetails details;
	struct NativeAdventureRulesError error;
	const enum AdventureRulesImport result = AdventureRulesFiles_LoadSaved(entry->id, &details, &error);
	if (AdventureLibrary_ReportLoad(result, &details, &error, s_library.notice, sizeof(s_library.notice)))
	{
		MM_AdventureOptions_Notify(LNG_EXPANDED_ADVENTURE_CONFIGURATION_LOADED);
		AdventureLibrary_Leave();
	}
}

static void AdventureLibrary_OpenEntry(const struct NativeAdventureEntry *entry)
{
	struct NativeAdventureRulesError error;
	snprintf(s_library.id, sizeof(s_library.id), "%s", entry->id);
	s_library.readable = NativeAdventureLibrary_Load(entry->id, &s_library.rules, &s_library.details, &error) == NATIVE_ADVENTURE_RULES_OK;
	if (!s_library.readable)
	{
		AdventureLibrary_DescribeRefusal(&error, s_library.notice, sizeof(s_library.notice));
	}
	s_library.detailsRow = s_library.readable ? ADV_LIBRARY_ROW_NAME : ADV_LIBRARY_ROW_DELETE;
	s_library.page = ADV_LIBRARY_PAGE_DETAILS;
}

// Replaces the open entry's file. On failure both the file and the page stay as they were.
static bool AdventureLibrary_Replace(const struct AdventureRules *rules, const struct NativeAdventureDetails *details)
{
	if (NativeAdventureLibrary_Save(s_library.id, rules, details) != NATIVE_ADVENTURE_RULES_OK)
	{
		AdventureLibrary_Notify(LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED);
		return false;
	}
	s_library.rules = *rules;
	s_library.details = *details;
	AdventureLibrary_Refresh();
	return true;
}

static bool AdventureLibrary_ApplyRules(const struct AdventureRules *rules)
{
	return AdventureLibrary_Replace(rules, &s_library.details);
}

static void AdventureLibrary_Add(void)
{
	if (NativeAdventureLibrary_Save(s_library.id, AdventureSession_Rules(), &s_library.details) != NATIVE_ADVENTURE_RULES_OK)
	{
		AdventureLibrary_Notify(LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED);
		return;
	}
	s_libraryNewDetails = s_library.details;
	MM_AdventureOptions_Notify(LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED);
	AdventureLibrary_Leave();
}

static void AdventureLibrary_Delete(void)
{
	if (!NativeAdventureLibrary_Delete(s_library.id))
	{
		AdventureLibrary_Notify(LNG_EXPANDED_ADVENTURE_DELETE_FAILED);
		s_library.page = ADV_LIBRARY_PAGE_DETAILS;
		return;
	}
	s_library.page = ADV_LIBRARY_PAGE_LIST;
	AdventureLibrary_Refresh();
}

// ================= input =================

static void AdventureLibrary_AcceptText(const char *text)
{
	struct NativeAdventureDetails details = s_library.details;
	const bool isName = s_library.detailsRow == ADV_LIBRARY_ROW_NAME;
	if (!NativeIni_ValidText(text, NATIVE_ADVENTURE_TEXT_SIZE, !isName))
	{
		OtherFX_Play(2, 1);
		return;
	}
	snprintf(isName ? details.name : details.author, NATIVE_ADVENTURE_TEXT_SIZE, "%s", text);
	if (s_library.purpose == ADV_LIBRARY_SAVE)
	{
		s_library.details = details;
	}
	else
	{
		AdventureLibrary_Replace(&s_library.rules, &details);
	}
}

static void AdventureLibrary_PollText(void)
{
	const enum NativeTextEditResult result = NativeTextEdit_Result();
	if (result == NATIVE_TEXT_EDIT_ACTIVE)
	{
		return;
	}
	if (result == NATIVE_TEXT_EDIT_ACCEPTED)
	{
		AdventureLibrary_AcceptText(NativeTextEdit_Value());
	}
	NativeTextEdit_Close();
	s_library.editing = false;
	// The keys that ended the text are not for the menu.
	RECTMENU_ClearInput();
}

static void AdventureLibrary_EditText(void)
{
	const char *text = s_library.detailsRow == ADV_LIBRARY_ROW_NAME ? s_library.details.name : s_library.details.author;
	s_library.editing = ContentMenu_BeginTextEdit(text, NATIVE_ADVENTURE_TEXT_SIZE) != 0;
	if (!s_library.editing)
	{
		AdventureLibrary_Notify(LNG_EXPANDED_TRACKS_EDITOR_FAILED);
	}
}

static int AdventureLibrary_DetailsRows(void)
{
	return s_library.purpose == ADV_LIBRARY_SAVE ? ADV_LIBRARY_NEW_ROW_COUNT : ADV_LIBRARY_SAVED_ROW_COUNT;
}

static bool AdventureLibrary_RowEnabled(int row)
{
	if (s_library.purpose == ADV_LIBRARY_SAVE)
	{
		return row != ADV_LIBRARY_ROW_SAVE || s_library.details.name[0] != '\0';
	}
	return s_library.readable || row == ADV_LIBRARY_ROW_DELETE;
}

static void AdventureLibrary_ListInput(struct GamepadBuffer *pad, u32 tapped)
{
	struct FullScreenMenu_Scroll scroll = FullScreenMenu_GroupedScroll(ADV_LIBRARY_LIST_LINES * FULLSCREEN_MENU_ROW_SPACING);
	if (FullScreenMenu_Back(tapped))
	{
		AdventureLibrary_Leave();
		return;
	}
	if (s_library.count == 0)
	{
		return;
	}
	FullScreenMenu_NavScroll(pad, &scroll, &s_library.listRow, s_library.count);
	if (!FullScreenMenu_Confirm(tapped))
	{
		return;
	}
	const struct NativeAdventureEntry *entry = &s_library.entries[s_library.listRow];
	if (s_library.purpose == ADV_LIBRARY_LOAD)
	{
		AdventureLibrary_LoadEntry(entry);
	}
	else
	{
		AdventureLibrary_OpenEntry(entry);
	}
}

static void AdventureLibrary_ActivateRow(void)
{
	switch (s_library.detailsRow)
	{
	case ADV_LIBRARY_ROW_NAME:
	case ADV_LIBRARY_ROW_AUTHOR: AdventureLibrary_EditText(); break;
	case ADV_LIBRARY_ROW_DELETE: s_library.page = ADV_LIBRARY_PAGE_DELETE; break;
	default:
		if (s_library.purpose == ADV_LIBRARY_SAVE)
		{
			AdventureLibrary_Add();
		}
		else
		{
			RECTMENU_ClearInput();
			sdata->ptrDesiredMenu = MM_AdventureCustomize_Edit(&s_library.rules, AdventureLibrary_ApplyRules, &s_library.menu);
		}
		break;
	}
}

static void AdventureLibrary_DetailsInput(struct GamepadBuffer *pad, u32 tapped)
{
	struct FullScreenMenu_Scroll scroll = {0};
	if (FullScreenMenu_Back(tapped))
	{
		if (s_library.purpose == ADV_LIBRARY_SAVE)
		{
			AdventureLibrary_Leave();
		}
		else
		{
			s_library.page = ADV_LIBRARY_PAGE_LIST;
		}
		return;
	}
	FullScreenMenu_NavScroll(pad, &scroll, &s_library.detailsRow, AdventureLibrary_DetailsRows());
	if (AdventureLibrary_RowEnabled(s_library.detailsRow) && FullScreenMenu_Confirm(tapped))
	{
		AdventureLibrary_ActivateRow();
	}
}

static void AdventureLibrary_Input(struct GamepadBuffer *pad)
{
	const u32 tapped = (u32)pad->buttonsTapped;
	if (s_library.editing)
	{
		AdventureLibrary_PollText();
		return;
	}
	if (tapped != 0)
	{
		s_library.notice[0] = '\0';
	}
	switch (s_library.page)
	{
	case ADV_LIBRARY_PAGE_LIST: AdventureLibrary_ListInput(pad, tapped); break;
	case ADV_LIBRARY_PAGE_DETAILS: AdventureLibrary_DetailsInput(pad, tapped); break;
	case ADV_LIBRARY_PAGE_DELETE:
		if (FullScreenMenu_Back(tapped))
		{
			s_library.page = ADV_LIBRARY_PAGE_DETAILS;
		}
		else if (FullScreenMenu_Confirm(tapped))
		{
			AdventureLibrary_Delete();
		}
		break;
	}
}

// ================= drawing =================

// The name, then the author or what is wrong with the file.
static void AdventureLibrary_DrawListLine(const void *context, int line, int y, bool selected, uint32_t *ot)
{
	(void)context;
	char text[CONTENT_MENU_NOTICE_BYTES];
	const struct NativeAdventureEntry *entry = &s_library.entries[line / ADV_LIBRARY_LIST_LINES];
	const bool readable = entry->result == NATIVE_ADVENTURE_RULES_OK;
	const int x = FULLSCREEN_MENU_LABEL_X + ADV_LIBRARY_INDENT;
	const int width = FULLSCREEN_MENU_CONTENT_W - 2 * ADV_LIBRARY_INDENT;
	const u32 frame = selected ? (u32)GAME_TRACKER->timer : 0;
	if (line % ADV_LIBRARY_LIST_LINES == 0)
	{
		// A file that states no name goes by its own.
		ContentText_Copy(text, sizeof(text), entry->details.name[0] != '\0' ? entry->details.name : entry->id);
		ContentText_Scroll(text, width, FONT_SMALL, frame);
		FullScreenMenu_DrawRowLabelEnabled(text, readable || s_library.purpose == ADV_LIBRARY_MANAGE, y, ot);
	}
	else if (readable)
	{
		ContentMenu_DrawMetadata(LANG_GetString(LNG_EXPANDED_TRACKS_AUTHOR), entry->details.author, x, width, y, ot);
	}
	else
	{
		AdventureLibrary_DescribeRefusal(&entry->error, text, sizeof(text));
		ContentText_Scroll(text, width, FONT_SMALL, frame);
		DecalFont_DrawLineOT(text, x, y, FONT_SMALL, GRAY, ot);
	}
}

static void AdventureLibrary_DrawDetailsRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	static const int newLabels[ADV_LIBRARY_NEW_ROW_COUNT] = {LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_TRACKS_AUTHOR, LNG_MEMCARD_SAVE_ACTION};
	static const int savedLabels[ADV_LIBRARY_SAVED_ROW_COUNT] = {LNG_EXPANDED_TRACKS_NAME, LNG_EXPANDED_TRACKS_AUTHOR, LNG_EXPANDED_ADVENTURE_CUSTOMIZE,
	                                                            LNG_EXPANDED_ADVENTURE_DELETE};
	(void)context;
	const int label = s_library.purpose == ADV_LIBRARY_SAVE ? newLabels[row] : savedLabels[row];
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(label), AdventureLibrary_RowEnabled(row), y, ot);
	if (row != ADV_LIBRARY_ROW_NAME && row != ADV_LIBRARY_ROW_AUTHOR)
	{
		return;
	}
	if (selected && s_library.editing)
	{
		char text[NATIVE_ADVENTURE_TEXT_SIZE];
		ContentText_Copy(text, sizeof(text), NativeTextEdit_Value());
		FullScreenMenu_DrawEditableValue(text, FULLSCREEN_MENU_CONTENT_W / 2, y, ot);
		return;
	}
	ContentMenu_DrawValue(row == ADV_LIBRARY_ROW_NAME ? s_library.details.name : s_library.details.author, y, ot);
}

static void AdventureLibrary_DrawPrompt(uint32_t *ot)
{
	if (s_library.editing)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(LNG_EXPANDED_TRACKS_EDIT_PROMPT), ot);
	}
	else if (s_library.notice[0] != '\0')
	{
		ContentMenu_DrawNotice(s_library.notice, ot);
	}
}

static void AdventureLibrary_Draw(struct GameTracker *gGT)
{
	static const int titles[] = {
		[ADV_LIBRARY_LOAD] = LNG_EXPANDED_ADVENTURE_LOAD_CONFIGURATION,
		[ADV_LIBRARY_SAVE] = LNG_EXPANDED_ADVENTURE_SAVE_CONFIGURATION,
		[ADV_LIBRARY_MANAGE] = LNG_EXPANDED_CONTENT_ADVENTURES,
	};
	uint32_t *ot = gGT->backBuffer->otMem.uiOT;
	const struct FullScreenMenu_Scroll scroll = {0};
	const char *title = LANG_GetString(titles[s_library.purpose]);
	AdventureLibrary_DrawPrompt(ot);
	if (s_library.page == ADV_LIBRARY_PAGE_DELETE)
	{
		FullScreenMenu_DrawMessage(LANG_GetString(LNG_EXPANDED_ADVENTURE_DELETE), LANG_GetString(LNG_EXPANDED_TRACKS_DELETE_PROMPT), gGT, ot);
	}
	else if (s_library.page == ADV_LIBRARY_PAGE_DETAILS)
	{
		FullScreenMenu_DrawScreen(title, 0, &scroll, AdventureLibrary_DetailsRows(), s_library.detailsRow, AdventureLibrary_DrawDetailsRow, NULL, gGT, ot);
	}
	else if (s_library.count == 0)
	{
		FullScreenMenu_DrawMessage(title, LANG_GetString(LNG_EXPANDED_ADVENTURE_LIBRARY_EMPTY), gGT, ot);
	}
	else
	{
		FullScreenMenu_DrawGroupedScreen(title, ADV_LIBRARY_LIST_LINES, s_library.count, s_library.listRow, AdventureLibrary_DrawListLine, NULL, gGT, ot);
	}
}

static void MM_MenuProc_AdventureLibrary(struct RectMenu *menu)
{
	(void)menu;
	AdventureLibrary_Input(&sdata->gGamepads->gamepad[0]);
	AdventureLibrary_Draw(sdata->gGT);
}

static struct RectMenu *AdventureLibrary_Open(enum AdventureLibraryPurpose purpose, struct RectMenu *returnMenu)
{
	s_library.purpose = purpose;
	s_library.page = purpose == ADV_LIBRARY_SAVE ? ADV_LIBRARY_PAGE_DETAILS : ADV_LIBRARY_PAGE_LIST;
	s_library.returnMenu = returnMenu;
	s_library.listRow = 0;
	s_library.detailsRow = ADV_LIBRARY_ROW_NAME;
	s_library.notice[0] = '\0';
	s_library.id[0] = '\0';
	s_library.details = s_libraryNewDetails;
	if (purpose != ADV_LIBRARY_SAVE)
	{
		AdventureLibrary_Refresh();
	}
	s_library.menu = FullScreenMenu_Create(MM_MenuProc_AdventureLibrary);
	RECTMENU_ClearInput();
	return &s_library.menu;
}

struct RectMenu *MM_AdventureLibrary_Load(struct RectMenu *returnMenu)
{
	return AdventureLibrary_Open(ADV_LIBRARY_LOAD, returnMenu);
}

struct RectMenu *MM_AdventureLibrary_Save(struct RectMenu *returnMenu)
{
	return AdventureLibrary_Open(ADV_LIBRARY_SAVE, returnMenu);
}

struct RectMenu *MM_AdventureLibrary_Manage(struct RectMenu *returnMenu)
{
	return AdventureLibrary_Open(ADV_LIBRARY_MANAGE, returnMenu);
}
