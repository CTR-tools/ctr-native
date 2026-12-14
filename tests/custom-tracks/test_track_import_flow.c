#include <shared/ctr_test.h>
#include <SDL3/SDL.h>
#include <common.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include <platform/native_folder_dialog.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/custom-tracks/native_track_preview.h>
#include <platform/custom-content/native_content_import.h>
#include <platform/text/native_text_edit.h>
#include <custom-tracks/track_import_view.h>
#include <custom-characters/character_model_menu.h>
#include <platform/custom-tracks/native_track_registry.c>
#include <game/adventure-rules/AdventureImport.h>
#include <platform/adventure-rules/native_adventure_library.h>

struct sData sdata_static;
struct Data data;
const char *LANG_GetString(s32 key)
{
	if (key == LNG_EXPANDED_ADVENTURE_TRACK_MISSING) { return "MISSING {track}"; }
	if (key == LNG_EXPANDED_TRACKS_CUSTOM) { return "Custom"; }
	if (key == LNG_EXPANDED_TRACKS_CLEANUP_FAILED) { return "CLEANUP FAILED"; }
	if (key == LNG_EXPANDED_TRACKS_APPLY_PATCH) { return "LOCALIZED PATCH STAGE"; }
	if (key == LNG_EXPANDED_IMPORT_INVALID_SOURCE) { return "LOCALIZED SOURCE ERROR"; }
	if (key == LNG_EXPANDED_PATCH_IMPORTED_SKIPPED) { return "{skipped_music} SKIPPED; {tracks} IMPORTED"; }
	return "Retail";
}
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect) { (void)menu; (void)rect; }
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)color; (void)transparency; (void)ot; (void)prims;
}
void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)top; (void)bottom; (void)ot; (void)prims;
}

void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)color; (void)ot; (void)prims;
}
void RECTMENU_DrawOuterRect_Edge(RECT *rect, const Color *color, u32 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}
void RECTMENU_DrawOuterRect_HighLevel(RECT *rect, const Color *color, s16 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}
void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	(void)text; (void)x; (void)y; (void)font; (void)flags; (void)ot;
}
static enum NativeFolderDialogResult s_dialogResult;
static int s_prepared, s_commits, s_discards, s_refresh, s_patchResult, s_cancel;
static int s_sound = -1;
static enum ExpandedLngString s_prepareError;
static char s_lastTitle[256], s_lastAuthor[256];
static enum NativeTextEditResult s_editResult;
static size_t s_characterLimit;
static const char *s_editValue;
static int s_previewRetail, s_previewRestores, s_previewRequestsSinceRestore;
static char s_previewIdentity[256];
void MusicPreview_Request(int retail, const struct NativeTrackMetadata *track)
{
	s_previewRetail = retail;
	s_previewRequestsSinceRestore++;
	snprintf(s_previewIdentity, sizeof(s_previewIdentity), "%s", track != NULL ? track->identity : "");
}
void MusicPreview_Restore(void) { s_previewRestores++; s_previewRequestsSinceRestore = 0; }
int MusicPreview_Busy(void) { return 0; }
static int s_musicRetail = -1;
static char s_musicIdentity[256];
static int s_musicAvailable;
static unsigned int s_excluded;
static int s_trackSelectionChecks, s_characterCounts;
int NativeContentImport_ReviewIncluded(const char *identity)
{
	s_trackSelectionChecks++;
	unsigned int bit = strcmp(identity, "local:other") == 0 ? 2u : 1u;
	return (s_excluded & bit) == 0;
}
int NativeContentImport_ReviewSetIncluded(const char *identity, int included)
{
	unsigned int bit = strcmp(identity, "local:other") == 0 ? 2u : 1u;
	if (included) { s_excluded &= ~bit; } else { s_excluded |= bit; }
	return 1;
}
static struct NativeTrackRegistry *s_installedRegistry;
static bool s_hasAdventure;
static struct NativeImportAdventure s_adventure = {.name = "Patch", .stops = {{.retailLevel = -1, .identity = "local:track", .title = "Lost Track"}}};
const struct NativeImportAdventure *NativeContentImport_Adventure(void) { return s_hasAdventure ? &s_adventure : NULL; }
static enum AdventureImportResult s_adventureResult;
enum AdventureImportResult AdventureImport_Build(const struct NativeImportAdventure *adventure, struct AdventureRules *rules)
{
	(void)adventure; (void)rules;
	return s_adventureResult;
}
static int s_adventureSaves;
static bool s_adventureSaveFails;
static struct NativeAdventureDetails s_adventureSaved;
enum NativeAdventureRulesStorageResult NativeAdventureLibrary_Save(char id[NATIVE_FILE_NAME_SIZE], const struct AdventureRules *rules,
                                                                   const struct NativeAdventureDetails *details)
{
	(void)id; (void)rules;
	if (s_adventureSaveFails) { return NATIVE_ADVENTURE_RULES_IO_ERROR; }
	s_adventureSaves++;
	s_adventureSaved = *details;
	return NATIVE_ADVENTURE_RULES_OK;
}
bool MM_AdventureLibrary_SetText(struct NativeAdventureDetails *details, bool isName, const char *text)
{
	snprintf(isName ? details->name : details->author, NATIVE_ADVENTURE_TEXT_SIZE, "%s", text);
	return true;
}
static size_t s_characterCount;
static bool s_noTracks;
static int s_trackScans;
static int s_authoredTracks;
int NativeTrackLibrary_SetDetails(const struct NativeTrackMetadata *track, const char *title, const char *author)
{
	s_authoredTracks += strcmp(track->title, title) == 0 && strcmp(author, "Patch Author") == 0;
	snprintf(s_lastTitle, sizeof(s_lastTitle), "%s", title);
	snprintf(s_lastAuthor, sizeof(s_lastAuthor), "%s", author);
	return 1;
}
static int s_trackReloads;
int NativeTrackLibrary_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track)
{
	(void)registry; (void)track; s_trackReloads++;
	return 1;
}
size_t NativeContentImport_ReviewTrackCount(void) { return s_noTracks ? 0 : 1; }
static struct NativeCharacterImportCandidate s_characterCandidate;
size_t NativeContentImport_CharacterCount(void) { return s_characterCount; }
size_t NativeContentImport_IncludedCharacterCount(void)
{
	s_characterCounts++;
	return s_characterCount != 0 && s_characterCandidate.included ? 1 : 0;
}
const struct NativeCharacterImportCandidate *NativeContentImport_Character(size_t index)
{ return index < s_characterCount ? &s_characterCandidate : NULL; }
int NativeContentImport_UpdateCharacter(size_t index, const struct NativeCharacterImportFields *fields, bool included)
{
	(void)index;
	char skin[NATIVE_CHARACTER_TEXT_BYTES];
	snprintf(skin, sizeof(skin), "%s", fields->skinOf);
	memcpy(s_characterCandidate.metadata.skinOf, skin, sizeof(skin));
	char author[NATIVE_CHARACTER_TEXT_BYTES];
	snprintf(author, sizeof(author), "%s", fields->author);
	memcpy(s_characterCandidate.metadata.author, author, sizeof(author));
	s_characterCandidate.included = included;
	return 1;
}
int NativeCharacterLibrary_RefreshAssets(void) { return 1; }
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *)) { (void)resolveBase; }
size_t NativeCharacterLibrary_Count(void) { return 0; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index) { (void)index; return NULL; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity) { (void)identity; return NULL; }
static int s_portraits;
void LOAD_PrepareCharacterMetadataIcon(const struct NativeCharacterMetadata *entry) { (void)entry; s_portraits++; }
void LOAD_RefreshCharacterIcons(void) {}
static int s_modelChanges;
int NativeContentImport_SetCharacterAnimation(size_t index, int animation, int source) { (void)index; (void)animation; (void)source; return 1; }
int NativeContentImport_SetCharacterVoices(size_t index, int source, bool muteMissing) { (void)index; (void)source; (void)muteMissing; return 1; }
const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa) { (void)directory; (void)index; (void)xa; return NULL; }
const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa) { (void)entry; (void)index; (void)xa; return NULL; }
void CDSYS_XAPauseForce(void) {}
int CDSYS_XAPlay(int category, int voice) { (void)category; (void)voice; return 1; }
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags) { (void)text; (void)x; (void)y; (void)width; (void)font; (void)flags; return 8; }
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text) * 8; }
void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot) { (void)rect; (void)inset; (void)ot; }
int NativeContentImport_SetCharacterModel(size_t index, int detail, const char *relative)
{
	(void)index; (void)detail; (void)relative;
	s_modelChanges++;
	return 1;
}
int MM_CharacterModels_Open(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry, enum CharacterModelMenuPage page)
{
	(void)entry; menu->row = 0; menu->page = page; return 1;
}
void MM_CharacterModels_Close(struct CharacterModelMenu *menu) { *menu = (struct CharacterModelMenu){0}; }
int MM_CharacterModels_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
    uint32_t buttons, const struct CharacterModelMenuSave *save)
{
	if (buttons & BTN_TRIANGLE) { MM_CharacterModels_Close(menu); return 0; }
	if (buttons & BTN_RIGHT) { save->model(entry, menu->row, "models/hi.ctr", save->context); }
	return 1;
}
const char *NativeContentImport_ReviewMusic(const char *identity) { (void)identity; return s_musicIdentity[0] ? s_musicIdentity : NULL; }
int NativeContentImport_ReviewSetMusic(const char *identity, const char *source)
{
	(void)identity;
	snprintf(s_musicIdentity, sizeof(s_musicIdentity), "%s", source != NULL ? source : "");
	return 1;
}
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return s_installedRegistry; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{ return track != NULL && track->detectionKnown && (track->detectedModes & mode) != 0; }
unsigned int NativeTrackLibrary_RelicTime(const struct NativeTrackMetadata *track, int tier) { (void)track; return 12000 + tier * 3000; }
void NativeTrackLibrary_FormatRelicTime(unsigned int time, char *text, size_t size) { snprintf(text, size, "%u:%02u:%02u", time / 6000 % 100, time / 100 % 60, time % 100); }
int NativeTrackLibrary_ParseRelicTime(const char *text, unsigned int *time) { (void)text; (void)time; return 1; }
int NativeTrackLibrary_SetRelicTime(const struct NativeTrackMetadata *track, int tier, const char *text) { (void)track; (void)tier; (void)text; return 1; }
int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track)
{
	(void)track;
	return s_musicRetail;
}
int NativeTrackLibrary_SetMusic(const struct NativeTrackMetadata *track, int retail, int custom)
{
	(void)track; (void)custom; s_musicRetail = retail;
	return 1;
}
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track)
{ return track != NULL && (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_ON || (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_AUTO && track->trackRomLodDetected)); }
static int s_savedLod;
int NativeTrackLibrary_SetTrackRomLod(const struct NativeTrackMetadata *track, int mode)
{ (void)track; s_savedLod = mode; return 1; }

