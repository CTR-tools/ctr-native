#include <shared/ctr_test.h>
#include <common.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <platform/text/native_text_edit.h>
#include <custom-content/content_import_view.h>
#include <platform/config/native_profile.h>

struct sData sdata_static;
struct Data data;
struct OverlayDATA_232 D232;
static int s_promptDraws, s_cursorDraws;
static int s_drawOrder, s_promptOrder, s_promptBoxOrder, s_frameOrder, s_promptY;
static RECT s_promptRect;
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags)
{
	(void)text; (void)x; (void)width; (void)font; (void)flags;
	s_promptY = y;
	s_promptOrder = ++s_drawOrder;
	s_promptDraws++;
	return 8;
}
#include <platform/config/native_config_ini.c>
#include <platform/config/native_config.c>

static struct GameTracker s_tracker;
static struct DB s_buffer;
static int s_configSaves;
static int s_controlsSaves;
static int s_languageApplied;
static int s_textCatalogReloaded;
static int s_voiceRefreshed;
static int s_textExportCalls;
static int s_europeTextAvailable = 1;
static bool s_recordLanguageDraw;
static int s_languageDrawSequence;
static int s_languagePopupDraw;
static int s_languageUnderlyingDraw;
static bool s_capturing;
static bool s_pickerOpen;
static NativeConfig s_initialConfig;
static struct RectMenu s_caller;
static const char *s_observedLabel;
static bool s_observingRow;
static bool s_valueDrawn;
static int s_valueFlags;
static char s_valueText[64];
static bool s_sliderDrawn;
static RECT s_sliderMarker;
static s16 s_sliderTriangle[6];
static int s_sliderBoxCount;
static s16 s_centerX;
static int s_frameDrawStyle;
static int s_volumes[GAME_OPTIONS_VOLUME_COUNT];
static int s_stereo;
static int s_previewRow;
static bool s_previewPlaying;
static char *s_strings[LNG_STEREO + 1];
static bool s_hubLoaded;
static int s_hubDestroys;
static int s_hubUpdates;
static int s_unpauses;
static int s_backgroundDeactivations;
static int s_trackImportOpened;
static int s_trackRefreshCalls;
static int s_trackRefreshSuccess = 1;
static int s_characterRefreshCalls;
static int s_characterIconRefreshes;
static NativeProfileStartupStatus s_profileStatus = PROFILE_STARTUP_READY;
static ConfigLoadResult s_profileConfigResult = CONFIG_LOAD_OK;
static ConfigLoadResult s_profileSelectResult = CONFIG_LOAD_OK;
static ConfigProfile s_selectedProfile;
static bool s_profileApplied;
static int s_profileSelectCalls;
static bool s_profileChangeTextPriority;
static bool s_profileEnableDeveloper;
static bool s_recordProfileLabels;
static int s_profileVanillaLabels, s_profileCancelLabels;
static ConfigLoadResult s_savedProfileResult = CONFIG_LOAD_NOT_FOUND;
static ConfigProfile s_savedProfile;
static bool s_recordProfileMarker;
static int s_profileMarkers;

ConfigLoadResult NativeConfig_LoadProfile(ConfigProfile *profile)
{
	if (s_savedProfileResult == CONFIG_LOAD_OK) { *profile = s_savedProfile; }
	return s_savedProfileResult;
}

NativeProfileStartupStatus NativeProfile_GetStartupStatus(void) { return s_profileStatus; }
ConfigLoadResult NativeProfile_GetStartupConfigResult(void) { return s_profileConfigResult; }
ConfigLoadResult NativeProfile_Select(ConfigProfile profile, bool apply)
{
	s_selectedProfile = profile;
	s_profileApplied = apply;
	s_profileSelectCalls++;
	if (s_profileSelectResult == CONFIG_LOAD_OK && apply && s_profileChangeTextPriority)
	{
		g_config.retailTextPriority = RETAIL_TEXT_PRIORITY_ISO_EU;
	}
	if (s_profileSelectResult == CONFIG_LOAD_OK && apply && s_profileEnableDeveloper)
	{
		g_config.developerHacksEnabled = true;
	}
	return s_profileSelectResult;
}

const char *LANG_GetString(s32 index)
{
	if (s_recordProfileLabels && index == LNG_EXPANDED_CONFIG_VANILLA) { s_profileVanillaLabels++; }
	if (s_recordProfileLabels && index == LNG_CANCEL) { s_profileCancelLabels++; }
	switch (index)
	{
	case LNG_CANCEL: return "Cancel";
	case LNG_EXPANDED_TRACKS_REFRESH_SUMMARY: return "TRACKS: {tracks}  REJECTED: {rejected}";
	case LNG_EXPANDED_TRACKS_IMPORT: return "Import";
	case LNG_EXPANDED_CONTENT_CHARACTERS: return "Characters";
	case LNG_EXPANDED_TRACKS_AUTHOR: return "Author";
	case LNG_EXPANDED_TRACKS_MODES: return "Modes";
	case LNG_EXPANDED_TRACKS_UNKNOWN: return "Unknown";
	case LNG_EXPANDED_TRACKS_NONE_IMPORTED: return "No tracks imported";
	case LNG_EXPANDED_TRACKS_REFRESH_FAILED: return "Refresh failed";
	default: break;
	}
	static char values[LNG_EXPANDED_STRING_COUNT][48];
	if (index < LNG_EXPANDED_STRING_BASE || index >= LNG_EXPANDED_STRING_END)
	{
		return "";
	}
	char *value = values[index - LNG_EXPANDED_STRING_BASE];
	snprintf(value, sizeof(values[0]), "TEXT ID %d", (int)index);
	return value;
}
static int s_lastMenuSound = -1;
static int s_sectionFont = -1;
static int s_trackFixtureCount;
static int s_trackFixtureEnabled = 1;
static int s_trackDeleteSuccess;
static struct NativeTrackMetadata s_trackFixture = {.identity = "test:track", .title = "Test Track", .author = "Test Author", .detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL, .detectionKnown = 1};
static enum NativeTextEditResult s_editResult;
static const char *s_editValue;
static char s_savedTitle[256], s_savedAuthor[256];
static int s_savedMusic = -1, s_musicPreviewRequests, s_musicPreviewRestores;
static int s_previewRetail;
static const struct NativeTrackMetadata *s_previewTrack;
static size_t s_editCharacterLimit;
static int s_trackNumberDraws;
static int s_trackDetailRows[2];
static int s_allModesY;
static int s_unknownModesY;
static int s_emptyTracksY;
static int s_importRowColor;
static int s_charactersRowColor;
static struct RectMenu *s_chaosCaller;

// Count menu persistence calls without touching any real configuration file.
static void ConfigMenuTest_Save(void);
#define NativeConfig_Save ConfigMenuTest_Save
#include <game/230/custom-content/MM_CustomContent.c>

