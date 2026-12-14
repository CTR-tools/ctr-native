#include <shared/ctr_test.h>
#include <string.h>
#include <common.h>

struct sData sdata_static;
struct Data data;

void RECTMENU_ClearInput(void) {}
int OtherFX_Play(u32 soundID, int flags) { (void)soundID; (void)flags; return 0; }
const char *LANG_GetString(s32 index)
{
	switch (index)
	{
	case LNG_EXPANDED_ADVENTURE_TRACK_MISSING: return "MISSING {track}";
	case LNG_EXPANDED_ADVENTURE_RULES_LINE: return "LINE {line}: {reason}";
	case LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED: return "BLOCKED";
	case LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED: return "SAVED";
	default: return "TEXT";
	}
}
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{ (void)text; (void)x; (void)y; (void)font; (void)flags; (void)ot; }
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags)
{ (void)text; (void)x; (void)y; (void)width; (void)font; (void)flags; return 0; }
void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot) { (void)rect; (void)inset; (void)ot; }
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect) { (void)menu; (void)rect; }
void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{ (void)rect; (void)top; (void)bottom; (void)ot; (void)prims; }
void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims) { (void)rect; (void)color; (void)ot; (void)prims; }
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{ (void)rect; (void)color; (void)transparency; (void)ot; (void)prims; }

#include <game/230/MM_AdventureLibrary.c>

// A library in memory, in the order of its entries.
enum { LIBRARY_CAPACITY = 4 };
static struct NativeAdventureEntry s_stored[LIBRARY_CAPACITY];
static int s_storedCount;
static int s_listReads;
static bool s_writeFails;
static int s_marker;

static int StoredIndex(const char *id)
{
	for (int i = 0; i < s_storedCount; i++)
	{
		if (strcmp(s_stored[i].id, id) == 0)
		{
			return i;
		}
	}
	return -1;
}

bool NativeAdventureLibrary_List(struct NativeAdventureEntry **entries, int *count)
{
	s_listReads++;
	*count = s_storedCount;
	*entries = s_storedCount > 0 ? malloc(sizeof(s_stored)) : NULL;
	if (*entries != NULL)
	{
		memcpy(*entries, s_stored, sizeof(s_stored));
	}
	return true;
}

int NativeAdventureLibrary_Reposition(struct NativeAdventureEntry *entries, int count, int index)
{
	// The renamed first entry now follows the second one.
	CTR_TEST_CHECK(count == 2 && index == 0, "only the rename reorders the list");
	const struct NativeAdventureEntry first = entries[0];
	entries[0] = entries[1];
	entries[1] = first;
	return 1;
}

enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Load(const char *id, struct AdventureRules *rules, struct NativeAdventureDetails *details,
                                                                   struct NativeAdventureRulesError *error)
{
	const struct NativeAdventureEntry *entry = &s_stored[StoredIndex(id)];
	*rules = (struct AdventureRules){.eventCount = s_marker};
	*details = entry->details;
	*error = entry->error;
	return entry->result;
}

enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Save(char id[NATIVE_FILE_NAME_SIZE], const struct AdventureRules *rules,
                                                                   const struct NativeAdventureDetails *details)
{
	if (s_writeFails)
	{
		return NATIVE_ADVENTURE_RULES_IO_ERROR;
	}
	if (id[0] == '\0')
	{
		snprintf(id, NATIVE_FILE_NAME_SIZE, "%032d", s_storedCount);
		snprintf(s_stored[s_storedCount++].id, NATIVE_FILE_NAME_SIZE, "%s", id);
	}
	s_stored[StoredIndex(id)].details = *details;
	s_marker = rules->eventCount;
	return NATIVE_ADVENTURE_RULES_OK;
}

bool NativeAdventureLibrary_Delete(const char *id)
{
	const int index = StoredIndex(id);
	memmove(&s_stored[index], &s_stored[index + 1], (size_t)(s_storedCount - index - 1) * sizeof(s_stored[0]));
	s_storedCount--;
	return true;
}

static struct AdventureRules s_newAdventure = {.eventCount = 7};
const struct AdventureRules *AdventureSession_Rules(void) { return &s_newAdventure; }
static struct NativeAdventureDetails s_newDetails;
const struct NativeAdventureDetails *AdventureSession_Details(void) { return &s_newDetails; }
void AdventureSession_SetDetails(const struct NativeAdventureDetails *details) { s_newDetails = *details; }
static char s_loadedID[NATIVE_FILE_NAME_SIZE];
static enum AdventureRulesImport s_loadResult;
enum AdventureRulesImport AdventureRulesFiles_LoadSaved(const char *id, struct NativeAdventureRulesError *error)
{
	snprintf(s_loadedID, sizeof(s_loadedID), "%s", id);
	memset(error, 0, sizeof(*error));
	return s_loadResult;
}
enum AdventureRulesImport AdventureRulesFiles_Import(const char *path, struct NativeAdventureRulesError *error)
{
	(void)path;
	memset(error, 0, sizeof(*error));
	return s_loadResult;
}
static int s_optionsNotice;
void MM_AdventureOptions_Notify(int text) { s_optionsNotice = text; }