int NativeFolderDialog_Open(void) { s_dialogResult = NATIVE_FOLDER_DIALOG_PENDING; return 1; }
int NativeFileDialog_OpenPatch(void) { return NativeFolderDialog_Open(); }
int NativeFileDialog_OpenAdventureRules(void) { return NativeFolderDialog_Open(); }
void MM_AdventureLibrary_ImportFile(const char *path, char *text, size_t capacity) { snprintf(text, capacity, "IMPORTED %s", path); }
enum NativeFolderDialogResult NativeFolderDialog_Result(void) { return s_dialogResult; }
const char *NativeFolderDialog_Path(void) { return "C:/source"; }
int NativeFileDialog_OpenImage(void) { return NativeFolderDialog_Open(); }
static int s_previewImports, s_previewImportResult;
static const struct NativeTrackMetadata *s_captureTrack;
static enum NativeTrackPreviewCapture s_captureState;
static int s_captureCancels;
static int s_captureStarts;
static int s_previewExists = 1;
int NativeTrackPreview_Exists(const struct NativeTrackMetadata *track) { (void)track; return s_previewExists; }
bool NativeTrackPreview_StartCapture(const struct NativeTrackMetadata *track)
{
	s_captureTrack = track;
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING;
	s_captureStarts++;
	return true;
}
enum NativeTrackPreviewCapture NativeTrackPreview_PollCapture(void) { return s_captureState; }
void NativeTrackPreview_CancelCapture(void) { s_captureCancels++; }
static int s_acquireStarts;
bool NativeTrackPreview_StartAcquire(const struct NativeTrackMetadata *track)
{
	s_captureTrack = track;
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_RUNNING;
	s_acquireStarts++;
	return true;
}
int NativeTrackPreview_Import(const struct NativeTrackMetadata *track, const char *source)
{
	s_previewImports += track != NULL && strcmp(source, "C:/source") == 0;
	return s_previewImportResult;
}
static int s_minimapGenerations, s_minimapChoice = -1;
void MM_TrackMinimap_LoadWindow(const struct NativeTrackMetadata *track) { (void)track; }
void MM_TrackMinimap_DrawWindow(const RECT *window) { (void)window; }
bool VehPhysForce_IsSlowTerrainType(u32 terrainType) { (void)terrainType; return false; }
bool NativeTrackMinimap_GenerateTrack(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow)
{
	(void)track; (void)isSlow;
	s_minimapGenerations++;
	return true;
}
bool NativeTrackMinimap_Load(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice, struct NativeTrackMap *map)
{
	(void)track; (void)map;
	return choice != NATIVE_TRACK_MAP_ORIGINAL && s_minimapGenerations > 0;
}
int NativeTrackLibrary_SetMinimap(const struct NativeTrackMetadata *track, int choice)
{
	(void)track;
	s_minimapChoice = choice;
	return 1;
}
static int s_previewWindowLoads;
void MM_TrackPreview_LoadWindow(const struct NativeTrackMetadata *track) { (void)track; s_previewWindowLoads++; }
void MM_TrackPreview_DrawWindow(const RECT *window)
{
	(void)window;
}
const char *NativeAssets_GetAssetDir(void) { return "C:/assets"; }
enum ExpandedLngString NativeContentImport_PrepareFolder(const char *assets, const char *source, NativeTrackMinimapSlowTerrain isSlow) { (void)assets; (void)source; (void)isSlow; s_prepared++; return s_prepareError; }
static int s_preparedCharacters;
static enum ExpandedLngString s_trackError = LNG_RESULT_OK;
enum ExpandedLngString NativeContentImport_PrepareCharacterFolder(const char *assets, const char *source, NativeCharacterRetailLookup retail)
{
	(void)assets; (void)source; (void)retail; s_preparedCharacters++; return s_prepareError;
}
enum ExpandedLngString NativeContentImport_TrackError(void) { return s_trackError; }
enum ExpandedLngString NativeContentImport_EmptyReviewError(void) { return LNG_EXPANDED_CONTENT_NO_CANDIDATES; }
int NativeContentImport_StartReview(const char *assets, const char *patch, NativeCharacterRetailLookup retail,
                                    NativeTrackMinimapSlowTerrain isSlow)
{
	(void)isSlow; (void)assets; (void)patch; (void)retail; s_patchResult = 0; return 1;
}
int NativeContentImport_Poll(void) { return s_patchResult; }
static enum ExpandedLngString s_patchMessage = LNG_EXPANDED_IMPORT_INVALID_SOURCE;
enum ExpandedLngString NativeContentImport_Message(void) { return s_patchMessage; }
static size_t s_logLines;
size_t NativeContentImport_LogCount(void) { return s_logLines; }
enum ExpandedLngString NativeContentImport_LogMessage(size_t index) { (void)index; return LNG_EXPANDED_TRACKS_APPLY_PATCH; }
int NativeContentImport_LogValue(size_t index) { return (int)index; }
int NativeContentImport_ResultCount(void) { return 3; }
int NativeContentImport_SkippedMusicCount(void) { return 2; }
void NativeContentImport_Cancel(void) { s_cancel++; }
void NativeContentImport_Shutdown(void) { s_cancel++; }
const char *NativeContentImport_ReviewDirectory(void) { return "C:/staged"; }
enum ExpandedLngString NativeContentImport_ReviewCommit(void) { s_commits++; return LNG_RESULT_OK; }
int NativeContentImport_ReviewCommitStart(void) { s_commits++; s_patchResult = 0; return 1; }
struct NativeTrackRegistry *NativeContentImport_TakeRegistry(void) { return NativeTrackLibrary_Scan("", NULL); }
void NativeTrackLibrary_Replace(struct NativeTrackRegistry *registry) { s_refresh++; NativeTrackRegistry_Destroy(registry); }
int NativeContentImport_ReviewDiscard(void) { s_discards++; return 1; }
int NativeContentImport_ReviewDiscardStart(void) { s_discards++; s_patchResult = 0; return 1; }
struct NativeTrackRegistry *NativeTrackLibrary_Scan(const char *directory, struct NativeTrackScanResult *result)
{
	(void)directory; (void)result;
	s_trackScans++;
	struct NativeTrackRegistry *registry = NativeTrackRegistry_Create();
	if (s_noTracks) { return registry; }
	struct NativeTrackMetadata track = {.identity = "local:track", .title = "Track", .levPath = "track.lev", .vrmPath = "track.vrm",
	                                    .scaPath = s_musicAvailable == 1 ? "track.sca" : NULL, .author = "Author"};
	NativeTrackRegistry_Add(registry, &track, NULL);
	if (s_musicAvailable)
	{
		struct NativeTrackMetadata other = {.identity = "local:other", .title = "Other", .levPath = "other.lev", .vrmPath = "other.vrm", .scaPath = "other.sca"};
		NativeTrackRegistry_Add(registry, &other, NULL);
	}
	return registry;
}
int NativeTrackLibrary_Refresh(const char *directory, struct NativeTrackScanResult *result)
{
	(void)directory; (void)result; s_refresh++; return 1;
}
int NativeTextEdit_BeginForGame(const char *value, size_t maxBytes)
{
	(void)maxBytes; s_editValue = value; s_editResult = NATIVE_TEXT_EDIT_ACTIVE; return 1;
}
void NativeTextEdit_LimitCharacters(size_t maxCharacters) { s_characterLimit = maxCharacters; }
enum NativeTextEditResult NativeTextEdit_Result(void) { return s_editResult; }
const char *NativeTextEdit_Value(void) { return s_editValue; }
void NativeTextEdit_Close(void) { s_editResult = NATIVE_TEXT_EDIT_IDLE; }
int OtherFX_Play(u32 id, int flags) { s_sound = (int)id; (void)flags; return 0; }