int NativeFileDialog_OpenImage(void) { return 0; }
bool NativeTrackPreview_StartCapture(const struct NativeTrackMetadata *track) { (void)track; return false; }
enum NativeTrackPreviewCapture NativeTrackPreview_PollCapture(void) { return NATIVE_TRACK_PREVIEW_CAPTURE_IDLE; }
void NativeTrackPreview_CancelCapture(void) {}
bool NativeTrackPreview_StartAcquire(const struct NativeTrackMetadata *track) { (void)track; return false; }
int NativeTrackPreview_Exists(const struct NativeTrackMetadata *track) { (void)track; return 1; }
enum NativeFolderDialogResult NativeFolderDialog_Result(void) { return NATIVE_FOLDER_DIALOG_CANCELLED; }
const char *NativeFolderDialog_Path(void) { return ""; }
int NativeTrackPreview_Import(const struct NativeTrackMetadata *track, const char *source)
{
	(void)track;
	(void)source;
	return 0;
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
	(void)track; (void)choice; (void)map;
	return false;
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
#include <game/230/custom-characters/MM_CustomCharacters.c>
#include <game/230/config/MM_ProfileMenu.c>
#include <game/230/config/MM_ConfigMenu.c>
#include <game/230/MM_AudioConfig.c>
#undef NativeConfig_Save
#include <game/UI/UI_VolumeSlider.c>
#include <game/RaceConfig.c>
int AdventureSession_CupHub(void) { return GEM_STONE_VALLEY; }
#include <game/MAIN/MainFreeze.c>

// The menu has no public page/scroll accessor; inspect those internals only to
// distinguish staying at the section list from accidentally reopening a page.

static void ConfigMenuTest_Save(void) { s_configSaves++; }
void LANG_Refresh(int slot) { s_textCatalogReloaded = slot; }
const char *NativeAssets_GetBaseDir(void)
{
	CtrTest_Bail("menu tests must not access configuration files");
	return NULL;
}
const char *NativeAssets_GetAssetDir(void) { return "fixture-assets"; }
int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track) { (void)track; return s_savedMusic; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{ return track != NULL && track->detectionKnown && (track->detectedModes & mode) != 0; }
unsigned int NativeTrackLibrary_RelicTime(const struct NativeTrackMetadata *track, int tier) { (void)track; return 12000 + tier * 3000; }
void NativeTrackLibrary_FormatRelicTime(unsigned int time, char *text, size_t size) { snprintf(text, size, "%u:%02u:%02u", time / 6000 % 100, time / 100 % 60, time % 100); }
int NativeTrackLibrary_ParseRelicTime(const char *text, unsigned int *time) { (void)text; (void)time; return 1; }
int NativeTrackLibrary_SetRelicTime(const struct NativeTrackMetadata *track, int tier, const char *text) { (void)track; (void)tier; (void)text; return 1; }
int NativeTrackLibrary_SetDetails(const struct NativeTrackMetadata *track, const char *title, const char *author)
{ (void)track; snprintf(s_savedTitle, sizeof(s_savedTitle), "%s", title); snprintf(s_savedAuthor, sizeof(s_savedAuthor), "%s", author); return 1; }
int NativeTrackLibrary_SetMusic(const struct NativeTrackMetadata *track, int retail, int custom)
{ (void)track; (void)custom; s_savedMusic = retail; return 1; }
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track)
{ return track != NULL && (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_ON || (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_AUTO && track->trackRomLodDetected)); }
int NativeTrackLibrary_SetTrackRomLod(const struct NativeTrackMetadata *track, int mode)
{ (void)track; (void)mode; return 1; }
int NativeTrackRegistry_Find(const struct NativeTrackRegistry *registry, const char *identity, int *level)
{ (void)registry; (void)identity; if (level != NULL) { *level = NATIVE_TRACK_CUSTOM_ID_BASE; } return 1; }
int NativeTextEdit_BeginForGame(const char *initial, size_t maxBytes) { (void)initial; (void)maxBytes; s_editResult = NATIVE_TEXT_EDIT_ACTIVE; return 1; }
void NativeTextEdit_LimitCharacters(size_t maxCharacters) { s_editCharacterLimit = maxCharacters; }
enum NativeTextEditResult NativeTextEdit_Result(void) { return s_editResult; }
const char *NativeTextEdit_Value(void) { return s_editValue; }
void NativeTextEdit_Close(void) {}
void MusicPreview_Request(int retail, const struct NativeTrackMetadata *track) { s_previewRetail = retail; s_previewTrack = track; s_musicPreviewRequests++; }
void MusicPreview_Restore(void) { s_musicPreviewRestores++; }
int NativeTrackLibrary_Delete(const struct NativeTrackMetadata *track, const char *directory)
{
	(void)track; (void)directory;
	return s_trackDeleteSuccess;
}
int NativeTrackLibrary_Refresh(const char *directory, struct NativeTrackScanResult *result)
{
	if (strcmp(directory, "fixture-assets/tracks") != 0) { CtrTest_Bail("unexpected track refresh path"); }
	s_trackRefreshCalls++;
	if (s_trackRefreshSuccess && result != NULL)
	{
		result->installed = 2;
		result->rejected = 1;
		s_trackFixtureCount = 2;
	}
	return s_trackRefreshSuccess;
}
int NativeTrackLibrary_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track) { (void)registry; (void)track; return 1; }
void NativeControls_Save(void) { s_controlsSaves++; }
int NativeLanguageDisc_HasText(int slot) { return slot == 5; }
int NativeLanguageDisc_HasAnyText(void) { return s_europeTextAvailable; }
enum NativeTextExportResult NativeTextExport_Active(int slot, NativeTextExport_GetString getString)
{ (void)slot; (void)getString; s_textExportCalls++; return NATIVE_TEXT_EXPORT_OK; }
static bool s_customLanguageAvailable;
int NativeTextRuntime_HasText(int slot) { return s_customLanguageAvailable && slot == NATIVE_TEXT_CUSTOM_FIRST; }
int NativeTextRuntime_LanguageCount(void) { return s_customLanguageAvailable ? 7 : 6; }
int NativeTextRuntime_LanguageAt(int index)
{
	static const int slots[] = {1, 3, 4, 5, 6, 7, NATIVE_TEXT_CUSTOM_FIRST};
	return index >= 0 && index < NativeTextRuntime_LanguageCount() ? slots[index] : -1;
}
const char *NativeTextRuntime_LanguageId(int slot)
{
	switch (slot)
	{
	case 1: return "en";
	case 3: return "fr";
	case 4: return "de";
	case 5: return "it";
	case 6: return "es";
	case 7: return "nl";
	case NATIVE_TEXT_CUSTOM_FIRST: return "pt";
	default: return NULL;
	}
}
int NativeTextRuntime_LanguageSlot(const char *id)
{
	for (int i = 0; i < NativeTextRuntime_LanguageCount(); i++)
	{
		int slot = NativeTextRuntime_LanguageAt(i);
		if (strcmp(id, NativeTextRuntime_LanguageId(slot)) == 0) { return slot; }
	}
	return -1;
}
const char *NativeTextRuntime_LanguageSelfName(int slot)
{
	if (slot == NATIVE_LANGUAGE_FRENCH) { return "FRANCAIS"; }
	return slot == NATIVE_TEXT_CUSTOM_FIRST ? "PORTUGUES" : NULL;
}
int NativeLanguageDisc_HasVoice(int slot) { return slot == 4; }
const char *LOAD_LanguageSelfName(int slot)
{
	switch (slot)
	{
	case NATIVE_LANGUAGE_ENGLISH: return "English";
	case NATIVE_LANGUAGE_FRENCH: return "DISC FRENCH";
	case NATIVE_LANGUAGE_GERMAN: return "DISC GERMAN";
	case NATIVE_LANGUAGE_ITALIAN: return "DISC ITALIAN";
	default: return NULL;
	}
}
int LOAD_ApplyLanguage(int slot) { s_languageApplied = slot; return 1; }
void NativeAudio_RefreshVoiceLanguage(void) { s_voiceRefreshed++; }
void GhostTape_Destroy(void) {}
void MainRaceTrack_RequestLoad(s16 level) { (void)level; }
b32 RaceFlag_IsFullyOnScreen(void) { return false; }
b32 RaceFlag_IsFullyOffScreen(void) { return true; }
void RaceFlag_BeginTransition(s32 direction) { (void)direction; }
void ElimBG_Activate(struct GameTracker *tracker) { (void)tracker; }
void ElimBG_Deactivate(struct GameTracker *tracker) { (void)tracker; s_backgroundDeactivations++; }
void MainFrame_TogglePauseAudio(b32 paused) { s_unpauses += !paused; }
void RECTMENU_Show(struct RectMenu *menu) { sdata->ptrDesiredMenu = menu; }
void RECTMENU_Hide(struct RectMenu *menu) { (void)menu; }
b32 LOAD_IsOpen_AdvHub(void) { return s_hubLoaded; }
void AH_Pause_Destroy(void) { s_hubDestroys++; }
void AH_Pause_Update(void) { s_hubUpdates++; }
b32 VehPickupItem_MaskBoolGoodGuy(struct Driver *driver) { (void)driver; return true; }
void MM_ChaosConfig_OpenReadOnly(struct RectMenu *menu) { s_chaosCaller = menu; }
void NativeControls_CancelCapture(void) { s_capturing = false; }
s32 howl_VolumeGet(s32 type) { return s_volumes[type]; }
void howl_VolumeSet(s32 type, u8 volume) { s_volumes[type] = volume; }
s32 howl_ModeGet(void) { return s_stereo; }
void howl_ModeSet(s32 mode) { s_stereo = mode; }
void OptionsMenu_TestSound(s32 row, b32 playing)
{
	s_previewRow = row;
	s_previewPlaying = playing;
}
void MM_MenuProc_Controls(struct RectMenu *menu) { (void)menu; }
static enum ContentImportSource s_importSource;
void MM_ContentImport_Open(enum ContentImportSource source) { s_trackImportOpened++; s_importSource = source; }
static int s_adventuresOpened;
struct RectMenu *MM_AdventureLibrary_Manage(struct RectMenu *returnMenu) { s_adventuresOpened++; return returnMenu; }
void MM_ContentImport_Reset(void) {}
static struct NativeCharacterMetadata s_characterFixture;
static struct NativeCharacterMetadata s_characterChild;
static bool s_characterInstalled;
static bool s_characterChildInstalled;
static int s_characterIconDraws;
static u32 *s_characterIconOT;
static int s_characterFrameDraws;
static size_t s_modelChoices;
static int s_modelPrepares;
const char *UI_EngineStats_ClassName(int engine) { (void)engine; return "ENGINE"; }
size_t NativeCharacterLibrary_Count(void) { return (s_characterInstalled ? 1 : 0) + (s_characterChildInstalled ? 1 : 0); }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	if (s_characterInstalled && index-- == 0) { return &s_characterFixture; }
	return s_characterChildInstalled && index == 0 ? &s_characterChild : NULL;
}
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	if (identity == NULL) { return NULL; }
	if (s_characterInstalled && strcmp(identity, s_characterFixture.identity) == 0) { return &s_characterFixture; }
	return s_characterChildInstalled && strcmp(identity, s_characterChild.identity) == 0 ? &s_characterChild : NULL;
}
size_t NativeCharacterLibrary_IndexOf(const struct NativeCharacterMetadata *entry) { (void)entry; return 0; }
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *)) { (void)resolveBase; }
bool NativeCharacterLibrary_SkinParent(const struct NativeCharacterMetadata *entry, int *retailID, const struct NativeCharacterMetadata **parent)
{
	(void)entry; (void)retailID; (void)parent;
	return false;
}
size_t NativeCharacterLibrary_ActiveCount(void) { return s_characterInstalled && s_characterFixture.active ? 1 : 0; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index) { return NativeCharacterLibrary_Get(index); }
int NativeCharacterLibrary_SetActive(const struct NativeCharacterMetadata *entry, bool active) { (void)entry; s_characterFixture.active = active; return 1; }
int NativeCharacterLibrary_Save(const struct NativeCharacterMetadata *entry) { s_characterFixture = *entry; return 1; }
int NativeCharacterLibrary_SetModel(const struct NativeCharacterMetadata *entry, int detail, const char *relative) { (void)entry; (void)detail; (void)relative; return 1; }
int NativeCharacterLibrary_SetAnimation(const struct NativeCharacterMetadata *entry, int animation, int source) { (void)entry; (void)animation; (void)source; return 1; }
int NativeCharacterLibrary_SetVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing) { (void)entry; (void)source; (void)muteMissing; return 1; }
const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa) { (void)directory; (void)index; (void)xa; return NULL; }
const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa)
{
	const char *path = xa ? entry->xaVoices[index] : entry->shortVoices[index];
	return path[0] != '\0' ? path : NULL;
}
void CDSYS_XAPauseForce(void) {}
int CDSYS_XAPlay(int category, int voice) { (void)category; (void)voice; return 1; }
const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	return detail >= 0 && detail < NATIVE_CHARACTER_MODEL_DETAILS && entry->models[detail][0] != '\0' ? entry->models[detail] : NULL;
}
struct NativeCharacterModels *NativeCharacterLibrary_ScanModels(const struct NativeCharacterMetadata *entry) { return (struct NativeCharacterModels *)entry; }
size_t NativeCharacterModels_Count(const struct NativeCharacterModels *models) { (void)models; return s_modelChoices; }
const char *NativeCharacterModels_Get(const struct NativeCharacterModels *models, size_t index) { (void)models; return index < s_modelChoices ? (index == 0 ? "models/hi.ctr" : "models/med.ctr") : NULL; }
bool NativeCharacterModels_IsPodium(const struct NativeCharacterModels *models, size_t index) { (void)models; (void)index; return false; }
void NativeCharacterModels_Free(struct NativeCharacterModels *models) { (void)models; }
int NativeCharacterLibrary_Delete(const struct NativeCharacterMetadata *entry) { (void)entry; s_characterInstalled = false; return 1; }
void LOAD_PrepareCharacterIcons(void) {}
int NativeCharacterLibrary_RefreshAssets(void) { s_characterRefreshCalls++; return 1; }
void LOAD_RefreshCharacterIcons(void) { s_characterIconRefreshes++; }
struct Icon *LOAD_GetCharacterIcon(struct CharacterReference reference) { (void)reference; static struct Icon icon; return &icon; }
struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *path, const unsigned char *animations)
{
	(void)baseID; (void)path; (void)animations; s_modelPrepares++; return NULL;
}
int NativeCharacterModel_AnimationCount(const char *path) { (void)path; return 0; }
void LOAD_ReleaseCharacterModelCandidate(void) {}
void MM_Characters_ClosePreview(void) {}
void MM_Characters_DrawPreview(const RECT *window, struct Model *model, bool wheels, int animation)
{
	(void)window; (void)model; (void)wheels; (void)animation;
}
void RECTMENU_DrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prims, u32 *ot,
                         Color a, Color b, Color c, Color d, u8 blend, s16 scale)
{
	(void)icon; (void)x; (void)y; (void)prims; (void)ot; (void)a; (void)b; (void)c; (void)d; (void)blend; (void)scale;
	s_characterIconDraws++;
	s_characterIconOT = ot;
}
int MM_TrackImport_GetReview(struct TrackImportReviewView *view) { (void)view; return 0; }
int MM_ContentImport_GetCharacterReview(struct CharacterImportReviewView *view) { (void)view; return 0; }
int MM_ContentImport_Update(u32 buttons) { (void)buttons; return 0; }
const char *MM_ContentImport_Message(void) { return ""; }
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
size_t NativeTrackRegistry_Count(const struct NativeTrackRegistry *registry) { (void)registry; return (size_t)s_trackFixtureCount; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID)
{
	(void)registry; return s_trackFixtureCount && levelID == NATIVE_TRACK_CUSTOM_ID_BASE ? &s_trackFixture : NULL;
}
int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track) { (void)track; return s_trackFixtureEnabled; }
int NativeTrackLibrary_SetEnabled(const struct NativeTrackMetadata *track, int enabled) { (void)track; s_trackFixtureEnabled = enabled; return 1; }
b32 MM_Controls_IsPickerOpen(void) { return s_pickerOpen; }
u32 MM_Controls_MenuTapped(void) { return (u32)sdata->gGamepads->gamepad[0].buttonsTapped; }
void MM_Controls_ResetNavigation(void)
{
	s_pickerOpen = false;
	NativeControls_CancelCapture();
}