static struct RectMenu s_customizeMenu;
static bool (*s_applyRules)(const struct AdventureRules *rules);
struct RectMenu *MM_AdventureCustomize_Edit(const struct AdventureRules *rules, bool (*apply)(const struct AdventureRules *rules), struct RectMenu *returnMenu)
{
	(void)rules;
	(void)returnMenu;
	s_applyRules = apply;
	return &s_customizeMenu;
}

bool NativeIni_ValidText(const char *text, size_t capacity, bool allowEmpty) { return strlen(text) < capacity && (allowEmpty || text[0] != '\0'); }
static enum NativeTextEditResult s_editResult;
static const char *s_editValue;
int NativeTextEdit_BeginForGame(const char *initial, size_t maxBytes) { (void)initial; (void)maxBytes; s_editResult = NATIVE_TEXT_EDIT_ACTIVE; return 1; }
void NativeTextEdit_LimitCharacters(size_t maxCharacters) { (void)maxCharacters; }
enum NativeTextEditResult NativeTextEdit_Result(void) { return s_editResult; }
const char *NativeTextEdit_Value(void) { return s_editValue; }
void NativeTextEdit_Close(void) { s_editResult = NATIVE_TEXT_EDIT_IDLE; }

static struct GameTracker s_tracker;
static struct DB s_buffer;
static struct RectMenu s_caller;

static void Frame(int tapped)
{
	sdata->frameCounter++;
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	s_library.menu.funcPtr(&s_library.menu);
}

static void Type(int row, enum NativeTextEditResult result, const char *value)
{
	s_library.detailsRow = (s16)row;
	s_editValue = "";
	Frame(0);
	Frame(BTN_CROSS);
	s_editValue = value;
	s_editResult = result;
	Frame(0);
}

static void PressRow(int row)
{
	s_library.detailsRow = (s16)row;
	Frame(0);
	Frame(BTN_CROSS);
}

static bool Left(void)
{
	return sdata->ptrDesiredMenu == &s_caller;
}

static void TestSave(void)
{
	CTR_TEST_SECTION("Saving the new adventure");
	sdata->ptrDesiredMenu = NULL;
	MM_AdventureLibrary_Save(&s_caller);
	PressRow(ADV_LIBRARY_ROW_SAVE);
	CTR_TEST_CHECK(s_storedCount == 0 && !Left(), "it needs a name first");
	Type(ADV_LIBRARY_ROW_NAME, NATIVE_TEXT_EDIT_ACCEPTED, "Mine");
	Type(ADV_LIBRARY_ROW_AUTHOR, NATIVE_TEXT_EDIT_ACCEPTED, "Ann");
	Type(ADV_LIBRARY_ROW_NAME, NATIVE_TEXT_EDIT_CANCELLED, "Other");
	CTR_TEST_CHECK(strcmp(s_library.details.name, "Mine") == 0 && s_storedCount == 0, "texts are kept or cancelled, and nothing is written yet");
	s_writeFails = true;
	PressRow(ADV_LIBRARY_ROW_SAVE);
	CTR_TEST_CHECK(!Left() && s_library.notice[0] != '\0', "a failed save says so and can be tried again");
	s_writeFails = false;
	PressRow(ADV_LIBRARY_ROW_SAVE);
	CTR_TEST_CHECK(Left() && s_storedCount == 1 && s_marker == 7 && strcmp(s_stored[0].details.author, "Ann") == 0, "saving adds an entry and returns");
	CTR_TEST_CHECK_EQ(s_optionsNotice, LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED, "which Adventure Options confirms");
	MM_AdventureLibrary_Save(&s_caller);
	PressRow(ADV_LIBRARY_ROW_SAVE);
	CTR_TEST_CHECK(s_storedCount == 2 && strcmp(s_stored[1].details.name, "Mine") == 0, "the next save offers the same name for a copy of its own");
	MM_AdventureLibrary_Save(&s_caller);
	sdata->ptrDesiredMenu = NULL;
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(Left() && s_storedCount == 2, "Back writes nothing");
}

static void TestLoad(void)
{
	CTR_TEST_SECTION("Loading");
	sdata->ptrDesiredMenu = NULL;
	MM_AdventureLibrary_Load(&s_caller);
	Frame(0);
	s_loadResult = ADV_RULES_IMPORT_BLOCKED;
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(!Left() && s_library.notice[0] != '\0', "an entry that cannot be completed is refused");
	s_loadResult = ADV_RULES_IMPORTED;
	Frame(BTN_DOWN);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(Left() && strcmp(s_loadedID, s_stored[1].id) == 0, "the chosen entry becomes the new adventure");

	char text[CONTENT_MENU_NOTICE_BYTES];
	s_loadResult = ADV_RULES_IMPORT_BLOCKED;
	MM_AdventureLibrary_ImportFile("file", text, sizeof(text));
	CTR_TEST_CHECK(strcmp(text, "BLOCKED") == 0, "an imported file says why it is refused");
	s_loadResult = ADV_RULES_IMPORTED;
	MM_AdventureLibrary_ImportFile("file", text, sizeof(text));
	CTR_TEST_CHECK(strcmp(text, "SAVED") == 0, "or that it joined the library");

	s_stored[0].result = NATIVE_ADVENTURE_RULES_INVALID;
	sdata->ptrDesiredMenu = NULL;
	s_loadedID[0] = '\0';
	MM_AdventureLibrary_Load(&s_caller);
	Frame(0);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(!Left() && s_loadedID[0] == '\0', "a broken one is greyed out");
	s_stored[0].result = NATIVE_ADVENTURE_RULES_OK;
}