// The shared model editor is stubbed above; skip its real implementation.
#define CTR_MM_CHARACTER_MODELS_C
#include <game/230/custom-content/MM_ContentImport.c>

static char s_savedColor[CUSTOM_CHARACTER_MAP_COLOR_BYTES];
static int s_colorSaves;
static int TestColor_Save(const struct NativeCharacterMetadata *entry, const char *hex)
{
	(void)entry;
	snprintf(s_savedColor, sizeof(s_savedColor), "%s", hex);
	s_colorSaves++;
	return 1;
}

static void TestColor_Hold(struct CharacterColorMenu *menu, const struct NativeCharacterMetadata *entry, u32 button, int frames, int *steps)
{
	static const struct CharacterColorMenuSave save = {TestColor_Save};
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = button;
	sdata->AnyPlayerHold = (int)button;
	for (int frame = 0; frame < frames; frame++)
	{
		const int before = menu->channel[menu->row];
		sdata->frameCounter++;
		MM_CharacterColor_Update(menu, entry, frame == 0 ? button : 0, &save);
		*steps += menu->channel[menu->row] != before;
	}
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = 0;
	sdata->AnyPlayerHold = 0;
}

static void TestCharacterColor(void)
{
	CTR_TEST_SECTION("minimap colour picker");
	static const struct CharacterColorMenuSave save = {TestColor_Save};
	static u32 retailColor = 0x00ff8010;
	sdata->gGamepads = &sdata->gamepadSystem;
	data.MetaDataCharacters[CRASH_BANDICOOT].name_Debug = "crash";
	data.ptrColor[CRASH_BANDICOOT + CHARACTER_COLOR_PALETTE_OFFSET] = &retailColor;
	struct NativeCharacterMetadata entry = {.base = "crash"};
	struct CharacterColorMenu menu;
	MM_CharacterColor_Open(&menu, &entry);
	CTR_TEST_CHECK(CharacterColor_Rgb(&menu) == 0x1080ff, "a character without a colour starts from its base's dot colour");
	strcpy(entry.mapColor, "102030");
	MM_CharacterColor_Open(&menu, &entry);
	CTR_TEST_CHECK(menu.channel[0] == 0x10 && menu.channel[1] == 0x20 && menu.channel[2] == 0x30 && !menu.changed,
	               "its own colour splits into the red, green and blue sliders");

	menu.row = CHARACTER_COLOR_MENU_GREEN;
	MM_CharacterColor_Update(&menu, &entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(menu.channel[1] == 0x21 && menu.changed, "right raises a slider by one");
	MM_CharacterColor_Update(&menu, &entry, BTN_L1, &save);
	CTR_TEST_CHECK(menu.channel[1] == 0x21 - CHARACTER_COLOR_COARSE_STEP, "L1 lowers it by ten");
	menu.channel[1] = CHARACTER_COLOR_CHANNEL_MAX - 1;
	MM_CharacterColor_Update(&menu, &entry, BTN_R1, &save);
	CTR_TEST_CHECK(menu.channel[1] == CHARACTER_COLOR_CHANNEL_MAX, "sliders stop at 255");
	menu.channel[1] = 1;
	MM_CharacterColor_Update(&menu, &entry, BTN_L1, &save);
	CTR_TEST_CHECK(menu.channel[1] == 0, "and at 0");

	menu.channel[1] = 0x20;
	int steps = 0;
	TestColor_Hold(&menu, &entry, BTN_RIGHT, FULLSCREEN_MENU_HOLD_DELAY_FRAMES, &steps);
	CTR_TEST_CHECK(steps == 1, "a button held through the delay steps only once, for the tap");
	steps = 0;
	TestColor_Hold(&menu, &entry, 0, 1, &steps);
	TestColor_Hold(&menu, &entry, BTN_RIGHT, FULLSCREEN_MENU_HOLD_DELAY_FRAMES + FULLSCREEN_MENU_STEP_REPEAT_FRAMES * 4, &steps);
	CTR_TEST_CHECK(steps > 1 && steps <= 1 + 4 + 1, "held past the delay it repeats at the options menu's pace");

	menu.row = CHARACTER_COLOR_MENU_HEX;
	MM_CharacterColor_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.editing && s_characterLimit == CUSTOM_CHARACTER_MAP_COLOR_DIGITS,
	               "the RGB row opens the keyboard editor limited to six digits");
	s_editValue = "A0B0C0";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	MM_CharacterColor_Update(&menu, &entry, 0, &save);
	CTR_TEST_CHECK(!menu.editing && menu.channel[0] == 0xa0 && menu.channel[1] == 0xb0 && menu.channel[2] == 0xc0,
	               "an accepted RGB value moves the sliders");
	MM_CharacterColor_Update(&menu, &entry, BTN_CROSS, &save);
	s_editValue = "XYZ";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	s_sound = -1;
	MM_CharacterColor_Update(&menu, &entry, 0, &save);
	CTR_TEST_CHECK(!menu.editing && menu.channel[0] == 0xa0 && s_sound == 2, "a malformed value is refused and leaves the sliders alone");
	MM_CharacterColor_Update(&menu, &entry, BTN_CROSS, &save);
	s_editResult = NATIVE_TEXT_EDIT_CANCELLED;
	MM_CharacterColor_Update(&menu, &entry, 0, &save);
	CTR_TEST_CHECK(!menu.editing && menu.channel[0] == 0xa0, "escape leaves the sliders alone");

	s_colorSaves = 0;
	CTR_TEST_CHECK(!MM_CharacterColor_Update(&menu, &entry, BTN_TRIANGLE, &save) && s_colorSaves == 1 && strcmp(s_savedColor, "A0B0C0") == 0,
	               "leaving saves a changed colour as RRGGBB");
	MM_CharacterColor_Open(&menu, &entry);
	s_colorSaves = 0;
	CTR_TEST_CHECK(!MM_CharacterColor_Update(&menu, &entry, BTN_TRIANGLE, &save) && s_colorSaves == 0, "leaving without a change saves nothing");
	menu.row = CHARACTER_COLOR_MENU_RESET;
	CTR_TEST_CHECK(!MM_CharacterColor_Update(&menu, &entry, BTN_CROSS, &save) && s_colorSaves == 1 && s_savedColor[0] == '\0',
	               "restore default saves an empty colour, which follows the base again and leaves the page");
}