void RECTMENU_ClearInput(void)
{
	sdata->AnyPlayerTap = 0;
	sdata->AnyPlayerHold = 0;
	memset(sdata->buttonTapPerPlayer, 0, sizeof(sdata->buttonTapPerPlayer));
	memset(sdata->buttonHeldPerPlayer, 0, sizeof(sdata->buttonHeldPerPlayer));
}

int OtherFX_Play(u32 id, int flags) { s_lastMenuSound = (int)id; (void)flags; return 0; }
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text) * 8; }
void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	(void)y; (void)font; (void)ot;
	if (s_recordProfileMarker && strcmp(text, "-") == 0) { s_profileMarkers++; }
	if (strcmp(text, "_") == 0) { s_cursorDraws++; }
	if (strcmp(text, "1 / 1") == 0) { s_trackNumberDraws++; }
	if (s_recordLanguageDraw && strcmp(text, "English") == 0 && s_languagePopupDraw == 0)
	{
		s_languagePopupDraw = ++s_languageDrawSequence;
	}
	if (s_recordLanguageDraw && strcmp(text, LANG_GetString(LNG_EXPANDED_CONFIG_AUDIO)) == 0 && s_languageUnderlyingDraw == 0)
	{
		s_languageUnderlyingDraw = ++s_languageDrawSequence;
	}
	if (strcmp(text, LANG_GetString(LNG_EXPANDED_CONFIG_SYSTEM)) == 0)
	{
		s_sectionFont = font;
	}
	if (strcmp(text, "Import") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_importRowColor = flags;
	}
	if (strcmp(text, "Characters") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_charactersRowColor = flags;
	}
	if (strcmp(text, "Modes: Unknown") == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
	{
		s_unknownModesY = y;
	}
	if (strcmp(text, "No tracks imported") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_emptyTracksY = y;
	}
	if (strcmp(text, "Modes: TT, ARC, VS, CTR, REL, CRY") == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
	{
		s_allModesY = y;
	}
	const char *details[] = {"Author: Test Author", "Modes: TT"};
	for (int i = 0; i < 2; i++)
	{
		if (strcmp(text, details[i]) == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
		{
			s_trackDetailRows[i] = y;
		}
	}
	if ((flags & JUSTIFY_CENTER) != 0)
	{
		s_centerX = x;
	}
	if (x == FULLSCREEN_MENU_LABEL_X)
	{
		s_observingRow = s_observedLabel != NULL && strcmp(text, s_observedLabel) == 0;
		s_sliderBoxCount = 0;
	}
	else if (x == FULLSCREEN_MENU_VALUE_X && s_observingRow)
	{
		s_valueDrawn = true;
		s_valueFlags = flags;
		snprintf(s_valueText, sizeof(s_valueText), "%s", text);
	}
}
void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot)
{
	s_promptRect = *rect;
	s_promptBoxOrder = ++s_drawOrder;
	(void)inset; (void)ot;
}
void RECTMENU_DrawOuterRect_Edge(RECT *rect, const Color *color, u32 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)color; (void)transparency; (void)ot; (void)prims;
}
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect)
{
	s_characterFrameDraws++;
	s_frameOrder = ++s_drawOrder;
	s_frameDrawStyle = menu->drawStyle;
	(void)rect;
}

void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)top; (void)bottom; (void)ot; (void)prims;
}

void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims)
{
	(void)color; (void)ot; (void)prims;
	if (s_observingRow && s_sliderBoxCount++ == 0)
	{
		s_sliderMarker = *rect;
	}
}

void RECTMENU_DrawRwdTriangle(s16 *position, char *color, u32 *ot, struct PrimMem *prims)
{
	(void)color; (void)ot; (void)prims;
	if (s_observingRow)
	{
		s_sliderDrawn = true;
		memcpy(s_sliderTriangle, position, sizeof(s_sliderTriangle));
	}
}

static void SetInput(int tapped, int held)
{
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = held;
}

void RECTMENU_ClearInputAndTaps(void)
{
	RECTMENU_ClearInput();
	for (size_t i = 0; i < len(sdata->gGamepads->gamepad); i++)
	{
		sdata->gGamepads->gamepad[i].buttonsTapped = 0;
	}
}

static void ActivateProfileTransition(void)
{
	if (sdata->ptrDesiredMenu == &s_profileMenu ||
	    (sdata->ptrActiveMenu == &s_profileMenu && sdata->ptrDesiredMenu == &g_configMenu))
	{
		sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
		sdata->ptrDesiredMenu = NULL;
	}
}

static void UpdateMenu(void)
{
	sdata->frameCounter++;
	ActivateProfileTransition();
	struct RectMenu *menu = sdata->ptrActiveMenu;
	menu->funcPtr(menu);
}

// A button held from a released frame through the repeat delay, so its repeat is due once.
static void HoldThroughDelay(int button)
{
	SetInput(0, 0);
	UpdateMenu();
	for (int frame = 0; frame <= FULLSCREEN_MENU_HOLD_DELAY_FRAMES; frame++)
	{
		SetInput(0, button);
		UpdateMenu();
	}
}

static int NavigationRow(const char *name)
{
	const ConfigEntry *entries[CONFIG_MAX_SECTIONS];
	int count = Config_NavigationEntries(entries);
	for (int i = 0; i < count; i++)
	{
		if (strcmp(entries[i]->key, name) == 0) { return i; }
	}
	return -1;
}

static void SelectNavigation(const char *name)
{
	// A menu just opened has drawn nothing yet, so no row of it can be refused.
	s_selectedRowDisabled = false;
	ActivateProfileTransition();
	int row = NavigationRow(name);
	if (row < 0) { CtrTest_Bail("navigation entry not found"); }
	sdata->ptrActiveMenu->rowSelected = (s16)row;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
}

static void TestProfileMenu(void)
{
	CTR_TEST_SECTION("profile selection and startup errors");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_NO_PROFILE;
	s_profileConfigResult = CONFIG_LOAD_OK;
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileSelectCalls = 0;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "missing profile opens startup selection");
	CTR_TEST_CHECK(s_profileActiveRow == -1, "initial selection has no active profile marker");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_profileMenu, "startup uses the dedicated profile menu");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	s_recordProfileLabels = true;
	s_profileVanillaLabels = 0;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileVanillaLabels > 0, "profile choice reuses the localized Vanilla label");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ACTION && s_profileSelectCalls == 0,
	               "existing configuration prompts before applying a preset");
	s_profileCancelLabels = 0;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileCancelLabels > 0, "profile actions reuse the localized Cancel label");
	s_recordProfileLabels = false;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileSelectCalls == 1 && s_selectedProfile == CONFIG_PROFILE_VANILLA && !s_profileApplied,
	               "missing-values choice selects Vanilla without applying it");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller, "startup selection returns to the main menu");
	s_profileStartupSeen = false;
	s_profileConfigResult = CONFIG_LOAD_NOT_FOUND;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "fresh install opens startup selection");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && s_profileApplied,
	               "cancelling fresh selection applies Expanded fallback");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_INVALID_PROFILE;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller) && s_profilePage == PROFILE_MENU_ERROR,
	               "invalid profile first shows an error");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "invalid profile error offers a new selection");
	s_profileSelectResult = CONFIG_LOAD_NOT_FOUND;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ERROR && s_profileAfterError == PROFILE_MENU_CLOSED,
	               "unavailable fallback shows an error and allows continuing");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller, "fallback error returns to the main menu");
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_PRESET_ERROR;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller) && s_profilePage == PROFILE_MENU_ERROR,
	               "startup preset failure shows an error");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller && !MM_ProfileMenu_OpenStartup(&s_caller),
	               "startup preset error can be dismissed without repeating");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_NO_PROFILE;
	s_profileConfigResult = CONFIG_LOAD_OK;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "existing config opens profile choice");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	int beforeFallbackSave = s_configSaves;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && !s_profileApplied && s_configSaves == beforeFallbackSave,
	               "cancelling with existing config selects Expanded without overwriting settings");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_PAUSE);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	CTR_TEST_CHECK(NavigationRow("Profile") < 0, "profile selection is unavailable while paused");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SelectNavigation("Profile");
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "profile selection opens from main options");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_profileMenu, "manual selection opens the dedicated profile menu");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsTapped == 0 && sdata->AnyPlayerTap == 0,
	               "opening profile selection consumes the confirmation input");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CLOSED && sdata->ptrDesiredMenu == &g_configMenu,
	               "manual selection can be cancelled without leaving options");
	SelectNavigation("Profile");
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	s_profileChangeTextPriority = true;
	s_europeTextAvailable = true;
	s_profileEnableDeveloper = true;
	s_languageApplied = 0;
	s_voiceRefreshed = 0;
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && s_profileApplied,
	               "manual confirmation applies the selected preset");
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_ISO_EU && s_textCatalogReloaded == g_config.textLanguage,
	               "applying a preset refreshes the text priority");
	// A preset can change the visibility of the developer section.
	bool developerSectionFound = false;
	for (int i = 0; i < s_numSections; i++)
	{
		if (Config_IsSection(i, CONFIG_SECTION_DEVELOPER_HACKS)) { developerSectionFound = true; }
	}
	CTR_TEST_CHECK(developerSectionFound, "applying a preset rebuilds the config section map");
	s_profileEnableDeveloper = false;
	g_config.developerHacksEnabled = false;
	SelectNavigation("Profile");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_profileSelectResult = CONFIG_LOAD_INVALID;
	int saves = s_configSaves;
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ERROR && s_configSaves == saves,
	               "invalid preset shows an error without saving configuration");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "preset error returns to profile selection");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileChangeTextPriority = false;
	s_savedProfileResult = CONFIG_LOAD_OK;
	s_savedProfile = CONFIG_PROFILE_EXPANDED;
	MM_ProfileMenu_Open(&s_caller, NULL);
	CTR_TEST_CHECK(s_profileRow == 1 && s_profileActiveRow == 1, "manual selection starts on the saved profile");
	s_recordProfileMarker = true;
	s_profileMarkers = 0;
	SetInput(0, 0);
	MM_ProfileMenu_Update(&s_profileMenu);
	CTR_TEST_CHECK(s_profileMarkers == 1, "the saved profile has one dash marker");
	s_recordProfileMarker = false;
	s_savedProfileResult = CONFIG_LOAD_NOT_FOUND;
	ProfileMenu_Close();
	g_config = s_initialConfig;
	s_configSaves = 0;
}