static void TestManage(void)
{
	CTR_TEST_SECTION("Managing");
	sdata->ptrDesiredMenu = NULL;
	MM_AdventureLibrary_Manage(&s_caller);
	Frame(0);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_library.page, ADV_LIBRARY_PAGE_DETAILS, "an entry opens");
	const int reads = s_listReads;
	Type(ADV_LIBRARY_ROW_NAME, NATIVE_TEXT_EDIT_ACCEPTED, "Renamed");
	CTR_TEST_CHECK(strcmp(s_stored[0].details.name, "Renamed") == 0 && strcmp(s_stored[0].details.author, "Ann") == 0 && s_storedCount == 2,
	               "a new name is saved at once, in the same entry");
	Type(ADV_LIBRARY_ROW_NAME, NATIVE_TEXT_EDIT_ACCEPTED, "");
	s_writeFails = true;
	Type(ADV_LIBRARY_ROW_AUTHOR, NATIVE_TEXT_EDIT_ACCEPTED, "Bob");
	s_writeFails = false;
	CTR_TEST_CHECK(strcmp(s_library.details.name, "Renamed") == 0 && strcmp(s_library.details.author, "Ann") == 0, "an empty name or a failed save changes nothing");
	PressRow(ADV_LIBRARY_ROW_CUSTOMIZE);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_customizeMenu && s_applyRules(&(struct AdventureRules){.eventCount = 3}) && s_marker == 3 && s_storedCount == 2,
	               "edited rules replace the entry's");
	Type(ADV_LIBRARY_ROW_AUTHOR, NATIVE_TEXT_EDIT_ACCEPTED, "Eve");
	CTR_TEST_CHECK(s_listReads == reads && s_library.listRow == 1 && strcmp(s_library.entries[1].details.name, "Renamed") == 0 &&
	               strcmp(s_library.entries[1].details.author, "Eve") == 0 && strcmp(s_library.entries[1].id, s_stored[0].id) == 0,
	               "edits follow the renamed entry without reading the folder again");

	PressRow(ADV_LIBRARY_ROW_DELETE);
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_storedCount == 2 && s_library.page == ADV_LIBRARY_PAGE_DETAILS, "deleting asks first");
	s_stored[0].result = NATIVE_ADVENTURE_RULES_INVALID;
	Frame(BTN_TRIANGLE);
	Frame(0);
	Frame(BTN_CROSS);
	PressRow(ADV_LIBRARY_ROW_CUSTOMIZE);
	CTR_TEST_CHECK(s_library.page == ADV_LIBRARY_PAGE_DETAILS && !s_library.readable, "a broken entry opens but cannot be edited");
	PressRow(ADV_LIBRARY_ROW_DELETE);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(s_storedCount == 1 && s_library.count == 1 && s_library.page == ADV_LIBRARY_PAGE_LIST, "but can be deleted");
	Frame(0);
	Frame(BTN_CROSS);
	PressRow(ADV_LIBRARY_ROW_DELETE);
	Frame(BTN_CROSS);
	Frame(BTN_CROSS);
	CTR_TEST_CHECK(s_library.count == 0 && s_library.page == ADV_LIBRARY_PAGE_LIST, "an empty library opens nothing");
	Frame(BTN_TRIANGLE);
	CTR_TEST_CHECK(Left(), "Back returns to the caller");
}

static bool Describes(struct NativeAdventureRulesError error, const char *expected)
{
	char text[CONTENT_MENU_NOTICE_BYTES];
	AdventureLibrary_DescribeRefusal(&error, text, sizeof(text));
	return strcmp(text, expected) == 0;
}

static void TestRefusals(void)
{
	CTR_TEST_SECTION("What is wrong with a file");
	CTR_TEST_CHECK(Describes((struct NativeAdventureRulesError){.line = 5, .message = "invalid track", .missingTrack = "my track"}, "MISSING my track"),
	               "the track to install");
	CTR_TEST_CHECK(Describes((struct NativeAdventureRulesError){.line = 5, .message = "unknown field 'x'"}, "LINE 5: unknown field 'x'"),
	               "or the line that is wrong");
	CTR_TEST_CHECK(Describes((struct NativeAdventureRulesError){0}, "TEXT"), "or only that it cannot be used");
}

int main(void)
{
	sdata->gGT = &s_tracker;
	s_tracker.backBuffer = &s_buffer;
	sdata->gGamepads = &sdata->gamepadSystem;
	TestRefusals();
	TestSave();
	TestLoad();
	TestManage();
	return CtrTest_Summary();
}