static void PressReviewRow(enum ContentReviewRow row)
{
	s_contentReviewRow = (short)row;
	MM_ContentImport_Update(BTN_CROSS);
}

static void OpenTrackReview(void)
{
	MM_ContentImport_ReviewOpen();
	PressReviewRow(CONTENT_REVIEW_TRACKS);
}

static void TestReviewAuthor(void)
{
	CTR_TEST_SECTION("one author for the whole import");
	MM_ContentImport_Reset();
	s_excluded = 0;
	s_musicAvailable = 1;
	s_characterCount = 1;
	s_characterCandidate.included = false;
	s_authoredTracks = 0;
	MM_ContentImport_ReviewOpen();
	snprintf(s_characterCandidate.metadata.author, sizeof(s_characterCandidate.metadata.author), "Own Author");
	PressReviewRow(CONTENT_REVIEW_AUTHOR);
	s_editValue = "";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_authoredTracks == 0 && strcmp(s_characterCandidate.metadata.author, "Own Author") == 0, "an empty author changes nothing");
	PressReviewRow(CONTENT_REVIEW_AUTHOR);
	s_editValue = "Patch Author";
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_contentReviewEditing && s_contentReviewRow == CONTENT_REVIEW_AUTHOR, "the menu ignores input while typing");
	const int scans = s_trackScans;
	s_trackReloads = 0;
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentReviewAuthoring && s_authoredTracks == 0, "the files are written in the next frames");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && !s_contentReviewAuthoring, "which cannot be interrupted");
	CTR_TEST_CHECK(s_authoredTracks == 2 && s_trackReloads == 2 && s_trackScans == scans, "it goes to every track, without scanning them all again");
	CTR_TEST_CHECK(strcmp(s_characterCandidate.metadata.author, "Patch Author") == 0 && !s_characterCandidate.included,
	               "to every character, without selecting it");
	CTR_TEST_CHECK(strcmp(s_adventureReview.details.author, "Patch Author") == 0 && strcmp(s_contentReviewAuthor, "Patch Author") == 0,
	               "to the adventure, and stays in the summary");
	MM_ContentImport_Reset();
	MM_ContentImport_ReviewOpen();
	CTR_TEST_CHECK(s_contentReviewAuthor[0] == '\0', "the next import starts without one");
	MM_ContentImport_Reset();
	s_characterCount = 0;
}

static void TestImportPreviews(void)
{
	CTR_TEST_SECTION("previews generated during review");
	MM_ContentImport_Reset();
	s_noTracks = 0;
	s_musicAvailable = 1;
	s_previewExists = 0;
	s_captureStarts = 0;
	s_commits = 0;
	s_excluded = 0;
	s_characterCount = 0;
	struct TrackImportReviewView view;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(MM_TrackImport_GetReview(&view) && view.message != NULL,
	               "review is usable and reports progress while previews are generated");
	CTR_TEST_CHECK(s_captureStarts == 1 && strcmp(s_captureTrack->identity, "local:track") == 0, "the first missing preview is generated");
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_captureStarts == 1, "one capture runs at a time");
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_FAILED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_captureStarts == 2 && strcmp(s_captureTrack->identity, "local:other") == 0, "a failure moves on to the next track");

	MM_ContentImport_Update(BTN_TRIANGLE);
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_IDLE;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_captureStarts == 3, "previews go on in the summary");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_PREVIEWS && s_commits == 0, "installing waits for the running capture");
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_commits == 0, "back returns to review from the wait");
	MM_ContentImport_Update(BTN_CROSS);
	s_previewExists = 1;
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_INSTALLING && s_commits == 1, "installation starts after the last capture");

	MM_ContentImport_Reset();
	s_previewExists = 0;
	s_captureStarts = 0;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	TrackPreviewPage_Open(MM_TrackImport_ReviewTrack());
	s_trackPreviewPage.row = TRACK_PREVIEW_ROW_GENERATE;
	s_captureCancels = 0;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_captureCancels > 0 && s_captureStarts == 2 && s_trackPreviewPage.generating, "the page takes over the capture");
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackPreviewPage.generating && s_captureStarts == 3, "the background capture resumes after the page");

	MM_ContentImport_Reset();
	s_previewExists = 0;
	s_captureStarts = 0;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_IDLE;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_captureStarts == 2 && strcmp(s_captureTrack->identity, "local:track") == 0, "a capture cancelled elsewhere is retried");

	MM_ContentImport_Reset();
	s_excluded = 2;
	s_commits = 0;
	s_captureStarts = 0;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	s_previewExists = 1;
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	MM_ContentImport_Update(0);
	s_previewExists = 0;
	CTR_TEST_CHECK(s_captureStarts == 1, "excluded tracks get no preview");
	MM_ContentImport_Reset();
	s_captureStarts = 0;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	s_trackReviewIndex = 0;
	s_trackReviewRow = TRACK_REVIEW_INCLUDE;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_excluded == 3 && !s_previewPending, "excluding the captured track stops the wait for it");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_excluded == 2 && s_previewPending && s_captureStarts == 2, "including it again generates its preview");
	s_excluded = 0;

	MM_ContentImport_Reset();
	s_previewExists = 1;
	OpenTrackReview();
	TrackPreviewPage_Open(MM_TrackImport_ReviewTrack());
	s_trackPreviewPage.row = TRACK_PREVIEW_ROW_ACQUIRE;
	s_acquireStarts = 0;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_acquireStarts == 1 && s_trackPreviewPage.generating, "acquire opens the capture window for the reviewed track");
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_CANCELLED;
	s_trackPreviewPage.stale = false;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackPreviewPage.generating && s_trackPreviewPage.message == NULL && !s_trackPreviewPage.stale,
	               "cancelling the acquisition changes nothing");

	MM_ContentImport_Reset();
	s_captureStarts = 0;
	OpenTrackReview();
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_captureStarts == 0 && MM_TrackImport_GetReview(&view) && view.message == NULL, "tracks with previews need no capture");
	MM_ContentImport_Reset();
}