static void TestNavigation(void)
{
	CTR_TEST_SECTION("section hierarchy");
	g_config.developerHacksEnabled = false;
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	const ConfigEntry *entries[CONFIG_MAX_SECTIONS];
	const char *roots[] = {"System", "Game", "Modifiers", CONFIG_SECTION_CUSTOM_TRACKS, "Profile"};
	int count = Config_NavigationEntries(entries);
	CTR_TEST_CHECK(count == (int)len(roots), "the main-menu root includes profile selection");
	for (int i = 0; i < count; i++)
	{
		CTR_TEST_CHECK(strcmp(entries[i]->key, roots[i]) == 0, "root sections follow the requested order");
	}
	CTR_TEST_CHECK(Config_EntryLabel(entries[0]) == LANG_GetString(LNG_EXPANDED_CONFIG_SYSTEM),
	               "the System navigation label resolves through the catalog");
	CTR_TEST_CHECK(Config_SectionLabel(CONFIG_SECTION_AUDIO) == LANG_GetString(LNG_EXPANDED_CONFIG_AUDIO),
	               "the Audio section title uses the same catalog entry as its navigation row");
	CTR_TEST_CHECK(strcmp(Config_SectionLabel("Unmigrated"), "Unmigrated") == 0,
	               "an unmigrated section retains its existing label");
	const char *groups[][5] = {
		{"System", "Audio", "Language", "Controls", "Graphics"},
		{"Game", "Adventure", "General", "Unlocks"},
		{"Modifiers", "Vehicle", "Weapons", NULL},
	};
	for (size_t group = 0; group < len(groups); group++)
	{
		SelectNavigation(groups[group][0]);
		count = Config_NavigationEntries(entries);
		int expected = group == 0 ? 4 : (groups[group][3] != NULL ? 3 : 2);
		CTR_TEST_CHECK(count == expected, "each group exposes its expected subsections");
		for (int i = 0; i < count; i++)
		{
			CTR_TEST_CHECK(strcmp(entries[i]->key, groups[group][i + 1]) == 0, "subsections follow the requested order");
		}
		SetInput(BTN_TRIANGLE, 0);
		UpdateMenu();
	}
	g_config.developerHacksEnabled = true;
	count = Config_NavigationEntries(entries);
	CTR_TEST_CHECK(count == 6 && strcmp(entries[5]->key, CONFIG_SECTION_DEVELOPER_HACKS) == 0,
	               "developer hacks appear at the end only when enabled");
	g_config = s_initialConfig;
}

static void TestTrackImportMenu(void)
{
	CTR_TEST_SECTION("track import entry");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	int customTracksSection = NavigationRow(CONFIG_SECTION_CUSTOM_TRACKS);
	CTR_TEST_CHECK(customTracksSection >= 0, "Custom Content is registered in the section table");
	sdata->ptrActiveMenu->rowSelected = (s16)customTracksSection;
	s_trackImportOpened = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && s_trackImportOpened == 0 && s_currentSection == -1,
	               "the Options entry opens the custom content manager");
	s_trackFixtureCount = 1;
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "Manage opens the content type submenu with Tracks selected");
	sdata->ptrActiveMenu->rowSelected = 1;
	s_lastMenuSound = -1;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_charactersRowColor == ORANGE, "Characters is an enabled Manage row");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CHARACTERS && s_customCharactersPage == CUSTOM_CHARACTERS_LIST && s_customCharactersEditable &&
	               s_lastMenuSound == 1,
	               "Characters opens character management with editing allowed from the main menu");
	MM_CustomCharacters_ResetNavigation();
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 1,
	               "closing character management returns to its Manage row");
	sdata->ptrActiveMenu->rowSelected = CUSTOM_CONTENT_MANAGE_ADVENTURES;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_adventuresOpened == 1 && s_customContentPage == CUSTOM_CONTENT_MANAGE, "Adventures opens the library, which comes back here");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 0,
	               "back from Manage restores the root Manage row");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "reopening Manage selects Tracks first");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "Tracks opens the installed track list");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening the list plays the confirm sound");
	memset(s_trackDetailRows, 0, sizeof(s_trackDetailRows));
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackDetailRows[0] > 0 && s_trackDetailRows[1] > s_trackDetailRows[0] && s_trackDetailRows[1] < SCREEN_HEIGHT,
	               "the mode summary appears on one row below the author");
	s_trackFixture.detectionKnown = 0;
	UpdateMenu();
	CTR_TEST_CHECK(s_unknownModesY == s_trackDetailRows[1], "unrecognized track modes are shown as Unknown on the same row");
	s_trackFixture.detectionKnown = 1;
	s_trackFixture.detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL | NATIVE_TRACK_DETECTED_VS | NATIVE_TRACK_DETECTED_ARCADE |
	                               NATIVE_TRACK_DETECTED_RELIC | NATIVE_TRACK_DETECTED_CTR | NATIVE_TRACK_DETECTED_CRYSTAL;
	s_allModesY = 0;
	UpdateMenu();
	CTR_TEST_CHECK(s_allModesY == s_trackDetailRows[1], "all detected modes fit on the same visible row");
	s_trackFixture.detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL;
	s_trackFixture.scaPath = "fixture.sca";
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DETAIL && s_trackFixtureEnabled, "confirm opens details without changing the track");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening track details uses the shared confirmation sound");
	CTR_TEST_CHECK(s_musicPreviewRequests == 1 && s_previewRetail == -1 && s_previewTrack == &s_trackFixture,
	               "opening track details previews the selected custom music");
	s_trackFixture.scaPath = NULL;
	s_trackNumberDraws = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_trackFixtureEnabled, "confirm disables the selected track");
	CTR_TEST_CHECK(s_trackNumberDraws == 0, "installed track details omit the track counter");
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackFixtureEnabled, "confirm re-enables the selected track");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_TITLE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customTracksEditing, "confirm opens the track name editor");
	CTR_TEST_CHECK(s_editCharacterLimit == CONTENT_METADATA_TEXT_CHARACTERS, "installed track names are limited to 30 characters");
	s_editValue = "Renamed";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	SetInput(0, 0);
	int previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(!s_customTracksEditing && strcmp(s_savedTitle, "Renamed") == 0 && strcmp(s_savedAuthor, "Test Author") == 0,
	               "accepting the name saves it without changing the author");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "the details menu is drawn when editing finishes");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_AUTHOR;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_editValue = "New Author";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(strcmp(s_savedTitle, "Test Track") == 0 && strcmp(s_savedAuthor, "New Author") == 0,
	               "accepting the author saves it without changing the name");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_MUSIC_TRACK;
	SetInput(BTN_RIGHT, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_savedMusic >= 0 && s_musicPreviewRequests == 2 && s_previewRetail == s_savedMusic && s_previewTrack == NULL,
	               "changing retail music saves and previews the choice");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "the details menu is drawn when music changes");
	sdata->ptrActiveMenu->rowSelected = TRACK_DETAIL_DELETE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DELETE && s_musicPreviewRestores == 0,
	               "opening delete confirmation keeps the music preview playing");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DETAIL && s_musicPreviewRestores == 0,
	               "cancelling deletion leaves the preview playing");
	s_trackRefreshCalls = 0;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "back returns to the track list");
	CTR_TEST_CHECK(s_musicPreviewRestores == 1, "leaving track details restores menu music");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_musicPreviewRequests == 3 && s_previewRetail == s_savedMusic && s_previewTrack == NULL,
	               "reopening track details previews the saved retail music");
	sdata->ptrActiveMenu->rowSelected = TRACK_DETAIL_DELETE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_trackDeleteSuccess = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE && s_musicPreviewRestores == 2,
	               "confirming deletion restores menu music");
	s_trackDeleteSuccess = 0;
	s_lastMenuSound = -1;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "back returns from the track list to the Tracks row in Manage");
	CTR_TEST_CHECK(s_lastMenuSound == 2, "leaving the list plays the back sound");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	sdata->ptrActiveMenu->rowSelected = 2;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 1 && s_customContentPage == CUSTOM_CONTENT_REFRESH_RESULT && s_trackFixtureCount == 2 &&
	               strcmp(s_customContentRefreshMessage, "TRACKS: 2  REJECTED: 1") == 0,
	               "refresh scans the track directory and displays its result");
	CTR_TEST_CHECK(s_characterRefreshCalls == 1 && s_characterIconRefreshes == 1,
	               "refresh rescans the characters and reloads their portraits");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 2,
	               "closing the refresh result returns to the refresh row");
	s_trackRefreshSuccess = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 2 && strcmp(s_customContentRefreshMessage, "Refresh failed") == 0,
	               "a failed refresh reports the failure");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_trackRefreshSuccess = 1;
	s_customContentEditingEnabled = false;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 2 && s_customContentPage == CUSTOM_CONTENT_ROOT,
	               "refresh is unavailable during a paused game");
	s_customContentEditingEnabled = true;
	sdata->ptrActiveMenu->rowSelected = 0;
	s_trackFixtureCount = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_emptyTracksY == FullScreenMenu_RowY(0, 1), "an empty library uses a normal content row");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	sdata->ptrActiveMenu->rowSelected = 1;
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT && s_trackImportOpened == 0,
	               "Import opens the local source selection");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening import keeps a menu frame visible");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening import plays the confirm sound");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT_FOLDER && s_trackImportOpened == 0,
	               "Folder asks whether to import tracks or characters");
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 1 && s_importSource == CONTENT_IMPORT_TRACK_FOLDER, "Tracks opens the track folder importer");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening the folder dialog keeps a menu frame visible");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 2 && s_importSource == CONTENT_IMPORT_CHARACTER_FOLDER, "Characters opens the character folder importer");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT && sdata->ptrActiveMenu->rowSelected == 0,
	               "back from the folder choice restores the Folder row");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 3 && s_importSource == CONTENT_IMPORT_PATCH, "Xdelta patch opens the patch importer");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening the patch dialog keeps a menu frame visible");
	sdata->ptrActiveMenu->rowSelected = 2;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 4 && s_importSource == CONTENT_IMPORT_ADVENTURE_FILE, "Adventure TOML opens the adventure importer");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 1,
	               "back restores the manager's Import row");
	s_lastMenuSound = -1;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CLOSED && s_lastMenuSound == 2, "leaving the manager plays the back sound");
	CTR_TEST_CHECK(sdata->ptrActiveMenu->rowSelected == customTracksSection, "leaving the manager restores the Options entry");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_PAUSE);
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CLOSED, "opening Options resets custom track navigation");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrActiveMenu->rowSelected = (s16)customTracksSection;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT, "custom tracks can be opened from pause options");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_importRowColor == GRAY, "Import remains visible and gray during a race");
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && s_trackImportOpened == 4 && s_lastMenuSound == MENU_SFX_LOCKED,
	               "neither confirm button opens import during a race, and both play the locked sound");
	sdata->ptrActiveMenu->rowSelected = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE, "Manage remains accessible from pause options");
	sdata->ptrActiveMenu->rowSelected = CUSTOM_CONTENT_MANAGE_ADVENTURES;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK_EQ(s_adventuresOpened, 1, "but Adventures is locked during a race");
	sdata->ptrActiveMenu->rowSelected = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "installed tracks remain accessible from pause options");
}

static void TestSession(enum ConfigMenuContext context, int mode)
{
	struct RectMenu caller = {.rowSelected = 5};
	s_tracker.gameMode1 = mode;
	s_capturing = true;
	s_pickerOpen = true;
	SetInput(BTN_CROSS, BTN_RIGHT);
	MM_ConfigMenu_Open(&caller, context);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrDesiredMenu = NULL;
	CTR_TEST_CHECK(!s_capturing && !s_pickerOpen, "opening clears stale capture and picker state");
	CTR_TEST_CHECK(sdata->ptrActiveMenu->rowSelected == 0, "opening selects the first section");
	UpdateMenu();
	CTR_TEST_CHECK(s_currentSection == -1, "opening confirm does not also enter a section");
	CTR_TEST_CHECK(s_sectionFont == FONT_BIG, "section entries use the large font");
	CTR_TEST_CHECK(s_tracker.gameMode1 == mode, "opening preserves the caller's game and pause flags");
	CTR_TEST_CHECK(s_centerX == (context == CONFIG_MENU_MAIN ? FULLSCREEN_MENU_MAIN_X : FULLSCREEN_MENU_TITLE_X),
	               "the section list follows the caller's menu position");
	const int expectedStyle = (context == CONFIG_MENU_MAIN) ? FULLSCREEN_MENU_DRAW_STYLE_SHADED
	                                                       : FULLSCREEN_MENU_DRAW_STYLE_FLAT;
	CTR_TEST_CHECK(s_frameDrawStyle == expectedStyle, "the box matches the calling menu's shading");

	SelectNavigation("Game");
	CTR_TEST_CHECK(s_configGroup != NULL && strcmp(s_configGroup->key, "Game") == 0, "Game opens its subsection list");
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_centerX == (context == CONFIG_MENU_MAIN ? FULLSCREEN_MENU_MAIN_X : FULLSCREEN_MENU_TITLE_X),
	               "the subsection list follows the caller's menu position");
	int generalSection = -1;
	for (int section = 0; section < s_numSections; section++)
	{
		if (strcmp(g_configEntries[s_sectionToEntry[section]].section, "General") == 0)
		{
			generalSection = section;
		}
	}
	CTR_TEST_CHECK(generalSection >= 0, "the General section is present");
	SelectNavigation("General");
	CTR_TEST_CHECK(s_currentSection == generalSection, "confirm enters the selected section");
	// Back and confirm together must not reopen the section or edit an option.
	SetInput(BTN_TRIANGLE | BTN_CROSS, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_currentSection == -1, "back consumes simultaneous confirm when leaving a section");
	CTR_TEST_CHECK(!g_config.skipIntro, "leaving a section does not edit its option");
	CTR_TEST_CHECK(s_configSaves == 0 && s_controlsSaves == 0, "leaving a section does not close the session");

	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_configGroup == NULL && sdata->ptrActiveMenu->rowSelected == 1, "back restores the parent section row");
	s_capturing = true;
	SetInput(BTN_START | BTN_CROSS, BTN_DOWN);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &caller, "closing returns to the actual caller");
	CTR_TEST_CHECK(caller.rowSelected == 5, "closing preserves the caller's selected row");
	CTR_TEST_CHECK(s_tracker.gameMode1 == mode, "closing preserves pause until the caller resumes");
	CTR_TEST_CHECK(s_configSaves == 1 && s_controlsSaves == 1, "closing saves config and controls once");
	CTR_TEST_CHECK(!s_capturing, "closing cancels capture");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsTapped == 0 &&
	               sdata->AnyPlayerTap == 0 && sdata->AnyPlayerHold == 0,
	               "closing consumes menu input before returning");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame == BTN_DOWN,
	               "closing preserves physical held state to avoid a synthetic tap next frame");
	s_configSaves = 0;
	s_controlsSaves = 0;
}

static int EntryValue(const ConfigEntry *entry)
{
	return entry->type == CFG_BOOL ? *(bool *)entry->valuePtr : *(int *)entry->valuePtr;
}

static void OpenEntry(int index, enum ConfigMenuContext context)
{
	MM_ConfigMenu_Open(&s_caller, context);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrDesiredMenu = NULL;
	const char *target = g_configEntries[index].section;
	for (size_t i = 0; i < len(s_configNavigation); i++)
	{
		if (strcmp(s_configNavigation[i].key, target) == 0 && s_configNavigation[i].section[0] != '\0')
		{
			SelectNavigation(s_configNavigation[i].section);
			break;
		}
	}
	for (int section = 0; section < s_numSections; section++)
	{
		const int first = s_sectionToEntry[section];
		if (index >= first && index < first + s_sectionCount[section])
		{
			SelectNavigation(target);
			sdata->ptrActiveMenu->rowSelected = (s16)(index - first);
			return;
		}
	}
	CtrTest_Bail("every configured option must remain reachable");
}

static void TestAvailability(void)
{
	const char *const allowedKeys[] = {
		"audio", "fx_volume", "music_volume", "voice_volume", "stereo", "text", "retail_priority", "export_active_language", "controls", "custom_tracks", "skip_intro", "remember_camera", "skip_podium_ceremonies", "loading_screen", "show_reserves_meter",
		"skip_hints", "boss_cutscenes", "increase_draw_distance", "live_pause_background", "dithering",
		"fullscreen", "vsync", "frame_rate", "aspect_ratio", "render_scale", "smooth_scaling",
		"fxaa", "texture_filtering", "anisotropic_filtering", "renderer",
		"allow_oxide_station_multiplayer", "allow_race_tracks_in_battle",
		"extended_multiplayer", "bot_selection_mode", "mask_mode",
		"expanded_options", "save_anywhere", "unlock_all_characters", "unlock_nitros_oxide", "unlock_cup_difficulties", "unlock_turbo_track", "unlock_all_battle_arenas",
		"disable_split_screen_lod",
	};
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *entry = &g_configEntries[i];
		CTR_TEST_CHECK(entry->lngKey >= LNG_EXPANDED_STRING_BASE && entry->lngKey < LNG_EXPANDED_STRING_END,
		               "every configuration entry has a catalog label");
		bool allowed = strcmp(entry->section, CONFIG_SECTION_DEVELOPER_HACKS) == 0;
		for (int k = 0; k < (int)len(allowedKeys); k++)
		{
			allowed |= strcmp(entry->key, allowedKeys[k]) == 0;
		}
		CTR_TEST_CHECK(entry->availableDuringPause == allowed, entry->key);
	}
}

static void TestEditing(enum ConfigMenuContext context)
{
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *entry = &g_configEntries[i];
		if (entry->type == CFG_ACTION || entry->valuePtr == &g_config.developerHacksEnabled || strcmp(entry->section, CONFIG_SECTION_LANGUAGE) == 0 ||
		    strcmp(entry->section, CONFIG_SECTION_AUDIO) == 0)
		{
			continue;
		}
		g_config = s_initialConfig;
		g_config.developerHacksEnabled = true;
		// Non-default values prove disabled rows display the current value, not a placeholder.
		char expectedBuffer[64];
		const char *expectedText;
		if (entry->type == CFG_BOOL)
		{
			*(bool *)entry->valuePtr = true;
			expectedText = LANG_GetString(LNG_EXPANDED_ON);
		}
		else if (entry->type == CFG_ENUM)
		{
			*(int *)entry->valuePtr = entry->enumValues[1].value;
			const ConfigEnumValue *choice = &entry->enumValues[1];
			expectedText = choice->lngKey >= LNG_EXPANDED_STRING_BASE ? LANG_GetString(choice->lngKey) : choice->name;
		}
		else
		{
			*(int *)entry->valuePtr = entry->min + entry->step;
			snprintf(expectedBuffer, sizeof(expectedBuffer), strcmp(entry->key, "race_kart_count") == 0 ? "%d" : "%d%%", EntryValue(entry));
			expectedText = expectedBuffer;
		}
		const int before = EntryValue(entry);
		const bool editable = context == CONFIG_MENU_MAIN || entry->availableDuringPause;
		OpenEntry(i, context);
		s_observedLabel = LANG_GetString(entry->lngKey);
		s_valueDrawn = false;
		SetInput(0, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_valueDrawn && strcmp(s_valueText, expectedText) == 0, entry->key);
		CTR_TEST_CHECK(s_valueFlags == (JUSTIFY_RIGHT | (editable ? WHITE : GRAY)),
		               "the value's color matches its editability");
		const int buttons[] = {BTN_CROSS, BTN_CIRCLE};
		for (int b = 0; b < (int)len(buttons); b++)
		{
			const int previous = EntryValue(entry);
			SetInput(buttons[b], 0);
			UpdateMenu();
			const bool shouldChange = editable && entry->type != CFG_INT;
			CTR_TEST_CHECK((EntryValue(entry) != previous) == shouldChange,
			               "confirm edits only enabled bool and enum values");
		}
		if (entry->type == CFG_INT)
		{
			SetInput(0, 0);
			UpdateMenu();
			SetInput(BTN_RIGHT, BTN_RIGHT);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == before + (editable ? entry->step : 0), "a tapped arrow steps a slider at once");
			SetInput(BTN_LEFT, BTN_LEFT);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == before, "a tapped left arrow steps it back");
		}
		if (editable && (entry->type == CFG_BOOL || (entry->type == CFG_ENUM && !Config_IsLanguageEntry(entry) && entry->numEnumValues > 1)))
		{
			const int current = EntryValue(entry);
			SetInput(BTN_RIGHT, 0);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) != current, "a tapped right arrow picks the next choice");
			SetInput(BTN_LEFT, 0);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == current, "a tapped left arrow picks the previous choice");
		}
		// Held through the delay, the arrow repeats once for every numeric row.
		HoldThroughDelay(BTN_RIGHT);
		if (entry->type == CFG_INT)
		{
			CTR_TEST_CHECK(EntryValue(entry) == before + (editable ? entry->step : 0),
			               "right edits only enabled sliders");
			HoldThroughDelay(BTN_LEFT);
			CTR_TEST_CHECK(EntryValue(entry) == before, "left edits only enabled sliders");
		}
		else if (!editable)
		{
			CTR_TEST_CHECK(EntryValue(entry) == before, "disabled values ignore all editing input");
		}
	}
	s_observedLabel = NULL;
}