static void OpenAdventureImport(unsigned int excluded)
{
	MM_ContentImport_Reset();
	s_excluded = excluded;
	MM_ContentImport_ReviewOpen();
}

// The job the review has just started ends well.
static void FinishJob(void)
{
	s_patchResult = 1;
	MM_ContentImport_Update(0);
}

static void PressAdventureRow(enum AdventureImportReviewRow row)
{
	s_adventureReview.row = (short)row;
	MM_ContentImport_Update(BTN_CROSS);
}

static void TestAdventureReview(void)
{
	CTR_TEST_SECTION("the adventure of a patch");
	enum { NONE_EXCLUDED = 0, ALL_EXCLUDED = 3 };
	struct AdventureImportReviewView adventure;
	struct NativeTrackRegistry *installed = s_installedRegistry;
	s_installedRegistry = NULL;
	s_characterCount = 0;
	s_hasAdventure = true;
	s_adventureResult = ADV_IMPORT_UNCHANGED;
	s_noTracks = true;
	const int discards = s_discards;
	OpenAdventureImport(NONE_EXCLUDED);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_contentImportMessage == LNG_EXPANDED_CONTENT_NO_CANDIDATES &&
	               s_discards == discards + 1, "an unchanged campaign alone leaves nothing to review");
	s_noTracks = false;
	OpenAdventureImport(NONE_EXCLUDED);
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	CTR_TEST_CHECK(ContentReview_TotalCount(CONTENT_REVIEW_ADVENTURES) == 0 && s_contentImportState == CONTENT_IMPORT_REVIEW,
	               "a patch of the original campaign has no adventure to review");
	s_adventureResult = ADV_IMPORT_TRACK_MISSING;

	const int commits = s_commits;
	OpenAdventureImport(NONE_EXCLUDED);
	CTR_TEST_CHECK(ContentReview_IncludedCount(CONTENT_REVIEW_ADVENTURES) == 1, "any other is selected");
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && adventure.included && strcmp(adventure.details->name, "Patch") == 0,
	               "under the patch's name");
	PressAdventureRow(ADVENTURE_REVIEW_NAME);
	s_editValue = "Renamed";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	MM_ContentImport_Update(0);
	PressAdventureRow(ADVENTURE_REVIEW_BACK);
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && strcmp(adventure.details->name, "Renamed") == 0, "and keeps a new one when left and reopened");
	MM_ContentImport_Update(BTN_TRIANGLE);
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_commits == commits + 1 && s_adventureSaves == 0, "confirming installs the tracks");
	s_adventureResult = ADV_IMPORT_READY;
	FinishJob();
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_adventureSaves == 1 && strcmp(s_adventureSaved.name, "Renamed") == 0,
	               "and adds the adventure with them");

	OpenAdventureImport(NONE_EXCLUDED);
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	PressAdventureRow(ADVENTURE_REVIEW_INCLUDE);
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && !adventure.included, "it can be left out");
	MM_ContentImport_Update(BTN_TRIANGLE);
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	s_patchResult = -1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && ContentReview_IncludedCount(CONTENT_REVIEW_ADVENTURES) == 0,
	               "a failed installation returns to the summary with the same choices");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	FinishJob();
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_adventureSaves == 1, "and only the tracks are installed");

	const int commitsBefore = s_commits;
	OpenAdventureImport(ALL_EXCLUDED);
	s_trackSelectionChecks = s_characterCounts = 0;
	CTR_TEST_CHECK(!ContentImport_HasSelection() && ContentReview_IncludedCount(CONTENT_REVIEW_TRACKS) == 0 &&
	               ContentReview_IncludedCount(CONTENT_REVIEW_CHARACTERS) == 0 && ContentReview_IncludedCount(CONTENT_REVIEW_ADVENTURES) == 0 &&
	               s_trackSelectionChecks == 0 && s_characterCounts == 0, "summary rows and Confirm reuse the selection counts");
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	s_trackSelectionChecks = 0;
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && !adventure.included &&
	               strcmp(adventure.message, "MISSING Lost Track") == 0, "a track that is neither installed nor included is named");
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && s_trackSelectionChecks == 0, "reading the adventure again skips track searches");
	PressAdventureRow(ADVENTURE_REVIEW_INCLUDE);
	PressAdventureRow(ADVENTURE_REVIEW_BACK);
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_contentImportMessage == LNG_EXPANDED_CONTENT_SELECT_ONE &&
	               s_commits == commitsBefore, "and there is nothing to import");

	PressReviewRow(CONTENT_REVIEW_TRACKS);
	s_trackReviewRow = TRACK_REVIEW_INCLUDE;
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(ContentReview_IncludedCount(CONTENT_REVIEW_TRACKS) == 1 && ContentReview_IncludedCount(CONTENT_REVIEW_ADVENTURES) == 1,
	               "including the missing track restores both summary counts");
	PressReviewRow(CONTENT_REVIEW_ADVENTURES);
	CTR_TEST_CHECK(MM_ContentImport_GetAdventureReview(&adventure) && adventure.included && adventure.message == NULL,
	               "the missing track notice clears when its track is included");

	s_installedRegistry = NativeTrackLibrary_Scan("", NULL);
	OpenAdventureImport(ALL_EXCLUDED);
	CTR_TEST_CHECK(ContentReview_IncludedCount(CONTENT_REVIEW_ADVENTURES) == 1, "installed tracks are enough for it");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_DISCARDING && s_commits == commitsBefore, "with nothing else to install");
	s_adventureSaveFails = true;
	FinishJob();
	CTR_TEST_CHECK(s_contentImportMessage == LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED, "a failed save is reported");
	s_adventureSaveFails = false;
	OpenAdventureImport(ALL_EXCLUDED);
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	FinishJob();
	CTR_TEST_CHECK(s_adventureSaves == 2 && s_contentImportMessage == LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED, "and so is a good one");

	OpenAdventureImport(NONE_EXCLUDED);
	PressReviewRow(CONTENT_REVIEW_CANCEL);
	FinishJob();
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_adventureSaves == 2 && s_commits == commitsBefore,
	               "cancelling the import gives up everything");

	s_noTracks = true;
	s_adventure.stops[0].retailLevel = 0;
	const int scans = s_trackScans;
	OpenAdventureImport(NONE_EXCLUDED);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_contentReviewRow == CONTENT_REVIEW_ADVENTURES &&
	               s_trackScans == scans, "a changed campaign using retail tracks opens directly on Adventures");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	FinishJob();
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_adventureSaves == 3 && s_commits == commitsBefore &&
	               s_contentImportMessage == LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED, "the campaign saves without installing tracks or characters");
	s_adventure.stops[0].retailLevel = -1;
	s_noTracks = false;

	s_characterCount = 1;
	s_characterCandidate.included = false;
	s_characterCandidate.installed = true;
	OpenAdventureImport(NONE_EXCLUDED);
	PressReviewRow(CONTENT_REVIEW_CHARACTERS);
	struct CharacterImportReviewView character;
	CTR_TEST_CHECK(MM_ContentImport_GetCharacterReview(&character) && character.message != NULL, "an installed character says why it is left out");
	MM_ContentImport_Reset();
	s_characterCandidate.installed = false;
	s_hasAdventure = false;
	NativeTrackRegistry_Destroy(s_installedRegistry);
	s_installedRegistry = installed;
}