static void TestLanguagePicker(void)
{
	CTR_TEST_SECTION("independent language menus");
	CTR_TEST_CHECK(strcmp(Config_LanguageLabel(NATIVE_LANGUAGE_FRENCH, "fallback"), "FRANCAIS") == 0,
	               "language metadata takes precedence over the disc name");
	CTR_TEST_CHECK(strcmp(Config_LanguageLabel(NATIVE_LANGUAGE_SPANISH, "fallback"), "fallback") == 0,
	               "missing metadata and disc names fall back to the configured label");
	for (int row = 0; row < 2; row++)
	{
		int index = -1;
		for (int i = 0; i < g_numConfigEntries; i++)
		{
			if (g_configEntries[i].valuePtr == (row == 0 ? (void *)&g_config.voiceLanguage : (void *)&g_config.textLanguage))
			{
				index = i;
				break;
			}
		}
		if (index < 0) { CtrTest_Bail("language row missing"); }
		g_config = s_initialConfig;
		s_languageApplied = 0;
		s_textCatalogReloaded = 0;
		s_voiceRefreshed = 0;
		OpenEntry(index, CONFIG_MENU_MAIN);
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languagePopupDraw != 0 && s_languageUnderlyingDraw == 0,
		               "opening draws the language menu in the same frame");
		CTR_TEST_CHECK(s_languageMenuOpen && s_languageChoiceCount == 2, "menu includes only English and available resources");
		CTR_TEST_CHECK(strcmp(Config_LanguageChoiceLabel(&g_configEntries[index], 1), row == 0 ? "DISC GERMAN" : "DISC ITALIAN") == 0,
		               "menu displays the name supplied by the language resource");
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(0, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languagePopupDraw != 0 && s_languageUnderlyingDraw == 0,
		               "language menu is drawn without the underlying settings");
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(BTN_TRIANGLE, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languageUnderlyingDraw != 0,
		               "cancelling draws the settings in the same frame");
		CTR_TEST_CHECK(!s_languageMenuOpen && s_languageApplied == 0 && s_voiceRefreshed == 0,
		               "back closes the language menu without applying");
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		SetInput(BTN_DOWN, 0);
		UpdateMenu();
		SetInput(BTN_CROSS, 0);
		s_lastMenuSound = -1;
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languageUnderlyingDraw != 0,
		               "confirming draws the settings in the same frame");
		CTR_TEST_CHECK(!s_languageMenuOpen, "confirm closes the language menu");
		CTR_TEST_CHECK(s_lastMenuSound == 1, "confirming a language plays the confirmation sound");
		if (row == 0)
		{
			CTR_TEST_CHECK(g_config.voiceLanguage == 4 && g_config.textLanguage == 1 && s_voiceRefreshed == 1,
			               "voice selection applies independently of text");
			CTR_TEST_CHECK(s_textCatalogReloaded == 0, "voice changes do not reload text catalogs");
		}
		else
		{
			CTR_TEST_CHECK(g_config.textLanguage == 5 && g_config.voiceLanguage == 1 && s_languageApplied == 5,
			               "text selection applies independently of voices");
			CTR_TEST_CHECK(s_textCatalogReloaded == 5, "text confirmation reloads the selected catalog");
		}
	}
	s_customLanguageAvailable = true;
	const ConfigEntry *textEntry = NULL;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.textLanguage) { textEntry = &g_configEntries[i]; break; }
	}
	if (textEntry == NULL) { CtrTest_Bail("text language row missing"); }
	g_config = s_initialConfig;
	Config_OpenLanguageMenu(textEntry);
	CTR_TEST_CHECK(s_languageChoiceCount == 3 && strcmp(Config_LanguageChoiceLabel(textEntry, 2), "PORTUGUES") == 0,
	               "the text menu offers a discovered custom language by its native name");
	CTR_TEST_CHECK(Config_ApplyLanguageChoice(textEntry, 2) && g_config.textLanguage == NATIVE_TEXT_CUSTOM_FIRST &&
	               s_languageApplied == NATIVE_TEXT_CUSTOM_FIRST && s_textCatalogReloaded == NATIVE_TEXT_CUSTOM_FIRST,
	               "selecting a custom text language applies and reloads it");
	s_customLanguageAvailable = false;
	g_config = s_initialConfig;
}

static void TestRetailDiscPreference(void)
{
	CTR_TEST_SECTION("retail disc preference availability");
	int index = -1;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.retailTextPriority) { index = i; break; }
	}
	if (index < 0) { CtrTest_Bail("retail disc preference must exist"); }
	g_config = s_initialConfig;
	s_europeTextAvailable = 0;
	OpenEntry(index, CONFIG_MENU_MAIN);
	g_config.retailTextPriority = RETAIL_TEXT_PRIORITY_ISO_EU;
	s_textCatalogReloaded = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_EXPANDED && !Config_CanEdit(&g_configEntries[index]),
	               "without European text the preference is forced off and cannot be edited");
	CTR_TEST_CHECK(s_textCatalogReloaded == g_config.textLanguage, "forcing off refreshes the active text");
	s_europeTextAvailable = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_ISO_EU && Config_CanEdit(&g_configEntries[index]),
	               "the preference becomes editable when European text is available");
	g_config = s_initialConfig;
}

static void TestExportActiveLanguage(void)
{
	CTR_TEST_SECTION("export active language action");
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (strcmp(g_configEntries[i].key, "export_active_language") != 0) { continue; }
		OpenEntry(i, CONFIG_MENU_MAIN);
		s_textExportCalls = 0;
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_textExportCalls == 1 && s_textExportStatus == LNG_EXPANDED_EXPORT_DONE,
		               "confirm exports the active language and displays the result");
		return;
	}
	CtrTest_Bail("export action must be present");
}

static void TestDeveloperGate(void)
{
	g_config = s_initialConfig;
	g_config.developerHacksEnabled = true;
	g_config.oneLapRaces = true;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.developerHacksEnabled)
		{
			OpenEntry(i, CONFIG_MENU_PAUSE);
			SetInput(BTN_CROSS, 0);
			UpdateMenu();
			CTR_TEST_CHECK(!g_config.developerHacksEnabled && !g_config.oneLapRaces,
			               "the developer gate can reset its options while paused");
			CTR_TEST_CHECK(s_currentSection == -1 && g_configMenu.rowSelected < s_numSections,
			               "hiding Developer Hacks returns to a valid section selection");
			SetInput(0, 0);
			UpdateMenu();
			for (int section = 0; section < s_numSections; section++)
			{
				CTR_TEST_CHECK(strcmp(g_configEntries[s_sectionToEntry[section]].section,
				                      CONFIG_SECTION_DEVELOPER_HACKS) != 0,
				               "the disabled developer section is hidden");
			}
			return;
		}
	}
	CtrTest_Bail("the developer gate must exist");
}

static void TestAudio(enum ConfigMenuContext context, int gameMode)
{
	s_tracker.gameMode1 = gameMode;
	s_volumes[HOWL_VOLUME_TYPE_FX] = 128;
	s_volumes[HOWL_VOLUME_TYPE_MUSIC] = 64;
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 192;
	s_stereo = true;
	int audioEntry = -1;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (strcmp(g_configEntries[i].key, "audio") == 0)
		{
			audioEntry = i;
		}
	}
	CTR_TEST_CHECK(audioEntry >= 0, "Audio is available in Options");
	OpenEntry(audioEntry, context);
	const char *const labels[] = {"FX", "MUSIC", "VOICE"};
	for (int row = 0; row < GAME_OPTIONS_VOLUME_COUNT; row++)
	{
		s_observedLabel = labels[row];
		s_sliderDrawn = false;
		SetInput(row == 0 ? 0 : BTN_DOWN, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_sliderDrawn, "each colon-free audio label is paired with an original-style slider");
		CTR_TEST_CHECK(s_sliderTriangle[0] == AUDIO_CONFIG_SLIDER_X &&
		               s_sliderTriangle[2] == FULLSCREEN_MENU_VALUE_X,
		               "the original slider shape fits inside Audio's value column");
		const int markerTravel = FULLSCREEN_MENU_VALUE_X - AUDIO_CONFIG_SLIDER_X - 5;
		CTR_TEST_CHECK(s_sliderMarker.x == AUDIO_CONFIG_SLIDER_X + s_volumes[row] * markerTravel / 256 + 1,
		               "the original slider marker displays the live channel volume");
		if (row == HOWL_VOLUME_TYPE_MUSIC && context == CONFIG_MENU_MAIN)
		{
			CTR_TEST_CHECK(!s_previewPlaying, "the main menu's own music supplies feedback without an extra preview");
		}
		else
		{
			CTR_TEST_CHECK(s_previewPlaying && s_previewRow == row, "other volume rows select their original preview");
		}
		int before[GAME_OPTIONS_VOLUME_COUNT];
		memcpy(before, s_volumes, sizeof(before));
		SetInput(0, BTN_RIGHT);
		UpdateMenu();
		for (int channel = 0; channel < GAME_OPTIONS_VOLUME_COUNT; channel++)
		{
			CTR_TEST_CHECK(s_volumes[channel] == before[channel] + (channel == row ? 4 : 0),
			               "a held direction edits only the selected audio channel");
		}
		SetInput(BTN_CROSS | BTN_CIRCLE, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_volumes[row] == before[row] + 4, "confirm does not edit volume sliders");
	}
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 254;
	SetInput(0, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_VOICE] == 255, "volume clamps at full scale");
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 1;
	SetInput(0, BTN_LEFT | BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_VOICE] == 0, "Left takes priority and volume clamps at silence");

	s_observedLabel = "MODE";
	s_valueDrawn = false;
	SetInput(BTN_DOWN, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_previewPlaying, "the mode row stops volume preview");
	CTR_TEST_CHECK(s_valueDrawn && strcmp(s_valueText, s_strings[LNG_STEREO]) == 0,
	               "the colon-free mode row displays the live stereo mode");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_stereo && strcmp(s_valueText, s_strings[LNG_MONO]) == 0, "Cross selects and displays mono");
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_stereo, "Circle selects stereo again");

	SetInput(BTN_UP, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_previewPlaying, "returning to a volume row restarts its preview");
	SetInput(BTN_TRIANGLE | BTN_CROSS, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(!s_previewPlaying && s_currentSection == -1, "leaving Audio stops preview and returns to sections");
	CTR_TEST_CHECK(s_tracker.gameMode1 == gameMode, "Audio preserves the session's game and pause flags");
	CTR_TEST_CHECK(g_config.audioFxVolume == s_volumes[HOWL_VOLUME_TYPE_FX] &&
	               g_config.audioMusicVolume == s_volumes[HOWL_VOLUME_TYPE_MUSIC] &&
	               g_config.audioVoiceVolume == s_volumes[HOWL_VOLUME_TYPE_VOICE] && g_config.audioStereo == s_stereo,
	               "leaving Audio records the options in config.ini");
	g_config.audioSaved = false;
	GAME_SAVE.options.volumes[HOWL_VOLUME_TYPE_FX] = 77;
	sdata->boolHasLoadedOptions = false;
	RaceConfig_LoadGameOptions();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_FX] == 77, "without audio in config.ini the memory card's options apply");
	CTR_TEST_CHECK(g_config.audioSaved && g_config.audioFxVolume == 77, "the card's options are adopted so config.ini never receives the defaults");
	g_config.audioSaved = true;
	g_config.audioFxVolume = 33;
	g_config.audioMusicVolume = 44;
	g_config.audioVoiceVolume = 55;
	g_config.audioStereo = false;
	sdata->boolHasLoadedOptions = false;
	RaceConfig_LoadGameOptions();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_FX] == 33 && s_volumes[HOWL_VOLUME_TYPE_VOICE] == 55 && !s_stereo,
	               "audio saved in config.ini takes precedence over the memory card");

	OpenEntry(audioEntry, context);
	SetInput(0, 0);
	UpdateMenu();
	MM_ConfigMenu_Open(&s_caller, context);
	CTR_TEST_CHECK(!s_previewPlaying, "reopening Options from Audio also stops its preview");
	CTR_TEST_CHECK(strcmp(s_strings[LNG_FX], "FX:") == 0 && strcmp(s_strings[LNG_MODE], "MODE:") == 0,
	               "Audio leaves the shared localized strings intact");
	s_observedLabel = NULL;
}

static void SetupPauseRows(struct RectMenu *menu, struct MenuRow *rows, int count)
{
	for (int row = 0; row < count - 1; row++)
	{
		rows[row] = (struct MenuRow){LNG_RESUME, 0, 0, 0, 0};
	}
	rows[2].stringIndex = LNG_OPTIONS;
	rows[count - 1].stringIndex = RECTMENU_STRING_NONE;
	menu->rows = rows;
}

static void TestPauseEntryPoints(void)
{
	SetupPauseRows(&data.menuAdvHub, data.rowsAdvHub, len(data.rowsAdvHub));
	SetupPauseRows(&data.menuAdvRace, data.rowsAdvRace, len(data.rowsAdvRace));
	SetupPauseRows(&data.menuAdvCup, data.rowsAdvCup, len(data.rowsAdvCup));
	SetupPauseRows(&data.menuBattle, data.rowsBattle, len(data.rowsBattle));
	SetupPauseRows(&data.menuArcadeCup, data.rowsArcadeCup, len(data.rowsArcadeCup));
	SetupPauseRows(&data.menuArcadeRace, data.rowsArcadeRace, len(data.rowsArcadeRace));
	const int modes[] = {ARCADE_MODE, TIME_TRIAL, BATTLE_MODE, ADVENTURE_MODE,
	                     ADVENTURE_MODE | ADVENTURE_ARENA, ADVENTURE_MODE | ADVENTURE_CUP,
	                     ARCADE_MODE};
	for (int index = 0; index < (int)len(modes); index++)
	{
		for (int players = 1; players <= PLATFORM_INPUT_PAD_COUNT; players++)
		{
			for (int chaos = 0; chaos <= 1; chaos++)
			{
				s_tracker.gameMode1 = modes[index] | PAUSE_1;
				s_tracker.gameMode2 = index == (int)len(modes) - 1 ? CUP_ANY_KIND : 0;
				s_tracker.numPlyrCurrGame = players;
				s_tracker.cooldownfromPauseUntilUnpause = 0;
				sdata->chaosSettings.armed = chaos;
				s_hubLoaded = true;
				s_hubDestroys = 0;
				s_hubUpdates = 0;
				s_unpauses = 0;
				s_backgroundDeactivations = 0;
				struct RectMenu *caller = MainFreeze_GetMenuPtr();
				caller->rowSelected = 2;
				caller->funcState = RECTMENU_FUNC_STATE_INPUT;
				sdata->ptrActiveMenu = caller;
				const int mode = s_tracker.gameMode1;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK(sdata->ptrDesiredMenu == &g_configMenu && s_configSession.context == CONFIG_MENU_PAUSE,
				               "every pause menu opens shared Options in pause context");
				CTR_TEST_CHECK(s_hubDestroys == ((mode & ADVENTURE_ARENA) != 0),
				               "opening Options cleans up Adventure hub presentation only in the hub");
				sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
				CTR_TEST_CHECK(MM_ConfigMenu_IsActive(), "the global Start handler can recognize shared Options");
				sdata->AnyPlayerTap = BTN_START;
				SetInput(BTN_START, BTN_START);
				UpdateMenu();
				CTR_TEST_CHECK(sdata->ptrDesiredMenu == caller && caller->rowSelected == 2,
				               "Start returns to the exact pause menu and Options row");
				CTR_TEST_CHECK(s_tracker.gameMode1 == mode && s_unpauses == 0 && s_backgroundDeactivations == 0,
				               "Options exit keeps the game, audio and captured background paused");
				CTR_TEST_CHECK(sdata->AnyPlayerTap == 0, "Start is consumed before returning to pause");
				sdata->ptrActiveMenu = caller;
				CTR_TEST_CHECK(!MM_ConfigMenu_IsActive(), "Start can resume again after returning to the pause menu");
				caller->funcState = RECTMENU_FUNC_STATE_UPDATE;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK(s_hubUpdates == ((mode & ADVENTURE_ARENA) != 0),
				               "returning to Adventure hub pause restores its presentation update");
				caller->funcState = RECTMENU_FUNC_STATE_INPUT;
				caller->rowSelected = 0;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK((s_tracker.gameMode1 & PAUSE_ALL) == 0 && s_unpauses == 1 && s_backgroundDeactivations == 1,
				               "Resume still unpauses the game and audio and releases the captured background");
			}
		}
	}

	s_tracker.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA | PAUSE_1;
	s_hubLoaded = false;
	s_hubDestroys = 0;
	data.menuAdvHub.rowSelected = 2;
	MainFreeze_MenuPtrDefault(&data.menuAdvHub);
	CTR_TEST_CHECK(s_hubDestroys == 0, "Options does not call unloaded Adventure hub code");
	s_hubLoaded = true;
	sdata->chaosSettings.armed = true;
	struct RectMenu *caller = MainFreeze_GetMenuPtr();
	caller->rowSelected = len(data.rowsAdvHub) - 1;
	MainFreeze_MenuPtrDefault(caller);
	CTR_TEST_CHECK(s_chaosCaller == caller, "Chaos Rules keeps its independent pause-menu entry point");
}

static void UpdateCharacterMenu(struct RectMenu *menu, u32 buttons)
{
	SetInput(buttons, 0);
	MM_CustomCharacters_Update(menu, &sdata->gGamepads->gamepad[0], &s_tracker, s_buffer.otMem.uiOT);
}

void RECTMENU_DrawOuterRect_HighLevel(RECT *rect, const Color *color, s16 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}

static void TestCharacterManagementMenu(void)
{
	CTR_TEST_SECTION("character management navigation and portraits");
	struct RectMenu menu = {0};
	memset(&s_characterFixture, 0, sizeof(s_characterFixture));
	strcpy(s_characterFixture.identity, "fixture.character");
	strcpy(s_characterFixture.name, "Character");
	strcpy(s_characterFixture.author, "Author");
	strcpy(s_characterFixture.base, "polar");
	strcpy(s_characterFixture.shortName, "Short");
	struct NativeCharacterMetadata edited = s_characterFixture;
	CharacterEdit_SetText(&edited, CHARACTER_MENU_SHORT_NAME, "New short");
	CTR_TEST_CHECK(strcmp(CharacterEdit_Value(&edited, CHARACTER_MENU_SHORT_NAME), "New short") == 0 &&
	               strcmp(edited.name, "Character") == 0 && strcmp(edited.author, "Author") == 0,
	               "the shared character editor changes only the selected text field");
	data.MetaDataCharacters[POLAR].name_Debug = "polar";
	s_characterFixture.active = true;
	s_characterInstalled = true;
	s_characterIconDraws = 0;
	MM_CustomCharacters_Open(&menu, true);
	UpdateCharacterMenu(&menu, 0);
	CTR_TEST_CHECK(s_characterIconDraws == 1 && CUSTOM_CHARACTERS_LIST_ITEM_HEIGHT == NATIVE_CHARACTER_ICON_HEIGHT + 5,
	               "each installed character has a full-sized portrait in a taller list item");
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "details open with Active selected after removing the ID row");
	CTR_TEST_CHECK(s_characterIconOT == &s_buffer.otMem.uiOT[0], "detail portrait is above the frame fill");
	int frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_LIST && s_characterFrameDraws > frames,
	               "returning to the list draws the destination in the transition frame");
	frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && s_characterFrameDraws > frames,
	               "opening details draws the destination in the transition frame");
	UpdateCharacterMenu(&menu, BTN_RIGHT);
	CTR_TEST_CHECK(!s_characterFixture.active && menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "Active is navigable and toggles directly instead of being skipped");
	UpdateCharacterMenu(&menu, BTN_UP);
	CTR_TEST_CHECK(menu.rowSelected == CUSTOM_CHARACTERS_ROW_BACK, "up from the first row wraps to Back");
	UpdateCharacterMenu(&menu, BTN_DOWN);
	CTR_TEST_CHECK(menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET), "down from Back returns to Active");
	menu.rowSelected = (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_MODELS, "the model rows are available from the main menu");
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "closing the preview restores the Models row");
	char *oldNames[GAME_CHARACTER_COUNT];
	char *oldString = s_strings[0];
	s_strings[0] = "POLAR";
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++)
	{
		oldNames[i] = data.MetaDataCharacters[i].name_Debug;
		data.MetaDataCharacters[i].name_Debug = "polar";
	}
	menu.rowSelected = CUSTOM_CHARACTERS_ROW_SKIN;
	frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_SKIN && s_characterFrameDraws > frames,
	               "the skin choices open as a full-screen menu in the same frame");
	UpdateCharacterMenu(&menu, BTN_DOWN);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == CUSTOM_CHARACTERS_ROW_SKIN &&
	               strcmp(s_characterFixture.skinOf, "polar") == 0,
	               "confirming a skin parent saves it and returns to the skin row");
	UpdateCharacterMenu(&menu, BTN_CROSS);
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && strcmp(s_characterFixture.skinOf, "polar") == 0,
	               "back closes the skin menu without changing the saved parent");
	bool sameParent = true;
	for (int active = 0; active <= 1; active++)
	{
		s_characterFixture.active = active;
		sameParent &= CharacterEdit_Value(&s_characterFixture, CHARACTER_MENU_SKIN) == LANG_GetString(data.MetaDataCharacters[POLAR].name_LNG_long);
	}
	CTR_TEST_CHECK(sameParent, "the parent is named whether the skin is active or not");
	strcpy(s_characterFixture.skinOf, "missing-parent");
	CTR_TEST_CHECK(strcmp(CharacterEdit_Value(&s_characterFixture, CHARACTER_MENU_SKIN),
	                      LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_UNAVAILABLE)) == 0 &&
	               strcmp(s_characterFixture.skinOf, "missing-parent") == 0,
	               "an unavailable parent is shown without discarding its saved identity");
	memset(&s_characterChild, 0, sizeof(s_characterChild));
	strcpy(s_characterChild.identity, "fixture.child");
	strcpy(s_characterChild.skinOf, s_characterFixture.identity);
	s_characterChildInstalled = true;
	s_characterFixture.skinOf[0] = '\0';
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && s_characterFixture.skinOf[0] == '\0' &&
	               s_customCharactersMessage == LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_HAS_CHILDREN),
	               "a parent with an installed inactive skin cannot become a skin and explains why");
	s_characterChildInstalled = false;
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++) { data.MetaDataCharacters[i].name_Debug = oldNames[i]; }
	s_strings[0] = oldString;
	MM_CustomCharacters_Open(&menu, false);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	menu.rowSelected = (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && !CustomCharacters_RowEnabled((CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET)) &&
	               CustomCharacters_RowEnabled((CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET)), "pause permits activation but never opens the model preview");
	MM_CustomCharacters_ResetNavigation();
	s_characterInstalled = false;
}