int main(void)
{
	static char *language[] = {"localized crash", "localized blizzard"};
	sdata->lngStrings = language;
	data.metaDataLEV[CRASH_COVE].name_LNG = 0;
	data.metaDataLEV[BLIZZARD_BLUFF].name_LNG = 1;
	MM_ContentImport_Reset();
	s_contentImportState = CONTENT_IMPORT_PATCHING;
	s_patchMessage = LNG_EXPANDED_TRACKS_APPLY_PATCH;
	CTR_TEST_CHECK(strcmp(MM_ContentImport_Message(), "LOCALIZED PATCH STAGE") == 0, "a running stage resolves its localization key");
	s_patchMessage = LNG_EXPANDED_IMPORT_INVALID_SOURCE;
	CTR_TEST_CHECK(strcmp(MM_ContentImport_Message(), "LOCALIZED SOURCE ERROR") == 0, "a finished job shows its result before the next poll");
	s_contentImportState = CONTENT_IMPORT_RESULT;
	s_contentImportMessage = LNG_EXPANDED_IMPORT_INVALID_SOURCE;
	CTR_TEST_CHECK(strcmp(MM_ContentImport_Message(), "LOCALIZED SOURCE ERROR") == 0, "platform error keys are localized when displayed");
	s_contentImportMessage = LNG_RESULT_SKIPPED;
	CTR_TEST_CHECK(strcmp(MM_ContentImport_Message(), "2 SKIPPED; 3 IMPORTED") == 0, "translations can reorder import counts");
	s_contentImportState = CONTENT_IMPORT_CLOSED;
	CTR_TEST_SECTION("review rows beyond the page");
	struct FullScreenMenu_Scroll scroll = {0};
	short row = TRACK_REVIEW_TRACK;
	FullScreenMenu_NavTapped(BTN_UP, &scroll, &row, TRACK_REVIEW_ROWS);
	CTR_TEST_CHECK(row == TRACK_REVIEW_BACK && scroll.offset == TRACK_REVIEW_ROWS - FULLSCREEN_MENU_MAX_VISIBLE_ROWS,
	               "the last review row scrolls into view instead of staying hidden");
	FullScreenMenu_NavTapped(BTN_UP, &scroll, &row, TRACK_REVIEW_ROWS);
	CTR_TEST_CHECK(row == TRACK_REVIEW_MINIMAP && scroll.offset == TRACK_REVIEW_ROWS - FULLSCREEN_MENU_MAX_VISIBLE_ROWS,
	               "moving back inside the page keeps the window where it is");
	CTR_TEST_SECTION("import log");
	s_logLines = 3;
	s_contentImportState = CONTENT_IMPORT_PATCHING;
	s_patchResult = -1;
	s_patchMessage = LNG_EXPANDED_IMPORT_INVALID_SOURCE;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_LOG && s_contentImportLogSelected == 2,
	               "a finished import keeps its log open, on the last line");
	MM_ContentImport_Update(BTN_UP);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_LOG && s_contentImportLogSelected == 1, "the log can be scrolled");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_contentImportMessage == LNG_EXPANDED_IMPORT_INVALID_SOURCE,
	               "confirming leaves the log for the import result");
	s_contentImportState = CONTENT_IMPORT_PATCHING;
	s_patchMessage = LNG_EXPANDED_PATCH_CANCELLED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT, "a cancelled import skips the log");
	s_logLines = 0;
	s_patchResult = 0;
	s_contentImportState = CONTENT_IMPORT_CLOSED;
	CTR_TEST_SECTION("folder review and cancellation");
	MM_ContentImport_Open(CONTENT_IMPORT_TRACK_FOLDER);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_prepared == 1 && s_commits == 0 && s_refresh == 0 && s_contentImportState == CONTENT_IMPORT_REVIEW,
	               "selecting a folder prepares review without publishing");
	struct TrackImportReviewView view;
	PressReviewRow(CONTENT_REVIEW_TRACKS);
	MM_ContentImport_Update(0);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(strcmp(view.musicSource, "Retail") == 0, "imports without custom audio default to retail");
	CTR_TEST_CHECK(s_previewRetail == CRASH_COVE && s_previewIdentity[0] == '\0', "opening the track review previews the selected retail music");
	CTR_TEST_CHECK(strcmp(view.musicTrack, "localized crash") == 0, "retail music uses the localized level metadata");
	s_trackReviewRow = TRACK_REVIEW_MUSIC_SOURCE;
	MM_ContentImport_Update(BTN_RIGHT);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(strcmp(view.musicSource, "Retail") == 0, "custom source cannot be selected without custom audio");
	s_trackReviewRow = TRACK_REVIEW_MUSIC_TRACK;
	MM_ContentImport_Update(BTN_LEFT);
	CTR_TEST_CHECK(s_musicRetail == CRASH_COVE - 1, "retail music scrolls backwards");
	CTR_TEST_CHECK(s_previewRetail == CRASH_COVE - 1, "changing the retail selection updates the preview");
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(strcmp(view.musicTrack, "localized blizzard") == 0, "scrolling resolves the selected level's localized name");
	s_trackReviewRow = TRACK_REVIEW_TRACK;
	MM_ContentImport_Update(BTN_DOWN);
	CTR_TEST_CHECK(s_sound == 0, "review navigation uses the shared menu navigation sound");
	MM_ContentImport_Update(BTN_DOWN);
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_trackReviewEditing && s_editResult == NATIVE_TEXT_EDIT_ACTIVE && s_sound == 1,
	               "name opens the keyboard editor with the shared confirmation sound");
	CTR_TEST_CHECK(s_characterLimit == CONTENT_METADATA_TEXT_CHARACTERS, "import review limits metadata to 30 characters");
	s_editResult = NATIVE_TEXT_EDIT_CANCELLED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackReviewEditing && s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW, "escape cancels text editing only");
	MM_ContentImport_Update(BTN_CROSS);
	s_editValue = "New Name";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(strcmp(s_lastTitle, "New Name") == 0 && strcmp(s_lastAuthor, "Author") == 0,
	               "enter saves the edited name without changing attribution");
	const int reloads = s_trackReloads;
	s_trackReviewRow = TRACK_REVIEW_TRACKROM_LOD;
	MM_ContentImport_Update(BTN_LEFT);
	CTR_TEST_CHECK(s_savedLod == NATIVE_TRACK_ROM_LOD_OFF && s_trackReloads == reloads + 1,
	               "cycling back from automatic LOD saves Off and reloads the reviewed track once");
	s_trackReviewRow = TRACK_REVIEW_MINIMAP;
	MM_ContentImport_Update(BTN_CROSS);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.minimapPage, "minimap opens its page for the reviewed track");
	s_trackMinimapPage.row = TRACK_MINIMAP_ROW_STYLE;
	MM_ContentImport_Update(BTN_LEFT);
	CTR_TEST_CHECK(s_minimapChoice == -1, "styles that were not generated are not offered");
	s_trackMinimapPage.row = TRACK_MINIMAP_ROW_GENERATE;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_minimapGenerations == 1 && s_minimapChoice == NATIVE_TRACK_MAP_DETAILED,
	               "generating shows the detailed style instead of a missing map");
	s_trackMinimapPage.row = TRACK_MINIMAP_ROW_STYLE;
	MM_ContentImport_Update(BTN_LEFT);
	CTR_TEST_CHECK(s_minimapChoice == NATIVE_TRACK_MAP_SIMPLE, "the style row cycles the choices");
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(!s_trackMinimapPage.open, "back returns to the review");
	s_trackReviewRow = TRACK_REVIEW_PREVIEW;
	MM_ContentImport_Update(BTN_CROSS);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.previewTrack != NULL, "preview image opens its page for the reviewed track");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_trackPreviewPage.choosing, "import from file opens the image dialog");
	s_dialogResult = NATIVE_FOLDER_DIALOG_CANCELLED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackPreviewPage.choosing && s_previewImports == 0, "a cancelled dialog imports nothing");
	MM_ContentImport_Update(BTN_CROSS);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_previewImports == 1 && s_trackPreviewPage.message != NULL, "an unreadable image is reported");
	s_previewImportResult = 1;
	MM_ContentImport_Update(BTN_CROSS);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_previewImports == 2 && s_trackPreviewPage.message == NULL, "a chosen image is imported");
	s_trackPreviewPage.row = TRACK_PREVIEW_ROW_GENERATE;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_captureTrack != NULL && s_trackPreviewPage.generating, "generate captures the reviewed track from its page");
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_trackPreviewPage.open && s_trackPreviewPage.generating && s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW,
	               "the page ignores input while the capture runs");
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_FAILED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackPreviewPage.generating && s_trackPreviewPage.message != NULL, "a failed capture is reported");
	MM_ContentImport_Update(BTN_CROSS);
	s_captureState = NATIVE_TRACK_PREVIEW_CAPTURE_SAVED;
	int loads = s_previewWindowLoads;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(!s_trackPreviewPage.generating && s_trackPreviewPage.message == NULL && s_previewWindowLoads > loads,
	               "a saved capture reloads the shown preview");
	MM_ContentImport_Update(BTN_TRIANGLE);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.previewTrack == NULL && s_contentImportState == CONTENT_IMPORT_TRACK_REVIEW && s_discards == 0,
	               "back leaves the preview page but keeps the review");
	s_sound = 0;
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_discards == 0 && s_sound == 2 && s_previewRestores > 0 &&
	               s_previewRequestsSinceRestore == 0, "back leaves the track review for the summary and restores the menu music");
	s_sound = 0;
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_discards == 0 && s_sound == 2 && s_contentReviewRow == CONTENT_REVIEW_CANCEL, "back from the summary only selects the cancel row");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_discards == 1 && s_commits == 0 && s_refresh == 0 && s_contentImportState == CONTENT_IMPORT_DISCARDING,
	               "which starts asynchronous cleanup");
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_DISCARDING, "review cleanup remains responsive while pending");
	s_patchResult = -1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_DISCARD_FAILED && s_contentImportMessage == LNG_EXPANDED_TRACKS_CLEANUP_FAILED,
	               "failed cleanup offers a retry even if staged files were partially removed");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_DISCARDING && s_discards == 2, "cleanup can be retried after a failure");
	s_patchResult = 1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT, "completed cleanup displays its result");
	MM_ContentImport_Update(BTN_CROSS);
	s_prepareError = LNG_EXPANDED_IMPORT_INVALID_FILES;
	MM_ContentImport_Open(CONTENT_IMPORT_TRACK_FOLDER);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && s_contentImportMessage == s_prepareError &&
	               s_commits == 0 && s_refresh == 0, "an invalid folder reports its error without publishing");
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Open(CONTENT_IMPORT_CHARACTER_FOLDER);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_preparedCharacters == 1 && s_prepared == 2 && s_contentImportState == CONTENT_IMPORT_RESULT,
	               "a character folder is prepared by the character importer, not the track importer");
	MM_ContentImport_Update(BTN_CROSS);
	s_prepareError = LNG_RESULT_OK;
	s_musicAvailable = 1;
	s_musicRetail = -1;
	s_musicIdentity[0] = '\0';
	s_installedRegistry = NativeTrackRegistry_Create();
	struct NativeTrackMetadata installed = {.identity = "local:installed", .title = "Installed", .levPath = "installed.lev",
	                                        .vrmPath = "installed.vrm", .scaPath = "installed.sca"};
	NativeTrackRegistry_Add(s_installedRegistry, &installed, NULL);
	CTR_TEST_SECTION("adventure file");
	MM_ContentImport_Open(CONTENT_IMPORT_ADVENTURE_FILE);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_RESULT && strcmp(MM_ContentImport_Message(), "IMPORTED C:/source") == 0,
	               "it goes to the adventure library, which says what came of it");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_CLOSED, "with nothing to review");
	CTR_TEST_SECTION("patch review and confirmation");
	MM_ContentImport_Open(CONTENT_IMPORT_PATCH);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_cancel == 1 && s_commits == 0, "back requests cancellation of a running patch");
	s_patchResult = -1;
	MM_ContentImport_Update(0);
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Open(CONTENT_IMPORT_PATCH);
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	MM_ContentImport_Update(0);
	s_patchResult = 1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && s_commits == 0, "a prepared patch opens review before publication");
	PressReviewRow(CONTENT_REVIEW_TRACKS);
	s_trackReviewRow = TRACK_REVIEW_RELIC_TIMES;
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(!view.relicAvailable, "unknown relic compatibility disables the relic time row");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(!s_relicPage, "a track without detected relic support cannot open relic time editing");
	struct NativeTrackRegistry *relicRegistry = NativeTrackRegistry_Create();
	struct NativeTrackMetadata relicTrack = {.identity = "local:relic", .title = "Relic", .levPath = "relic.lev", .vrmPath = "relic.vrm",
	    .detectionKnown = 1, .detectedModes = NATIVE_TRACK_DETECTED_RELIC};
	NativeTrackRegistry_Add(relicRegistry, &relicTrack, NULL);
	struct NativeTrackRegistry *originalReview = s_trackReviewRegistry;
	s_trackReviewRegistry = relicRegistry;
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.relicAvailable, "detected relic support enables the relic time row");
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_relicPage, "a track with relic support can open relic time editing");
	MM_ContentImport_Update(BTN_TRIANGLE);
	NativeTrackRegistry_Destroy(relicRegistry);
	s_trackReviewRegistry = originalReview;
	s_trackReviewRow = TRACK_REVIEW_TRACK;
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(strcmp(view.musicSource, "Custom") == 0 && view.musicIndex == 1 && view.musicTrack == NULL,
	               "an imported custom song is selected by default");
 	CTR_TEST_CHECK(view.included && MM_TrackImport_IncludedCount() == 2, "all imported tracks are selected initially");
	s_trackReviewRow = TRACK_REVIEW_INCLUDE;
	MM_ContentImport_Update(BTN_CROSS);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(!view.included && MM_TrackImport_IncludedCount() == 1, "a track can be excluded without removing it from review");
	s_trackReviewIndex = 1;
	MM_ContentImport_Update(BTN_CROSS);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(!view.included && MM_TrackImport_IncludedCount() == 0, "every candidate can be excluded");
	s_trackReviewRow = TRACK_REVIEW_BACK;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(ContentReview_IncludedCount(CONTENT_REVIEW_TRACKS) == 0 && ContentReview_TotalCount(CONTENT_REVIEW_TRACKS) == 2,
	               "the summary counts the selected tracks out of those found");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_commits == 0 && s_contentImportState == CONTENT_IMPORT_REVIEW && s_contentImportMessage == LNG_EXPANDED_CONTENT_SELECT_ONE,
	               "an empty selection cannot be confirmed");
	PressReviewRow(CONTENT_REVIEW_TRACKS);
	CTR_TEST_CHECK(MM_TrackImport_GetReview(&view) && view.index == 1 && view.row == TRACK_REVIEW_TRACK && !view.included,
	               "the review reopens on the same track with its choices");
	s_trackReviewRow = TRACK_REVIEW_INCLUDE;
	MM_ContentImport_Update(BTN_CROSS);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.included && MM_TrackImport_IncludedCount() == 1, "an excluded track can be restored");
	s_trackReviewIndex = 0;
	s_trackReviewRow = TRACK_REVIEW_MUSIC_TRACK;
	MM_ContentImport_Update(BTN_RIGHT);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.musicIndex == 2 && strcmp(s_musicIdentity, "local:other") == 0,
	               "custom music can select another track in the current import");
	CTR_TEST_CHECK(strcmp(s_previewIdentity, "local:other") == 0, "the selected staged music is previewed");
	MM_ContentImport_Update(BTN_RIGHT);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(view.musicIndex == 1 && strcmp(s_musicIdentity, "local:track") == 0,
	               "custom choices wrap within this import and exclude installed tracks");
	/* A candidate without its own SCA can still use another candidate's audio. */
	NativeTrackRegistry_Destroy(s_trackReviewRegistry);
	s_musicAvailable = 2;
	s_trackReviewRegistry = NativeTrackLibrary_Scan("C:/staged", NULL);
	s_musicIdentity[0] = '\0';
	s_musicRetail = -1;
	s_trackReviewRow = TRACK_REVIEW_MUSIC_SOURCE;
	MM_ContentImport_Update(BTN_RIGHT);
	MM_TrackImport_GetReview(&view);
	CTR_TEST_CHECK(strcmp(view.musicSource, "Custom") == 0 && strcmp(s_musicIdentity, "local:other") == 0 &&
	               strcmp(s_previewIdentity, "local:other") == 0,
	               "a track without local audio can select and preview another candidate's SCA");
	MM_ContentImport_Update(BTN_TRIANGLE);
	s_contentReviewRow = CONTENT_REVIEW_TRACKS;
	for (int row = CONTENT_REVIEW_TRACKS; row < CONTENT_REVIEW_CONFIRM; row++)
	{
		MM_ContentImport_Update(BTN_DOWN);
	}
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_commits == 1 && s_refresh == 0 && s_contentImportState == CONTENT_IMPORT_INSTALLING,
	               "confirm starts installation without blocking for completion");
	s_patchResult = 1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_commits == 1 && s_refresh == 1 && s_contentImportState == CONTENT_IMPORT_RESULT,
	               "confirm publishes the reviewed patch and refreshes the library");
	CTR_TEST_SECTION("track and character reviews");
	MM_ContentImport_Reset();
	s_excluded = 0;
	s_characterCount = 1;
	s_characterCandidate.included = true;
	MM_ContentImport_ReviewOpen();
	struct CharacterImportReviewView characterView;
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && !MM_TrackImport_GetReview(&view) && !MM_ContentImport_GetCharacterReview(&characterView),
	               "an import opens on the summary");
	int commitsBefore = s_commits;
	s_portraits = 0;
	PressReviewRow(CONTENT_REVIEW_CHARACTERS);
	CTR_TEST_CHECK(s_portraits == 1, "a portrait is read when its character is shown");
	CTR_TEST_CHECK(s_commits == commitsBefore && MM_ContentImport_GetCharacterReview(&characterView) && !MM_TrackImport_GetReview(&view),
	               "any review can be opened first");
	CTR_TEST_CHECK(characterView.row == CHARACTER_MENU_SELECTOR && characterView.index == 0 && characterView.count == 1,
	               "the transition does not reprocess confirm on the destination character page");
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++) { data.MetaDataCharacters[i].name_Debug = "polar"; }
	s_characterReviewRow = CHARACTER_MENU_SKIN;
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_GetCharacterReview(&characterView);
	CTR_TEST_CHECK(characterView.skinOpen && characterView.skinRow == 0,
	               "skin selection opens in review without reusing its opening confirm");
	MM_ContentImport_Update(BTN_DOWN);
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_GetCharacterReview(&characterView);
	CTR_TEST_CHECK(!characterView.skinOpen && characterView.row == CHARACTER_MENU_SKIN &&
	               strcmp(s_characterCandidate.metadata.skinOf, "polar") == 0 && s_commits == commitsBefore,
	               "confirming a parent saves it to the staged candidate without publishing");
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Update(BTN_UP);
	MM_ContentImport_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(!s_characterReviewSkinOpen && strcmp(s_characterCandidate.metadata.skinOf, "polar") == 0,
	               "back closes the skin choices without changing the staged parent");
	s_characterReviewRow = CHARACTER_MENU_MODELS;
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_GetCharacterReview(&characterView);
	CTR_TEST_CHECK(characterView.modelsPage != NULL && s_modelChanges == 0 && s_commits == commitsBefore,
	               "review opens the shared model editor without publishing or reusing its opening confirm");
	MM_ContentImport_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_modelChanges == 1, "model changes in the shared import editor go to the staged candidate owner");
	int modelDiscards = s_discards;
	MM_ContentImport_Update(BTN_TRIANGLE);
	MM_ContentImport_GetCharacterReview(&characterView);
	CTR_TEST_CHECK(characterView.modelsPage == NULL && characterView.row == CHARACTER_MENU_MODELS && s_discards == modelDiscards,
	               "back from model editing returns to review without cancelling the batch");
	s_characterReviewRow = CHARACTER_MENU_STATUS;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(!s_characterCandidate.included, "character inclusion is independent of the track selection");
	s_characterReviewRow = CHARACTER_MENU_BACK;
	MM_ContentImport_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && ContentReview_IncludedCount(CONTENT_REVIEW_CHARACTERS) == 0 &&
	               ContentReview_TotalCount(CONTENT_REVIEW_CHARACTERS) == 1 && s_discards == modelDiscards, "leaving keeps the choice for the summary");
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_commits == commitsBefore + 1 && s_contentImportState == CONTENT_IMPORT_INSTALLING,
	               "selected tracks may be imported even when every character is excluded");
	s_patchResult = -1;
	MM_ContentImport_Update(0);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && ContentReview_IncludedCount(CONTENT_REVIEW_CHARACTERS) == 0,
	               "a mixed publication failure returns to the summary with the staged selections intact");
	MM_ContentImport_Reset();
	s_noTracks = true;
	s_characterCandidate.included = true;
	int scansBefore = s_trackScans;
	MM_ContentImport_ReviewOpen();
	CTR_TEST_CHECK(s_trackScans == scansBefore, "opening a character-only review does not scan a track registry");
	CTR_TEST_CHECK(s_contentReviewRow == CONTENT_REVIEW_CHARACTERS, "and starts on the characters");
	PressReviewRow(CONTENT_REVIEW_TRACKS);
	CTR_TEST_CHECK(s_contentImportState == CONTENT_IMPORT_REVIEW && !MM_TrackImport_GetReview(&view), "there is no empty track review to open");
	PressReviewRow(CONTENT_REVIEW_CHARACTERS);
	s_characterReviewRow = CHARACTER_MENU_STATUS;
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Update(BTN_TRIANGLE);
	commitsBefore = s_commits;
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_commits == commitsBefore && s_contentImportState == CONTENT_IMPORT_REVIEW,
	               "an entirely excluded character-only batch cannot be published");
	PressReviewRow(CONTENT_REVIEW_CHARACTERS);
	s_characterReviewRow = CHARACTER_MENU_STATUS;
	MM_ContentImport_Update(BTN_CROSS);
	MM_ContentImport_Update(BTN_TRIANGLE);
	PressReviewRow(CONTENT_REVIEW_CONFIRM);
	CTR_TEST_CHECK(s_commits == commitsBefore + 1 && s_contentImportState == CONTENT_IMPORT_INSTALLING,
	               "character-only patches can confirm without selecting a track");
	s_patchResult = 1;
	MM_ContentImport_Update(0);
	MM_ContentImport_Reset();
	s_noTracks = false;
	MM_ContentImport_ReviewOpen();
	int discardsBefore = s_discards;
	PressReviewRow(CONTENT_REVIEW_CANCEL);
	CTR_TEST_CHECK(s_discards == discardsBefore + 1 && s_contentImportState == CONTENT_IMPORT_DISCARDING,
	               "cancelling the summary discards the complete staged import");
	s_patchResult = 1;
	MM_ContentImport_Update(0);
	MM_ContentImport_Reset();
	TestAdventureReview();
	NativeTrackRegistry_Destroy(s_installedRegistry);
	TestReviewAuthor();
	TestImportPreviews();
	TestCharacterColor();
	return CtrTest_Summary();
}