static int TestModelSave(const struct NativeCharacterMetadata *entry, int detail, const char *relative, void *context)
{
	(void)context;
	struct NativeCharacterMetadata *edited = (struct NativeCharacterMetadata *)entry;
	if (relative == NULL) { edited->models[detail][0] = '\0'; }
	else
	{
		size_t prefix = strlen(edited->directory), length = strlen(relative);
		if (prefix + length + 2 > NATIVE_CHARACTER_PATH_BYTES) { return 0; }
		memcpy(edited->models[detail], edited->directory, prefix);
		edited->models[detail][prefix] = '/';
		memcpy(edited->models[detail] + prefix + 1, relative, length + 1);
	}
	return 1;
}

static int TestAnimationSave(const struct NativeCharacterMetadata *entry, int animation, int source, void *context)
{
	(void)context;
	((struct NativeCharacterMetadata *)entry)->animations[animation] = (unsigned char)source;
	return 1;
}

static void TestSharedCharacterModelMenu(void)
{
	CTR_TEST_SECTION("shared installed and import character model editor");
	struct CharacterModelMenu menu = {0};
	struct NativeCharacterMetadata *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { CtrTest_Bail("cannot allocate model menu snapshot"); }
	snprintf(entry->base, sizeof(entry->base), "polar");
	snprintf(entry->directory, sizeof(entry->directory), "prepared/character");
	s_modelChoices = 2;
	const struct CharacterModelMenuSave save = {TestModelSave, TestAnimationSave, NULL};
	CTR_TEST_CHECK(MM_CharacterModels_Open(&menu, entry, CHARACTER_MODEL_MENU_MODELS),
	               "the shared model menu scans the staged package independently of the installed library");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(strstr(entry->models[NATIVE_CHARACTER_MODEL_HI], "models/hi.ctr") != NULL, "right from fallback selects the first available model");
	MM_CharacterModels_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(strcmp(entry->models[NATIVE_CHARACTER_MODEL_HI], entry->models[NATIVE_CHARACTER_MODEL_MED]) == 0, "the same available model can be selected independently for MED");
	MM_CharacterModels_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->models[NATIVE_CHARACTER_MODEL_HI][0] != '\0' && entry->models[NATIVE_CHARACTER_MODEL_MED][0] == '\0', "changing MED to fallback preserves HI");
	int prepares = s_modelPrepares;
	MM_CharacterModels_Draw(&menu, entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_modelPrepares == prepares, "drawing uses the preview prepared during input and performs no model discovery or loading");
	CTR_TEST_CHECK(!MM_CharacterModels_Update(&menu, entry, BTN_TRIANGLE, &save) && menu.models == NULL,
	               "back releases shared model and viewport resources");
	CTR_TEST_CHECK(MM_CharacterModels_Open(&menu, entry, CHARACTER_MODEL_MENU_ANIMATIONS), "the animation page opens over the same package");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_FALLBACK,
	               "a model without its own frames steps from off to fallback, skipping custom");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_OFF,
	               "custom is not offered without the model's own frames");
	MM_CharacterModels_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterModels_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_REVERSE] == NATIVE_CHARACTER_SOURCE_FALLBACK &&
	               entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_OFF &&
	               menu.previewAnimation == NATIVE_CHARACTER_ANIMATION_REVERSE,
	               "each animation keeps its own source and the preview plays the selected one");
	MM_CharacterModels_Close(&menu);
	s_modelChoices = 0;
	free(entry);
}

static int TestVoicesSave(const struct NativeCharacterMetadata *entry, int source, bool muteMissing, void *context)
{
	(void)context;
	((struct NativeCharacterMetadata *)entry)->voices = (unsigned char)source;
	((struct NativeCharacterMetadata *)entry)->muteMissingVoices = muteMissing;
	return 1;
}

static void TestSharedCharacterVoiceMenu(void)
{
	CTR_TEST_SECTION("shared installed and import character voice page");
	struct CharacterVoiceMenu menu;
	struct NativeCharacterMetadata *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { CtrTest_Bail("cannot allocate voice menu snapshot"); }
	snprintf(entry->base, sizeof(entry->base), "polar");
	const struct CharacterVoiceMenuSave save = {TestVoicesSave, NULL};
	MM_CharacterVoices_Open(&menu);
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_OFF, "a package without voices plays custom as fallback and steps on to off");
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_FALLBACK, "custom is not offered without the package's own voices");
	snprintf(entry->xaVoices[0], sizeof(entry->xaVoices[0]), "prepared/voices/boost_1.xa");
	MM_CharacterVoices_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_CUSTOM, "custom returns once the package has a voice");
	MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(menu.row == CHARACTER_VOICE_MENU_MISSING && entry->muteMissingVoices && entry->voices == NATIVE_CHARACTER_SOURCE_CUSTOM,
	               "an incomplete custom set chooses silence for its missing voices");
	entry->voices = NATIVE_CHARACTER_SOURCE_FALLBACK;
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->muteMissingVoices, "the missing choice is locked unless custom voices are incomplete");
	MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterVoices_Update(&menu, entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(s_lastMenuSound == CustomCharacter_ShortVoiceSound(POLAR, 0) && sdata->customCharacterVoicePreview == NULL,
	               "confirming a voice plays the base's sound with the entry speaking only for that call");
	for (int i = 0; i < CHARACTER_VOICE_MENU_ROWS; i++) { MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save); }
	MM_CharacterVoices_Draw(&menu, entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(menu.row == CHARACTER_VOICE_MENU_FIRST_VOICE && menu.scroll == 0, "the voice list scrolls and wraps through every voice");
	CTR_TEST_CHECK(!MM_CharacterVoices_Update(&menu, entry, BTN_TRIANGLE, &save), "back leaves the voice page");
	free(entry);
}

int main(void)
{
	// Other unity-build menus use these shared helpers; this suite tests Config only.
	(void)FullScreenMenu_RowAdjust;
	(void)FullScreenMenu_DrawRowValue;
	sdata->gGT = &s_tracker;
	s_initialConfig = g_config;
	sdata->gGamepads = &sdata->gamepadSystem;
	sdata->lngStrings = s_strings;
	s_strings[LNG_OPTIONS] = "OPTIONS";
	s_strings[LNG_FX] = "FX:";
	s_strings[LNG_MUSIC] = "MUSIC:";
	s_strings[LNG_VOICE] = "VOICE:";
	s_strings[LNG_MODE] = "MODE:";
	s_strings[LNG_MONO] = "MONO";
	s_strings[LNG_STEREO] = "STEREO";
	s_tracker.backBuffer = &s_buffer;
	CTR_TEST_SECTION("import text editing");
	struct TrackImportReviewView review = {.title = "Circuit", .author = "Author", .row = TRACK_REVIEW_TITLE};
	s_promptDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_promptDraws == 0, "the editing hint is hidden while not typing");
	review.editing = 1;
	review.editingValue = "Circuit";
	data.font_charPixHeight[FONT_SMALL] = 8;
	sdata->frameCounter = 0;
	s_cursorDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_promptDraws == 1 && s_cursorDraws == 1, "editing shows the hint and cursor");
	CTR_TEST_CHECK(s_promptY == SCREEN_HEIGHT - 12 && s_promptRect.y + s_promptRect.h == SCREEN_HEIGHT,
	               "the hint box is positioned at the bottom of the screen");
	CTR_TEST_CHECK(s_promptOrder < s_promptBoxOrder && s_promptBoxOrder < s_frameOrder,
	               "the reversed ordering table draws the hint text and box above the menu");
	sdata->frameCounter = 15;
	s_cursorDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_cursorDraws == 0, "the editing cursor blinks off");
	data.font_charPixHeight[FONT_SMALL] = 0;
	TestProfileMenu();
	TestNavigation();
	TestTrackImportMenu();
	TestCharacterManagementMenu();
	TestSharedCharacterModelMenu();
	TestSharedCharacterVoiceMenu();
	CTR_TEST_SECTION("Main-menu session");
	TestSession(CONFIG_MENU_MAIN, MAIN_MENU);
	CTR_TEST_SECTION("Paused race session");
	TestSession(CONFIG_MENU_PAUSE, ARCADE_MODE | PAUSE_1);
	CTR_TEST_SECTION("Reopening resets section navigation");
	struct RectMenu caller = {0};
	MM_ConfigMenu_Open(&caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	MM_ConfigMenu_Open(&caller, CONFIG_MENU_PAUSE);
	CTR_TEST_CHECK(s_currentSection == -1 && s_configScroll.offset == 0,
	               "a new session starts at the section list with reset scrolling");
	CTR_TEST_SECTION("Pause availability policy");
	TestAvailability();
	TestLanguagePicker();
	TestRetailDiscPreference();
	TestExportActiveLanguage();
	CTR_TEST_SECTION("Main-menu editing and values");
	TestEditing(CONFIG_MENU_MAIN);
	CTR_TEST_SECTION("Paused editing, disabled values and colors");
	TestEditing(CONFIG_MENU_PAUSE);
	CTR_TEST_SECTION("Disabling Developer Hacks while paused");
	TestDeveloperGate();
	CTR_TEST_SECTION("Audio from the main menu");
	TestAudio(CONFIG_MENU_MAIN, MAIN_MENU);
	CTR_TEST_SECTION("Audio while paused");
	TestAudio(CONFIG_MENU_PAUSE, ARCADE_MODE | PAUSE_1);
	CTR_TEST_SECTION("Pause entry points, hub cleanup, return and Resume");
	TestPauseEntryPoints();
	CTR_TEST_CHECK(FullScreenMenu_CycleChoice(-10, 3, 1) >= 0 && FullScreenMenu_CycleChoice(-10, 3, -1) < 3,
	               "cycling a choice stored out of range still lands on a valid index");
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
