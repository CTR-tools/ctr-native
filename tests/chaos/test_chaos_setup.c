#include <shared/ctr_test.h>
#include <common.h>
#include <game/adventure-rules/AdventureRandomizer.h>
#include <game/adventure-rules/AdventureRulesFiles.h>
#include <game/adventure-rules/AdventureSession.h>

struct sData sdata_static;
NativeConfig g_config;
struct Data data;
struct OverlayDATA_230 D230;
#define MM_TITLE_MENU_STATE (D230.titleMenuState)
#define MM_menuChaosConfig (sdata->chaosMenu.menu)
static struct GameTracker s_tracker;
static struct DB s_buffer;
static int s_drawnRows;
static int s_drawnFrames;
static const char *s_drawnTitle;
static bool s_drewInterval;
static bool s_drewEffects;
static bool s_drewConfirm;
static s16 s_confirmColor;
static bool s_drewOnOff;
static int s_returns;
static bool s_drewBeforeExit;
static int s_testLevel;
static int s_sessionFinishes;
static int s_sessionReturns;

static int s_rosterQueries;

// No custom characters are active in setup tests.
size_t NativeCharacterLibrary_ActiveCount(void)
{
	s_rosterQueries++;
	return 0;
}

int LOAD_PredictRaceFieldSize(int gameMode1, s32 cupID, int players)
{
	s_rosterQueries++;
	return RaceField_RacerCount(gameMode1, cupID, players, g_config.extendedMultiplayer);
}

void MM_ChaosSession_FinishSetup(bool confirm)
{
	if (confirm)
	{
		s_sessionFinishes++;
	}
	else
	{
		s_sessionReturns++;
	}
}

const char *LANG_GetString(s32 index)
{
	static const char *players[] = {"PLAYER 1", "PLAYER 2", "PLAYER 3", "PLAYER 4"};
	if (index == LNG_PLAYERS)
	{
		return "PLAYERS";
	}
	if (index >= LNG_PLAYER_1 && index <= LNG_PLAYER_4)
	{
		return players[index - LNG_PLAYER_1];
	}
	static char values[LNG_EXPANDED_STRING_COUNT][24];
	if (index < LNG_EXPANDED_STRING_BASE || index >= LNG_EXPANDED_STRING_END)
	{
		return "";
	}
	char *value = values[index - LNG_EXPANDED_STRING_BASE];
	snprintf(value, sizeof(values[0]), "TEXT ID %d", (int)index);
	return value;
}

void MM_Title_CameraReset(void) {}
void MM_Title_KillThread(void) {}
void MM_QuickRace_SetupRace(void) {}
void GAMEPROG_NewProfile_InsideAdv(struct AdvProgress *progress)
{
	memset(progress, 0, sizeof(*progress));
}
void GAMEPROG_ResetAdvMultiplayer(struct AdvMultiplayerSettings *settings)
{
	settings->numPlayers = ADV_MULTIPLAYER_DEFAULT_PLAYERS;
	settings->characterID2 = ADV_MULTIPLAYER_NO_CHARACTER;
}
void MainRaceTrack_RequestLoad(s16 level)
{
	s_testLevel = level;
	s_drewBeforeExit = s_drawnFrames != 0 && s_drawnRows != 0;
}
void RECTMENU_Hide(struct RectMenu *menu)
{
	menu->state |= NEEDS_TO_CLOSE;
}

static void CountedResume(void)
{
	s_returns++;
	s_drewBeforeExit = s_drawnFrames != 0 && s_drawnRows != 0;
}

static int s_nameEntries;
static int s_racerReturns;
void SubmitName_RestoreName(s16 mode)
{
	(void)mode;
	s_nameEntries++;
}
void MM_NewLoad_ReopenCharacterSelect(void)
{
	s_racerReturns++;
}

static bool s_custom;
static int s_randomizes;
static bool s_randomizeResult;
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags)
{ (void)text; (void)x; (void)y; (void)width; (void)font; (void)flags; return 0; }
s32 MixRNG_Scramble(void) { return 7; }
uint32_t Platform_RandomSeed(void) { return 7; }
static bool s_lacksTracks;
bool AdventureRandomizer_LacksTracks(const struct AdventureRandomizerOptions *options) { (void)options; return s_lacksTracks; }
bool AdventureRandomizer_Apply(const struct AdventureRandomizerOptions *options, uint32_t seed)
{
	(void)options;
	(void)seed;
	s_randomizes++;
	return s_randomizeResult;
}
// The custom tracks the pool can offer, and those left out of it.
static int s_poolTracks;
static bool s_poolExcluded[2];
struct AdventureRandomizerTrack *AdventureRandomizer_ListCustomTracks(const struct AdventureRandomizerOptions *options, int *count)
{
	(void)options;
	struct AdventureRandomizerTrack *rows = malloc(len(s_poolExcluded) * sizeof(*rows));
	for (int i = 0; rows != NULL && i < s_poolTracks; i++)
	{
		rows[i] = (struct AdventureRandomizerTrack){.level = (int16_t)i, .excluded = s_poolExcluded[i]};
	}
	*count = rows != NULL ? s_poolTracks : 0;
	return rows;
}
void AdventureRandomizer_ToggleExcluded(struct AdventureRandomizerOptions *options, struct AdventureRandomizerTrack *row)
{
	(void)options;
	row->excluded = !row->excluded;
	s_poolExcluded[row->level] = row->excluded;
}
const char *LevelInfo_DisplayTitle(int levelID, char *const *languageStrings, char *buffer, size_t capacity)
{
	(void)languageStrings;
	snprintf(buffer, capacity, "TRACK %d", levelID);
	return buffer;
}
// Customize has a suite of its own.
static int s_customizes;
struct RectMenu *MM_AdventureCustomize_Enter(void)
{
	s_customizes++;
	return &sdata->adventureCustomizeMenu;
}
bool AdventureSession_IsCustom(void) { return s_custom; }
static struct AdventureSecrets s_secrets;
void AdventureSession_HidePortals(struct AdventureSecrets secrets) { s_secrets = secrets; }
// So does the library.
static int s_libraryLoads;
static int s_librarySaves;
struct RectMenu *MM_AdventureLibrary_Load(struct RectMenu *returnMenu) { s_libraryLoads++; return returnMenu; }
struct RectMenu *MM_AdventureLibrary_Save(struct RectMenu *returnMenu) { s_librarySaves++; return returnMenu; }

// Exercise the real input callback; drawing doubles record submissions, not pixels.
#include <game/230/chaos/MM_ChaosTestRace.c>
// Chaos Setup's way back is counted; the screen it returns to is exercised on its own.
#define MM_AdventureOptions_Resume CountedResume
#include <game/230/chaos/MM_ChaosConfig.c>
#undef MM_AdventureOptions_Resume
#include <game/230/MM_AdventureOptions.c>
#include <game/230/MM_AdventureRandomize.c>
#include <game/MAIN/MainFreeze_Chaos.c>

static const char *s_drawnLabels[FULLSCREEN_MENU_MAX_VISIBLE_ROWS];

void RECTMENU_ClearInput(void)
{
	sdata->AnyPlayerTap = 0;
	sdata->AnyPlayerHold = 0;
}

int OtherFX_Play(u32 soundID, int flags)
{
	(void)soundID;
	(void)flags;
	return 0;
}

void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	(void)y;
	(void)font;
	(void)flags;
	(void)ot;
	if (x == FULLSCREEN_MENU_TITLE_X)
	{
		s_drawnTitle = text;
	}
	else if (x == FULLSCREEN_MENU_LABEL_X)
	{
		if (s_drawnRows < FULLSCREEN_MENU_MAX_VISIBLE_ROWS)
		{
			s_drawnLabels[s_drawnRows] = text;
		}
		s_drawnRows++;
		s_drewInterval |= text == LANG_GetString(LNG_EXPANDED_INTERVAL);
		s_drewEffects |= text == LANG_GetString(LNG_EXPANDED_EFFECTS) || text == LANG_GetString(LNG_EXPANDED_ACTIVE_EFFECTS);
		s_drewConfirm |= text == LANG_GetString(LNG_EXPANDED_CONFIRM);
		if (text == LANG_GetString(LNG_EXPANDED_CONFIRM))
		{
			s_confirmColor = flags;
		}
	}
	else if (x == FULLSCREEN_MENU_VALUE_X)
	{
		s_drewOnOff |= text == LANG_GetString(LNG_EXPANDED_ON) || text == LANG_GetString(LNG_EXPANDED_OFF);
	}
}

void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot)
{
	(void)rect;
	(void)inset;
	(void)ot;
	s_drawnFrames++;
}

void RECTMENU_DrawOuterRect_Edge(RECT *rect, const Color *color, u32 flags, u32 *ot)
{
	(void)rect;
	(void)color;
	(void)flags;
	(void)ot;
}

void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect)
{
	(void)menu;
	RECTMENU_DrawInnerRect(rect, 4, NULL);
}

void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)top; (void)bottom; (void)ot; (void)prims;
}

void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)color; (void)ot; (void)prims;
}

void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{
	(void)rect;
	(void)color;
	(void)transparency;
	(void)ot;
	(void)prims;
}

static void EnterSetup(void)
{
	memset(&sdata_static, 0, sizeof(sdata_static));
	memset(&g_config, 0, sizeof(g_config));
	s_testLevel = -1;
	memset(&s_tracker, 0, sizeof(s_tracker));
	memset(&s_buffer, 0, sizeof(s_buffer));
	sdata->gGT = &s_tracker;
	s_tracker.backBuffer = &s_buffer;
	s_tracker.gameMode1 = ADVENTURE_MODE;
	s_tracker.numPlyrNextGame = 2;
	s_tracker.numPlyrCurrGame = 2;
	sdata->gGamepads = &sdata->gamepadSystem;
	sdata->chaosSettings.durationSeconds = CHAOS_DURATION_DEFAULT_SECONDS;
	sdata->chaosSettings.triggerIntervalSeconds = CHAOS_TRIGGER_INTERVAL_DEFAULT_SECONDS;
	sdata->chaosSettings.armed = true;
	for (int effect = 0; effect < CHAOS_EFFECT_COUNT; effect++)
	{
		sdata->chaosSettings.effects[effect] = ChaosEffect_Def((ChaosEffectId)effect) != NULL;
	}
	sdata->chaosSettings.enabledCount = ChaosEffect_CountEnabled(sdata->chaosSettings.effects);
	s_returns = 0;
	s_sessionFinishes = 0;
	s_sessionReturns = 0;
	s_drewBeforeExit = false;
	MM_ChaosConfig_OnEnter();
}

static void Frame(int tapped, int held)
{
	sdata->frameCounter++;
	s_drawnRows = 0;
	s_drawnFrames = 0;
	s_drawnTitle = NULL;
	s_drewInterval = false;
	s_drewEffects = false;
	s_drewConfirm = false;
	s_confirmColor = -1;
	s_drewOnOff = false;
	memset(s_drawnLabels, 0, sizeof(s_drawnLabels));
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = held;
	sdata->AnyPlayerTap = tapped;
	sdata->AnyPlayerHold = held;
	MM_MenuProc_ChaosConfig(&MM_menuChaosConfig);
}

// A direction held long enough for its repeat to be due once, after a released frame.
static void HoldStep(int button)
{
	Frame(0, 0);
	for (int frame = 0; frame <= FULLSCREEN_MENU_HOLD_DELAY_FRAMES; frame++)
	{
		Frame(0, button);
	}
}

static void TestTriggerLayoutAndIntervalRetention(void)
{
	CTR_TEST_SECTION("trigger changes preserve the hidden interval and keep both action rows");
	EnterSetup();
	sdata->chaosSettings.triggerIntervalSeconds = 20;
	MM_menuChaosConfig.rowSelected = 2;
	HoldStep(BTN_RIGHT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, 25, "the numeric interval commits immediately");
	MM_menuChaosConfig.rowSelected = 1;
	for (int trigger = CHAOS_TRIGGER_PICKUP; trigger <= CHAOS_TRIGGER_COUNT; trigger++)
	{
		Frame(BTN_CROSS, 0);
		const int expectedTrigger = trigger % CHAOS_TRIGGER_COUNT;
		const bool timed = expectedTrigger == CHAOS_TRIGGER_RANDOM || expectedTrigger == CHAOS_TRIGGER_INTERVAL ||
		                   expectedTrigger == CHAOS_TRIGGER_EXTERNAL;
		CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, expectedTrigger, "Cross cycles the stored trigger");
		CTR_TEST_CHECK_EQ(s_drawnRows, timed ? 8 : 7, "the destination layout includes multiplayer options in the same frame");
		CTR_TEST_CHECK(s_drewInterval == timed, "Interval is present only for timed triggers");
		CTR_TEST_CHECK(s_drewEffects && s_drewConfirm, "Effects and Confirm remain visible after every trigger change");
		CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, 25, "hiding Interval never loses its value");
		if (expectedTrigger == CHAOS_TRIGGER_EXTERNAL)
		{
			MM_menuChaosConfig.rowSelected = 2;
			HoldStep(BTN_RIGHT);
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, 30, "External exposes an editable interval");
			HoldStep(BTN_LEFT);
			MM_menuChaosConfig.rowSelected = 1;
		}
	}
}

static void TestEffectsCommitAndPageTransitions(void)
{
	CTR_TEST_SECTION("effect toggles commit directly and Back draws the destination page");
	EnterSetup();
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_CHAOS_EFFECTS_TITLE), "opening Effects draws its title immediately");
	CTR_TEST_CHECK_EQ(s_drawnRows, FULLSCREEN_MENU_MAX_VISIBLE_ROWS, "Effects uses the shared visible-row limit");
	CTR_TEST_CHECK(s_drewOnOff, "creation still shows the editable effect toggles");
	MM_menuChaosConfig.rowSelected = CHAOS_EFFECT_FLY_ME_TO_THE_MOON;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(!sdata->chaosSettings.effects[CHAOS_EFFECT_FLY_ME_TO_THE_MOON], "Cross updates the stored effect without leaving its page");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, CHAOS_EFFECT_COUNT - 1, "the cached count changes with the toggle");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_CHAOS_SETUP_TITLE), "Back draws Settings immediately");
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.effectsRow, "Back selects the Effects action");
	CTR_TEST_CHECK_EQ(s_drawnRows, 8, "the return frame contains all multiplayer settings rows");
	CTR_TEST_CHECK_EQ(s_returns, 0, "Effects Back stays inside the setup screen");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_returns, 1, "Confirm proceeds once");
	CTR_TEST_CHECK(s_drewBeforeExit, "Confirm draws before handing control back to the chain");
}

// Roster scans grow with the installed characters, so drawing must not repeat them.
static void TestRosterIsCountedOnEntry(void)
{
	CTR_TEST_SECTION("Effects draws from the roster counted on entry");
	EnterSetup();
	s_rosterQueries = 0;
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	Frame(BTN_DOWN, 0);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_rosterQueries, 0, "opening, scrolling and toggling effects never rescans the roster");
	MM_ChaosConfig_OnEnter();
	CTR_TEST_CHECK(s_rosterQueries > 0, "a new visit counts the roster again");
}

static void TestConfirmRequiresAnEffect(void)
{
	CTR_TEST_SECTION("Confirm requires at least one selected effect and updates after toggling");
	EnterSetup();
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	const int rows = Chaos_PageRowCount(&sdata->chaosMenu);
	for (int effect = 0; effect < rows; effect++)
	{
		MM_menuChaosConfig.rowSelected = effect;
		Frame(BTN_CROSS, 0);
	}
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, 0, "all effects can be deselected during creation");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK(s_drewConfirm && s_confirmColor == GRAY, "Confirm remains visible but gray with no effects selected");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	Frame(BTN_CIRCLE, 0);
	CTR_TEST_CHECK_EQ(s_returns, 0, "neither activation button can finish an empty Chaos selection");
	CTR_TEST_CHECK_EQ(s_returns, 0, "a disabled Confirm keeps the creation settings open");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, 1, "one effect can be re-enabled without reopening setup");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(s_confirmColor, ORANGE, "Confirm regains its normal color as soon as an effect is selected");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_returns, 1, "one selected effect is sufficient to confirm creation");
	CTR_TEST_CHECK(s_drewBeforeExit, "re-enabled Confirm preserves the draw-before-exit handoff");
}

static void TestLiveValuesAndInputKinds(void)
{
	CTR_TEST_SECTION("rendering reads live values and input changes only the intended field");
	EnterSetup();
	sdata->chaosSettings.durationSeconds = 35;
	sdata->chaosSettings.triggerIntervalSeconds = 65;
	unsigned char before[sizeof(struct ChaosSettings)];
	memcpy(before, &sdata->chaosSettings, sizeof(before));
	Frame(0, 0);
	CTR_TEST_CHECK(memcmp(before, &sdata->chaosSettings, sizeof(before)) == 0, "an idle frame cannot overwrite live settings with cached values");
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, 35, "Cross does not step numeric values");
	HoldStep(BTN_RIGHT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, 40, "a slider steps from the live value rather than a mirror");
	MM_menuChaosConfig.rowSelected = 1;
	HoldStep(BTN_RIGHT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_RANDOM, "a held direction does not cycle enum choices");
	Frame(BTN_RIGHT, BTN_RIGHT);
	CTR_TEST_CHECK(sdata->chaosSettings.trigger != CHAOS_TRIGGER_RANDOM, "a tapped right arrow picks the next choice");
	Frame(BTN_LEFT, BTN_LEFT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_RANDOM, "a tapped left arrow picks the previous choice");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(s_returns, 1, "Settings Back returns to the chain once");
	CTR_TEST_CHECK(s_drewBeforeExit, "Settings Back draws before handing control back to the chain");
	MM_ChaosConfig_OnEnter();
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, 0, "a new visit starts on Duration");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, 40, "re-entering setup preserves the current creation's values");
}

static void TestResidentRestore(void)
{
	CTR_TEST_SECTION("restoring resident state resumes Effects and the saved settings layout");
	EnterSetup();
	// Snapshot precisely the resident aggregate owned by the SDATA checkpoint
	// region. Leaving page/scroll/cache state file-static breaks this round trip.
	MM_menuChaosConfig.rowSelected = 1;
	Frame(BTN_CROSS, 0); // Pickup hides Interval.
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0); // Effects.
	const int lastRow = Chaos_PageRowCount(&sdata->chaosMenu) - 1;
	MM_menuChaosConfig.rowSelected = lastRow;
	Frame(BTN_CROSS, 0);
	static struct sData snapshot;
	memcpy(&snapshot, &sdata_static, sizeof(snapshot));
	const int savedScroll = sdata->chaosMenu.scroll[CHAOS_PAGE_EFFECTS].offset;
	CTR_TEST_CHECK(savedScroll > 0, "the saved Effects page is scrolled beyond its first row");

	Frame(BTN_TRIANGLE, 0);
	MM_menuChaosConfig.rowSelected = 1;
	Frame(BTN_CROSS, 0); // Interval restores the hidden row.
	MM_ChaosConfig_OnEnter();
	memcpy(&sdata_static, &snapshot, sizeof(snapshot));
	Frame(0, 0);
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_CHAOS_EFFECTS_TITLE),
	               "an idle frame resumes the saved page rather than the later visit");
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, lastRow, "the saved cursor resumes on the last effect");
	CTR_TEST_CHECK_EQ(sdata->chaosMenu.scroll[CHAOS_PAGE_EFFECTS].offset, savedScroll, "the saved scroll position survives the next frame");
	CTR_TEST_CHECK(!sdata->chaosSettings.effects[CHAOS_EFFECT_COUNT - 1], "the saved toggle survives without a stale value mirror");
	CTR_TEST_CHECK(MM_menuChaosConfig.funcPtr == MM_MenuProc_ChaosConfig, "the resident menu retains its input callback");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.effectsRow, "Back uses the saved Effects action position");
	CTR_TEST_CHECK_EQ(s_drawnRows, 7, "Back resumes the saved multiplayer untimed layout");
	CTR_TEST_CHECK(!s_drewInterval && s_drewEffects && s_drewConfirm, "the restored row cache agrees with the restored trigger");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_returns, 1, "Confirm still proceeds from the restored layout");
}

static void TestPauseEntryVisibility(void)
{
	CTR_TEST_SECTION("armed Adventure and session rules add a pause action only in supported modes");
	EnterSetup();
	struct MenuRow base[] = {
		{LNG_RESUME, 2, 1, 0, 0},
		{LNG_EXIT_TO_MAP, 0, 2, 1, 1},
		{LNG_OPTIONS, 1, 0, 2, 2},
		{RECTMENU_STRING_NONE, 0, 0, 0, 0},
	};
	struct RectMenu pause = {.rows = base, .rowSelected = 3};
	const struct
	{
		u32 mode;
		bool supportedPause;
	} cases[] = {
		{ADVENTURE_ARENA, true},
		{ADVENTURE_MODE, true},
		{ADVENTURE_MODE | ADVENTURE_CUP, true},
		{ADVENTURE_MODE | RELIC_RACE, true},
		{ADVENTURE_MODE | CRYSTAL_CHALLENGE, true},
		{ADVENTURE_MODE | ADVENTURE_BOSS, true},
		{ARCADE_MODE, true},
		{0, true},
		{TIME_TRIAL, false},
		{BATTLE_MODE, true},
		{MAIN_MENU | ADVENTURE_MODE, false},
		{GAME_CUTSCENE | ADVENTURE_MODE, false},
	};
	for (int i = 0; i < (int)len(cases); i++)
	{
		for (int armed = 0; armed <= 1; armed++)
		{
			for (int players = 1; players <= CHAOS_MAX_HUMAN_PLAYERS; players++)
			{
				s_tracker.gameMode1 = cases[i].mode | PAUSE_1;
				s_tracker.numPlyrCurrGame = players;
				sdata->chaosSettings.armed = armed != 0;
				const bool visible = armed && cases[i].supportedPause;
				MainFreeze_ChaosPauseMenu(&pause, base, 3);
				CTR_TEST_CHECK((pause.rows == sdata->chaosPauseRows) == visible, "Chaos Rules requires armed rules in a supported mode for every player count");
				if (visible)
				{
					CTR_TEST_CHECK_EQ(pause.rows[3].stringIndex, LNG_EXPANDED_CHAOS_RULES, "Chaos Rules is appended after Options");
					CTR_TEST_CHECK_EQ(pause.rows[0].rowOnPressUp, 3, "Up from Resume wraps to Chaos Rules");
					CTR_TEST_CHECK_EQ(pause.rows[2].rowOnPressDown, 3, "Down from Options reaches Chaos Rules");
					CTR_TEST_CHECK_EQ(pause.rows[3].rowOnPressDown, 0, "Down from Chaos Rules wraps to Resume");
					CTR_TEST_CHECK_EQ(pause.rows[4].stringIndex, RECTMENU_STRING_NONE, "the extended list has a real terminator");
				}
			}
		}
	}
	s_tracker.gameMode1 = ADVENTURE_MODE | PAUSE_1;
	sdata->chaosSettings.armed = true;
	memset(sdata->chaosSettings.effects, 0, sizeof(sdata->chaosSettings.effects));
	sdata->chaosSettings.enabledCount = 0;
	MainFreeze_ChaosPauseMenu(&pause, base, 3);
	CTR_TEST_CHECK(pause.rows == sdata->chaosPauseRows, "Chaos with zero selected effects still exposes its settings");
	CTR_TEST_CHECK_EQ(base[0].rowOnPressUp, 2, "building the extra action never edits the base rows");
}

static void TestReadOnlyPauseView(void)
{
	CTR_TEST_SECTION("pause reuses Settings and Effects without changing the profile");
	EnterSetup();
	s_tracker.gameMode1 = ADVENTURE_MODE | PAUSE_1;
	struct RectMenu pause = {.rowSelected = 4};
	unsigned char before[sizeof(struct ChaosSettings)];
	memcpy(before, &sdata->chaosSettings, sizeof(before));
	MM_ChaosConfig_OpenReadOnly(&pause);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &MM_menuChaosConfig, "the viewer becomes a standalone menu");
	sdata->ptrDesiredMenu = NULL;
	for (int row = 0; row < 3; row++)
	{
		MM_menuChaosConfig.rowSelected = row;
		Frame(BTN_CROSS | BTN_CIRCLE, BTN_LEFT);
		HoldStep(BTN_RIGHT);
	}
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_CHAOS_RULES), "pause uses the Chaos Rules title");
	CTR_TEST_CHECK_EQ(s_drawnRows, 7, "the timed read-only page includes distribution, players and Effects");
	CTR_TEST_CHECK(!s_drewConfirm && s_drewInterval && s_drewEffects, "the pause view has no creation Confirm action");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_ACTIVE_EFFECTS), "Active Effects draws immediately in the read-only view");
	for (int effect = 0; effect < CHAOS_EFFECT_COUNT; effect++)
	{
		MM_menuChaosConfig.rowSelected = (s16)effect;
		Frame(BTN_CROSS | BTN_CIRCLE, BTN_RIGHT);
	}
	CTR_TEST_CHECK(sdata->chaosMenu.scroll[CHAOS_PAGE_EFFECTS].offset > 0, "the read-only effect list still scrolls to the last effect");
	CTR_TEST_CHECK(memcmp(before, &sdata->chaosSettings, sizeof(before)) == 0, "confirm buttons and directions cannot change any saved parameter or flag");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.effectsRow, "Effects Back returns to its Settings action");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == NULL, "Effects Back stays inside the viewer");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &pause, "Settings Back returns to the original pause menu");
	CTR_TEST_CHECK_EQ(pause.rowSelected, 4, "the pause menu retains its selected action");
	CTR_TEST_CHECK((s_tracker.gameMode1 & PAUSE_1) != 0, "closing the viewer keeps the game paused");
	CTR_TEST_CHECK_EQ(s_returns, 0, "the viewer never calls the new-file chain");

	// All players may inspect pause settings, matching the parent pause menu.
	MM_ChaosConfig_OpenReadOnly(&pause);
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	sdata->gGamepads->gamepad[0].buttonsTapped = 0;
	sdata->AnyPlayerTap = BTN_CROSS;
	MM_MenuProc_ChaosConfig(&MM_menuChaosConfig);
	CTR_TEST_CHECK_EQ(sdata->chaosMenu.page, CHAOS_PAGE_EFFECTS, "a confirm from another player can open Effects");
	Frame(BTN_START, 0);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &pause, "Start returns from Effects to pause");
	MM_ChaosConfig_OpenReadOnly(&pause);
	Frame(BTN_SQUARE_one, 0);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &pause, "Square also returns to pause");

	sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
	MM_ChaosConfig_OpenReadOnly(&pause);
	Frame(0, 0);
	CTR_TEST_CHECK(s_drewInterval && s_drawnRows == 7, "External shows Interval and multiplayer options in the pause rules");
	const u16 externalInterval = sdata->chaosSettings.triggerIntervalSeconds;
	MM_menuChaosConfig.rowSelected = 2;
	HoldStep(BTN_RIGHT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, externalInterval, "the External pause interval remains read-only");

	sdata->chaosSettings.trigger = CHAOS_TRIGGER_PICKUP;
	MM_ChaosConfig_OpenReadOnly(&pause);
	Frame(0, 0);
	CTR_TEST_CHECK_EQ(s_drawnRows, 6, "untimed triggers omit Interval in the multiplayer pause view too");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	static struct sData snapshot;
	memcpy(&snapshot, &sdata_static, sizeof(snapshot));
	MM_ChaosConfig_OnEnter();
	memcpy(&sdata_static, &snapshot, sizeof(snapshot));
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(sdata->chaosMenu.returnMenu == &pause, "resident restore retains the read-only mode and pause return destination");
	Frame(BTN_START, 0);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &pause, "a restored viewer still returns to the correct pause menu");
}

static void TestFilteredActiveEffects(void)
{
	CTR_TEST_SECTION("Active Effects lists only enabled names and handles an empty selection");
	EnterSetup();
	memset(sdata->chaosSettings.effects, 0, sizeof(sdata->chaosSettings.effects));
	sdata->chaosSettings.effects[CHAOS_EFFECT_GROUNDED] = true;
	sdata->chaosSettings.effects[CHAOS_EFFECT_FAIR_MODE] = true;
	sdata->chaosSettings.effects[CHAOS_EFFECT_BIG_KART_ENERGY] = true;
	sdata->chaosSettings.enabledCount = 3;
	struct RectMenu pause = {0};
	MM_ChaosConfig_OpenReadOnly(&pause);
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(0, 0);
	CTR_TEST_CHECK(s_drawnLabels[sdata->chaosMenu.effectsRow] == LANG_GetString(LNG_EXPANDED_ACTIVE_EFFECTS), "the Rules action names the filtered page");
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_drawnRows, 3, "disabled effects do not leave rows or gaps");
	CTR_TEST_CHECK(s_drawnLabels[0] == LANG_GetString(LNG_EXPANDED_CHAOS_EFFECT_BASE + CHAOS_EFFECT_GROUNDED), "the first visible row maps past the disabled first effect");
	CTR_TEST_CHECK(s_drawnLabels[1] == LANG_GetString(LNG_EXPANDED_CHAOS_EFFECT_BASE + CHAOS_EFFECT_FAIR_MODE), "the next row skips disabled effects in the middle");
	CTR_TEST_CHECK(s_drawnLabels[2] == LANG_GetString(LNG_EXPANDED_CHAOS_EFFECT_BASE + CHAOS_EFFECT_BIG_KART_ENERGY), "the final enabled effect is included");
	CTR_TEST_CHECK(!s_drewOnOff, "the read-only list has no ON/OFF column");
	Frame(BTN_UP, 0);
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, 2, "navigation wraps within the filtered list");
	Frame(BTN_DOWN, 0);
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, 0, "Down wraps from the last enabled effect");

	memset(sdata->chaosSettings.effects, 0, sizeof(sdata->chaosSettings.effects));
	sdata->chaosSettings.enabledCount = 0;
	MM_ChaosConfig_OpenReadOnly(&pause);
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_EXPANDED_ACTIVE_EFFECTS), "an empty selection still opens Active Effects");
	CTR_TEST_CHECK_EQ(s_drawnRows, 0, "an empty selection draws no effect rows");
	CTR_TEST_CHECK(!s_drewOnOff, "the empty page has no toggle column either");
	Frame(BTN_DOWN | BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, 0, "navigation and confirm on an empty list cannot enable an effect");
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.effectsRow, "Back works from the empty list");
}

static void CheckTestRaceGrid(void)
{
	u32 occupied = 0;
	const int count = RACE_FIELD_FULL_GRID_RACERS;
	for (int i = 0; i < count; i++)
	{
		const u8 slot = (u8)sdata->kartSpawnOrderArray[i];
		CTR_TEST_CHECK(slot < count && (occupied & (1u << slot)) == 0,
		               "each test-race kart has a distinct valid starting slot");
		if (slot < count)
		{
			occupied |= 1u << slot;
		}
	}
	CTR_TEST_CHECK_EQ(sdata->kartSpawnOrderArray[0], count - 1,
	                  "the test-race human starts at the back of the Adventure grid");
}

static void TestCompatibleEffectRows(void)
{
	CTR_TEST_SECTION("setup lists and toggles only effects compatible with the selected event and player count");
	const int modes[] = {ADVENTURE_MODE, ARCADE_MODE, ARCADE_MODE | RELIC_RACE,
	                     ARCADE_MODE | CRYSTAL_CHALLENGE, 0, BATTLE_MODE};
	for (int mode = 0; mode < (int)len(modes); mode++)
	{
		for (int players = 1; players <= 4; players++)
		{
			for (int extended = 0; extended <= 1; extended++)
			{
				EnterSetup();
				s_tracker.gameMode1 = modes[mode] | MAIN_MENU;
				s_tracker.numPlyrNextGame = players;
				s_tracker.numPlyrCurrGame = players == 1 ? 2 : 1;
				g_config.extendedMultiplayer = extended != 0;
				MM_ChaosConfig_OnEnter();
				sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
				const bool adventure = (modes[mode] & ADVENTURE_MODE) != 0;
				const bool bots = (adventure || modes[mode] == ARCADE_MODE) && (players <= 2 || extended);
				const bool teleports = (modes[mode] & (BATTLE_MODE | CRYSTAL_CHALLENGE)) == 0;
				int row = 0;
				ChaosEffectId lastEffect = CHAOS_EFFECT_NONE;
				for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
				{
					const ChaosEffectDef *def = ChaosEffect_Def((ChaosEffectId)id);
					const bool expected = def != NULL &&
					    (def->scope != CHAOS_SCOPE_BOTS || bots) &&
					    ((id != CHAOS_EFFECT_YARDRAT_TRAINING && id != CHAOS_EFFECT_DEFECTIVE_TELEPORT) || teleports);
					if (expected)
					{
						CTR_TEST_CHECK_EQ(Chaos_EffectForRow(row++), id,
						                  "rows follow event type and the prospective grid in catalogue order, ignoring title-menu flags");
						lastEffect = (ChaosEffectId)id;
					}
				}
				CTR_TEST_CHECK_EQ(Chaos_PageRowCount(&sdata->chaosMenu), row, "scrolling counts only compatible effects");
				CTR_TEST_CHECK_EQ(Chaos_EffectForRow(row), CHAOS_EFFECT_NONE, "no effect exists past the filtered list");
				MM_menuChaosConfig.rowSelected = row - 1;
				Frame(BTN_CROSS, 0);
				// Derive the expected ID so appending another effect keeps this a mapping check.
				CTR_TEST_CHECK(!sdata->chaosSettings.effects[lastEffect],
				               "toggling a shifted row edits the mapped effect, not the raw row index");
				CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, CHAOS_EFFECT_COUNT - 1,
				                  "hidden preferences remain intact while the cached count tracks the edited effect");

				ChaosEffectId compatible[CHAOS_EFFECT_COUNT];
				const int numCompatible = sdata->chaosMenu.numEffects;
				memcpy(compatible, sdata->chaosMenu.visibleEffects, sizeof(compatible));

				struct RectMenu pause = {0};
				s_tracker.numPlyrCurrGame = players;
				MM_ChaosConfig_OpenReadOnly(&pause);
				sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
				row = 0;
				for (int index = 0; index < numCompatible; index++)
				{
					const ChaosEffectId id = compatible[index];
					if (sdata->chaosSettings.effects[id])
					{
						CTR_TEST_CHECK_EQ(Chaos_EffectForRow(row++), id, "read-only rows skip both incompatible effects and the disabled preference");
					}
				}
				CTR_TEST_CHECK_EQ(Chaos_PageRowCount(&sdata->chaosMenu), row, "read-only scrolling uses the same filtered list as row selection");
				CTR_TEST_CHECK_EQ(Chaos_EffectForRow(row), CHAOS_EFFECT_NONE, "read-only mapping ends at the reported row count");
			}
		}
	}
}

static void TestIncompatibleSelectionCannotConfirm(void)
{
	CTR_TEST_SECTION("hidden enabled effects cannot confirm a setup with no compatible selection");
	EnterSetup();
	s_tracker.gameMode1 = BATTLE_MODE | MAIN_MENU;
	s_tracker.numPlyrNextGame = 2;
	memset(sdata->chaosSettings.effects, 0, sizeof(sdata->chaosSettings.effects));
	sdata->chaosSettings.effects[CHAOS_EFFECT_ARENA_CHAMPIONS] = true;
	sdata->chaosSettings.enabledCount = 1;
	MM_ChaosConfig_OpenSession();
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(!Chaos_CanConfirm() && s_sessionFinishes == 0, "a bot-only selection cannot confirm Battle rules");
	sdata->chaosSettings.effects[CHAOS_EFFECT_MIRROR_MIRROR] = true;
	sdata->chaosSettings.enabledCount++;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_sessionFinishes, 1, "a compatible selected effect enables Confirm");
	struct RectMenu pause = {0};
	s_tracker.numPlyrCurrGame = 1;
	MM_ChaosConfig_OpenReadOnly(&pause);
	sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
	CTR_TEST_CHECK_EQ(Chaos_PageRowCount(&sdata->chaosMenu), 1,
	                  "read-only session rules hide the incompatible bot effect but retain the compatible effect");
}

static void TestSessionSetup(void)
{
	CTR_TEST_SECTION("the shared editor dispatches session confirmation and Back using the live rules");
	EnterSetup();
	s_tracker.gameMode1 = ARCADE_MODE;
	sdata->chaosSettings.durationSeconds = 10;
	MM_ChaosConfig_OpenSession();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &MM_menuChaosConfig && sdata->chaosMenu.sessionSetup,
	               "the session editor becomes the active full-screen menu");
	HoldStep(BTN_RIGHT);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, 15, "the editor changes the live duration");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.numSettings - 1;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_sessionFinishes, 1, "Confirm resumes session selection");
	CTR_TEST_CHECK_EQ(s_returns, 0, "session Confirm does not advance Adventure creation");
	MM_ChaosConfig_OpenSession();
	Frame(BTN_TRIANGLE, 0);
	CTR_TEST_CHECK_EQ(s_sessionReturns, 1, "Back returns to the session mode prompt");
	CTR_TEST_CHECK_EQ(s_returns, 0, "session Back does not retreat through Adventure creation");
	g_config.chaosQuickRace = true;
	MM_ChaosConfig_OpenSession();
	sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, -1, "the Adventure test shortcut is unavailable in session setup");
}

static void SelectSetting(enum ChaosSetting setting)
{
	for (int row = 0; row < sdata->chaosMenu.numSettings; row++)
	{
		if (sdata->chaosMenu.visibleSettings[row] == setting)
		{
			MM_menuChaosConfig.rowSelected = row;
			return;
		}
	}
	CtrTest_Bail("the requested Chaos setting must be visible");
}

static void TestPersonalDistributionSetup(void)
{
	CTR_TEST_SECTION("session distribution preserves common rules and excludes personal External");
	const int modes[] = {ARCADE_MODE, ARCADE_MODE | RELIC_RACE, ARCADE_MODE | CRYSTAL_CHALLENGE, 0, BATTLE_MODE};
	for (int mode = 0; mode < (int)len(modes); mode++)
	{
		for (int players = 1; players <= CHAOS_MAX_HUMAN_PLAYERS; players++)
		{
			EnterSetup();
			s_tracker.gameMode1 = modes[mode] | MAIN_MENU;
			s_tracker.numPlyrNextGame = players;
			MM_ChaosConfig_OpenSession();
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.distribution, CHAOS_DISTRIBUTION_SHARED, "new rules default to shared distribution");
			if (players == 1)
			{
				sdata->chaosSettings.distribution = CHAOS_DISTRIBUTION_PER_PLAYER;
				sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
				MM_ChaosConfig_OpenSession();
				CTR_TEST_CHECK_EQ(sdata->chaosSettings.distribution, CHAOS_DISTRIBUTION_SHARED, "solo setup clears a personal preference from a previous multiplayer session");
				CTR_TEST_CHECK(!Chaos_HasDistributionChoice() && !Chaos_SettingsArePersonal(), "solo setup uses shared rules without offering distribution");
				for (int row = 0; row < sdata->chaosMenu.numSettings; row++)
				{
					CTR_TEST_CHECK(sdata->chaosMenu.visibleSettings[row] != CHAOS_SETTING_DISTRIBUTION, "solo setup omits the distribution row");
				}
				CTR_TEST_CHECK(Chaos_CanConfirm(), "solo External remains confirmable after clearing a personal preference");
				s_tracker.gameMode1 = modes[mode] | PAUSE_1;
				s_tracker.numPlyrCurrGame = 1;
				s_tracker.numPlyrNextGame = 4;
				struct RectMenu pause = {0};
				const struct ChaosSettings before = sdata->chaosSettings;
				MM_ChaosConfig_OpenReadOnly(&pause);
				CTR_TEST_CHECK(!Chaos_HasDistributionChoice(), "solo pause uses the current player count rather than the next session's count");
				for (int row = 0; row < sdata->chaosMenu.numSettings; row++)
				{
					CTR_TEST_CHECK(sdata->chaosMenu.visibleSettings[row] != CHAOS_SETTING_DISTRIBUTION, "solo pause omits the distribution row");
				}
				CTR_TEST_CHECK(memcmp(&before, &sdata->chaosSettings, sizeof(before)) == 0, "opening solo pause does not modify settings");
				continue;
			}
			SelectSetting(CHAOS_SETTING_DISTRIBUTION);
			sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
			const struct ChaosSettings shared = sdata->chaosSettings;
			Frame(BTN_CROSS, 0);
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.distribution, CHAOS_DISTRIBUTION_PER_PLAYER, "Cross selects personal distribution for multiplayer session events");
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_INTERVAL, "switching from shared External selects the matching internal Interval trigger");
			CTR_TEST_CHECK(s_drewInterval, "changing distribution keeps the timed layout coherent in the same frame");
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, shared.durationSeconds, "distribution does not change the common duration");
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, shared.triggerIntervalSeconds, "distribution does not change the common cadence");
			CTR_TEST_CHECK(memcmp(shared.effects, sdata->chaosSettings.effects, sizeof(shared.effects)) == 0, "changing distribution preserves hidden and visible effect preferences");
			SelectSetting(CHAOS_SETTING_TRIGGER);
			Frame(BTN_CROSS, 0);
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_RANDOM, "Cross wraps past unavailable personal External");
			HoldStep(BTN_LEFT);
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_RANDOM, "directions preserve the existing confirm-only choice controls");
			HoldStep(BTN_RIGHT);
			CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_RANDOM, "Right cannot select unavailable personal External either");
			sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
			SelectSetting(CHAOS_SETTING_CONFIRM);
			Frame(BTN_CROSS, 0);
			CTR_TEST_CHECK(s_sessionFinishes == 0 && s_confirmColor == GRAY, "Confirm independently rejects a restored or injected personal External combination");
			sdata->chaosSettings.trigger = CHAOS_TRIGGER_PICKUP;
			Chaos_BuildSettingRows();
			SelectSetting(CHAOS_SETTING_CONFIRM);
			Frame(BTN_CROSS, 0);
			CTR_TEST_CHECK_EQ(s_sessionFinishes, 1, "valid personal rules resume the ordinary session flow");

			s_tracker.gameMode1 = modes[mode] | PAUSE_1;
			s_tracker.numPlyrCurrGame = players;
			struct RectMenu pause = {0};
			const struct ChaosSettings before = sdata->chaosSettings;
			MM_ChaosConfig_OpenReadOnly(&pause);
			SelectSetting(CHAOS_SETTING_DISTRIBUTION);
			Frame(BTN_CROSS, BTN_LEFT);
			CTR_TEST_CHECK_EQ(Chaos_SettingValue(CHAOS_SETTING_DISTRIBUTION), CHAOS_DISTRIBUTION_PER_PLAYER, "pause rules show the chosen personal distribution");
			CTR_TEST_CHECK(memcmp(&before, &sdata->chaosSettings, sizeof(before)) == 0, "pause cannot edit distribution or common rules");
		}
	}

	EnterSetup();
	sdata->chaosSettings.distribution = CHAOS_DISTRIBUTION_PER_PLAYER;
	s_tracker.numPlyrNextGame = 1;
	MM_ChaosConfig_OnEnter();
	CTR_TEST_CHECK_EQ(sdata->chaosMenu.numSettings, 6, "solo Adventure creation omits the multiplayer rows");
	CTR_TEST_CHECK(!Chaos_SettingsArePersonal(), "solo Adventure setup returns to shared distribution");
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
	CTR_TEST_CHECK(Chaos_CanConfirm(), "solo Adventure External remains valid after the distribution reset");
	struct RectMenu pause = {0};
	MM_ChaosConfig_OpenReadOnly(&pause);
	CTR_TEST_CHECK_EQ(sdata->chaosMenu.numSettings, 7, "two-player Adventure pause exposes the multiplayer rules");
	CTR_TEST_CHECK(!Chaos_SettingsArePersonal(), "Adventure pause shows the selected shared distribution");

	s_tracker.gameMode1 = ARCADE_MODE | MAIN_MENU;
	MM_ChaosConfig_OpenSession();
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.distribution, CHAOS_DISTRIBUTION_SHARED, "solo Arcade returns to shared rules without a distribution choice");
	SelectSetting(CHAOS_SETTING_TRIGGER);
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_INTERVAL;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_EXTERNAL, "shared distribution still offers External");
}

static void TestAdventureDistributionSetup(void)
{
	CTR_TEST_SECTION("Adventure creation offers personal distribution with the same External restriction");
	EnterSetup();
	CTR_TEST_CHECK(Chaos_HasDistributionChoice(), "two-player Adventure creation exposes distribution without a session setup flag");
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
	SelectSetting(CHAOS_SETTING_DISTRIBUTION);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(Chaos_SettingsArePersonal() && sdata->chaosSettings.trigger == CHAOS_TRIGGER_INTERVAL, "personal Adventure replaces External with Interval");
	sdata->chaosSettings.disabledPlayers[0] = true;
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_EXTERNAL;
	SelectSetting(CHAOS_SETTING_CONFIRM);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(s_returns == 0 && s_confirmColor == GRAY, "Adventure cannot confirm a restored personal External combination");
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_INTERVAL;
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK_EQ(s_returns, 1, "Adventure can confirm personal rules with only player two participating");
	CTR_TEST_CHECK_EQ(s_sessionFinishes, 0, "Adventure confirmation keeps its own creation flow");
	struct RectMenu pause = {0};
	MM_ChaosConfig_OpenReadOnly(&pause);
	SelectSetting(CHAOS_SETTING_DISTRIBUTION);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(Chaos_SettingsArePersonal(), "Adventure pause presents personal distribution without changing it");
	SelectSetting(CHAOS_SETTING_PLAYERS);
	Frame(BTN_CROSS, 0);
	CTR_TEST_CHECK(sdata->chaosMenu.page == CHAOS_PAGE_PLAYERS && s_drawnRows == 2, "Adventure pause exposes its two saved player toggles");
}

static void TestAdventureHubRules(void)
{
	CTR_TEST_SECTION("Adventure hub rules use the saved race player count rather than the single hub kart");
	for (int players = 1; players <= ADV_MULTIPLAYER_NUM_PLAYERS_MAX; players++)
	{
		for (int distribution = 0; distribution < CHAOS_DISTRIBUTION_COUNT; distribution++)
		{
			EnterSetup();
			s_tracker.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA | PAUSE_1;
			s_tracker.numPlyrCurrGame = 1;
			s_tracker.numPlyrNextGame = 1;
			sdata->advMultiplayer.numPlayers = players;
			sdata->chaosSettings.distribution = distribution;
			sdata->chaosSettings.disabledPlayers[1] = true;
			const struct ChaosSettings before = sdata->chaosSettings;
			struct RectMenu pause = {0};
			MM_ChaosConfig_OpenReadOnly(&pause);
			CTR_TEST_CHECK_EQ(Chaos_MenuPlayerCount(), players, "the hub viewer reads the saved Adventure player count");
			CTR_TEST_CHECK_EQ(Chaos_HasDistributionChoice(), players > 1, "co-op hub rules expose distribution while solo hub rules omit it");
			if (players > 1)
			{
				SelectSetting(CHAOS_SETTING_DISTRIBUTION);
				Frame(BTN_CROSS, BTN_RIGHT);
				CTR_TEST_CHECK_EQ(Chaos_SettingValue(CHAOS_SETTING_DISTRIBUTION), distribution, "the co-op hub displays the saved distribution without editing it");
				SelectSetting(CHAOS_SETTING_PLAYERS);
				Frame(BTN_CROSS, 0);
				CTR_TEST_CHECK_EQ(s_drawnRows, 2, "the co-op hub lists both players despite having one kart");
				CTR_TEST_CHECK(s_drawnLabels[1] == LANG_GetString(LNG_PLAYER_2), "the second saved player is visible in the hub rules");
				MM_menuChaosConfig.rowSelected = 1;
				Frame(BTN_CROSS, BTN_LEFT);
				Frame(BTN_TRIANGLE, 0);
				CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.playersRow, "Back returns from the hub player list to its action row");
			}
			else
			{
				for (int row = 0; row < sdata->chaosMenu.numSettings; row++)
				{
					CTR_TEST_CHECK(sdata->chaosMenu.visibleSettings[row] != CHAOS_SETTING_PLAYERS, "solo hub rules do not offer multiplayer options");
				}
			}
			CTR_TEST_CHECK(memcmp(&before, &sdata->chaosSettings, sizeof(before)) == 0, "inspecting hub rules cannot modify distribution or player toggles");
			CTR_TEST_CHECK_EQ(s_tracker.numPlyrCurrGame, 1, "the rules viewer never changes the hub's actual player count");
		}
	}
}

static void TestPlayerSelection(void)
{
	CTR_TEST_SECTION("player selection works with both distributions and remains read-only in pause");
	const int modes[] = {ADVENTURE_MODE, ARCADE_MODE, 0, BATTLE_MODE, ARCADE_MODE | CRYSTAL_CHALLENGE};
	for (int mode = 0; mode < (int)len(modes); mode++)
	{
		for (int players = 2; players <= CHAOS_MAX_HUMAN_PLAYERS; players++)
		{
			for (int distribution = 0; distribution < CHAOS_DISTRIBUTION_COUNT; distribution++)
			{
				EnterSetup();
				s_tracker.gameMode1 = modes[mode] | MAIN_MENU;
				s_tracker.numPlyrNextGame = players;
				s_tracker.numPlyrCurrGame = 1;
				sdata->chaosSettings.distribution = distribution;
				if ((modes[mode] & ADVENTURE_MODE) != 0)
				{
					MM_ChaosConfig_OnEnter();
				}
				else
				{
					MM_ChaosConfig_OpenSession();
				}
				SelectSetting(CHAOS_SETTING_PLAYERS);
				const int playersRow = MM_menuChaosConfig.rowSelected;
				Frame(BTN_CROSS, 0);
				CTR_TEST_CHECK_EQ(sdata->chaosMenu.page, CHAOS_PAGE_PLAYERS, "Players opens its own submenu");
				CTR_TEST_CHECK_EQ(s_drawnRows, players, "setup shows exactly the selected next-game players");
				CTR_TEST_CHECK(s_drawnTitle == LANG_GetString(LNG_PLAYERS), "the submenu uses the localized Players title");
				const struct ChaosSettings before = sdata->chaosSettings;
				for (int player = 0; player < players; player++)
				{
					CTR_TEST_CHECK(!sdata->chaosSettings.disabledPlayers[player], "every present player starts enabled");
					CTR_TEST_CHECK(s_drawnLabels[player] == LANG_GetString(LNG_PLAYER_1 + player), "each row identifies the correct player");
					MM_menuChaosConfig.rowSelected = player;
					Frame(BTN_CROSS, 0);
					CTR_TEST_CHECK(sdata->chaosSettings.disabledPlayers[player], "Cross disables only the selected player");
				}
				Frame(BTN_TRIANGLE, 0);
				CTR_TEST_CHECK_EQ(sdata->chaosMenu.page, CHAOS_PAGE_SETTINGS, "Back returns from Players to settings");
				CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, playersRow, "Back restores the Players action row");
				SelectSetting(CHAOS_SETTING_CONFIRM);
				Frame(BTN_CROSS, 0);
				CTR_TEST_CHECK(s_sessionFinishes == 0 && s_confirmColor == GRAY, "Confirm requires at least one participating player");
				SelectSetting(CHAOS_SETTING_PLAYERS);
				Frame(BTN_CROSS, 0);
				MM_menuChaosConfig.rowSelected = players - 1;
				Frame(BTN_CIRCLE, 0);
				CTR_TEST_CHECK(!sdata->chaosSettings.disabledPlayers[players - 1], "Circle can re-enable the last player without enabling player one");
				Frame(BTN_TRIANGLE, 0);
				CTR_TEST_CHECK(Chaos_CanConfirm(), "one participating player is sufficient in either distribution");
				CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, before.durationSeconds, "player selection does not change duration");
				CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, before.trigger, "player selection does not change the trigger");
				CTR_TEST_CHECK_EQ(sdata->chaosSettings.distribution, distribution, "player selection does not change distribution");
				CTR_TEST_CHECK(memcmp(before.effects, sdata->chaosSettings.effects, sizeof(before.effects)) == 0, "player selection preserves the effect catalogue");
				bool exclusions[CHAOS_MAX_HUMAN_PLAYERS];
				memcpy(exclusions, sdata->chaosSettings.disabledPlayers, sizeof(exclusions));
				SelectSetting(CHAOS_SETTING_DISTRIBUTION);
				Frame(BTN_CROSS, 0);
				CTR_TEST_CHECK(memcmp(exclusions, sdata->chaosSettings.disabledPlayers, sizeof(exclusions)) == 0, "switching distribution preserves the selected participants");
				if (modes[mode] == BATTLE_MODE || (modes[mode] & CRYSTAL_CHALLENGE) != 0)
				{
				}

				s_tracker.gameMode1 = modes[mode] | PAUSE_1;
				s_tracker.numPlyrCurrGame = players;
				s_tracker.numPlyrNextGame = 1;
				struct RectMenu pause = {0};
				const struct ChaosSettings rules = sdata->chaosSettings;
				MM_ChaosConfig_OpenReadOnly(&pause);
				SelectSetting(CHAOS_SETTING_PLAYERS);
				Frame(BTN_CROSS, 0);
				CTR_TEST_CHECK_EQ(s_drawnRows, players, "pause lists current players rather than the next session's count");
				for (int player = 0; player < players; player++)
				{
					MM_menuChaosConfig.rowSelected = player;
					Frame(BTN_CROSS | BTN_CIRCLE, BTN_LEFT);
				}
				CTR_TEST_CHECK(memcmp(&rules, &sdata->chaosSettings, sizeof(rules)) == 0, "pause cannot change participant toggles or other rules");
				Frame(BTN_TRIANGLE, 0);
				CTR_TEST_CHECK_EQ(MM_menuChaosConfig.rowSelected, sdata->chaosMenu.playersRow, "pause Back returns to Players instead of leaving the rules");
			}
		}
	}
	EnterSetup();
	s_tracker.gameMode1 = ARCADE_MODE | MAIN_MENU;
	s_tracker.numPlyrNextGame = 1;
	sdata->chaosSettings.disabledPlayers[0] = true;
	MM_ChaosConfig_OpenSession();
	CTR_TEST_CHECK(!sdata->chaosSettings.disabledPlayers[0] && Chaos_CanConfirm(), "solo setup re-enables player one after a multiplayer exclusion");
	for (int row = 0; row < sdata->chaosMenu.numSettings; row++)
	{
		CTR_TEST_CHECK(sdata->chaosMenu.visibleSettings[row] != CHAOS_SETTING_PLAYERS, "solo setup omits the unnecessary Players submenu");
	}
}

static void TestChaosRaceShortcut(void)
{
	CTR_TEST_SECTION("Start tests the highlighted effect only during editable creation");
	EnterSetup();
	g_config.developerHacksEnabled = true;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, -1, "Start on a settings row does not launch a race");
	MM_menuChaosConfig.rowSelected = sdata->chaosMenu.effectsRow;
	Frame(BTN_CROSS, 0);
	MM_menuChaosConfig.rowSelected = CHAOS_EFFECT_FLY_ME_TO_THE_MOON;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, -1, "the shortcut is disabled by default");
	g_config.chaosQuickRace = true;
	s_tracker.podiumRewardID = STATIC_TROPHY;
	sdata->chaosSettings.effects[CHAOS_EFFECT_FLY_ME_TO_THE_MOON] = false;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, CRASH_COVE, "Start launches Crash Cove even when the highlighted toggle is off");
	CTR_TEST_CHECK_EQ(s_tracker.gameMode1, ADVENTURE_MODE, "the test is an Adventure race");
	CheckTestRaceGrid();
	CTR_TEST_CHECK_EQ(s_tracker.podiumRewardID, NOFUNC, "a previous Adventure reward cannot select the podium overlay for the test race");
	CTR_TEST_CHECK_EQ(sdata->advProfileIndex, -1, "the test is not attached to a save slot");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.durationSeconds, 5, "test duration is five seconds");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.triggerIntervalSeconds, 10, "test interval is ten seconds");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.trigger, CHAOS_TRIGGER_INTERVAL, "the test uses the interval trigger");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, 1, "only one effect is counted");
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		CTR_TEST_CHECK(sdata->chaosSettings.effects[id] == (id == CHAOS_EFFECT_FLY_ME_TO_THE_MOON), "only the highlighted effect is enabled");
	}
	CTR_TEST_CHECK(s_drewBeforeExit, "the menu draws before requesting the transition");

	// Return to creation after another completed Adventure event in this session.
	MM_ChaosConfig_OnEnter();
	sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
	MM_menuChaosConfig.rowSelected = CHAOS_EFFECT_BIG_KART_ENERGY;
	s_tracker.podiumRewardID = STATIC_RELIC;
	memset(sdata->kartSpawnOrderArray, 0, sizeof(sdata->kartSpawnOrderArray));
	s_testLevel = -1;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, CRASH_COVE, "a subsequent shortcut launch requests the test track again");
	CheckTestRaceGrid();
	for (int i = RACE_FIELD_FULL_GRID_RACERS; i < (int)len(sdata->kartSpawnOrderArray); i++)
	{
		CTR_TEST_CHECK_EQ(sdata->kartSpawnOrderArray[i], 0, "the retail shortcut does not write unused expanded-grid slots");
	}
	CTR_TEST_CHECK_EQ(s_tracker.podiumRewardID, NOFUNC, "every shortcut launch clears pending podium rewards");
	CTR_TEST_CHECK_EQ(sdata->chaosSettings.enabledCount, 1, "a subsequent launch still enables exactly one effect");
	CTR_TEST_CHECK(sdata->chaosSettings.effects[CHAOS_EFFECT_BIG_KART_ENERGY] &&
	               !sdata->chaosSettings.effects[CHAOS_EFFECT_FLY_ME_TO_THE_MOON],
	               "a subsequent launch replaces the previous tested effect");

	struct RectMenu pause = {0};
	s_testLevel = -1;
	MM_ChaosConfig_OpenReadOnly(&pause);
	sdata->chaosMenu.page = CHAOS_PAGE_EFFECTS;
	MM_menuChaosConfig.rowSelected = 0;
	Frame(BTN_START, 0);
	CTR_TEST_CHECK_EQ(s_testLevel, -1, "Start in pause remains a return action");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &pause, "pause Start returns to the pause menu");
}

static void AdventureFrame(struct RectMenu *menu, int tapped)
{
	sdata->frameCounter++;
	s_drawnRows = 0;
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = 0;
	sdata->AnyPlayerHold = 0;
	menu->funcPtr(menu);
}

static void SelectRandomizeRow(int label)
{
	for (int row = 0; row < s_randomizePages[s_randomizePage].rowCount; row++)
	{
		if (s_randomizePages[s_randomizePage].rows[row].label == label)
		{
			sdata->adventureRandomizeMenu.rowSelected = (s16)row;
			return;
		}
	}
	CtrTest_Bail("no such row on this page");
}

static void TestRandomizeScreen(void)
{
	struct RectMenu *menu = MM_AdventureRandomize_Enter();
	int off = 0;
	for (int page = 0; page < ADV_RANDOMIZE_PAGE_COUNT; page++)
	{
		for (int row = 0; row < s_randomizePages[page].rowCount; row++)
		{
			const struct AdventureRandomizeRow *entry = &s_randomizePages[page].rows[row];
			off += entry->kind == ADV_RANDOMIZE_ROW_TOGGLE && entry->toggle != &s_randomizeOptions.gateRequirements &&
			       entry->toggle != &s_randomizeOptions.oneLapCups && !*entry->toggle;
		}
	}
	CTR_TEST_CHECK(off == 0 && s_randomizeOptions.customTracks != ADV_RANDOMIZER_CUSTOM_NONE, "every option starts on");
	CTR_TEST_CHECK(!s_randomizeOptions.gateRequirements && !s_randomizeOptions.oneLapCups, "but the requirements of the gates and the short cups");
	s_randomizeOptions = (struct AdventureRandomizerOptions){.destinations = true};
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	s_randomizeResult = true;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizes == 1 && s_randomizeNotice == LNG_EXPANDED_ADVENTURE_RANDOMIZED, "Apply rearranges the adventure and says so");
	s_randomizeResult = false;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizes == 2 && s_randomizeNotice == LNG_EXPANDED_ADVENTURE_RANDOMIZE_FAILED, "and says when it cannot");
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_DESTINATIONS);
	AdventureFrame(menu, BTN_RIGHT);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(!s_randomizeOptions.destinations && s_randomizes == 2, "with nothing to randomize Apply does nothing");
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REWARDS);
	AdventureFrame(menu, BTN_RIGHT);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_KEYS);
	AdventureFrame(menu, BTN_RIGHT);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizeOptions.rewards && s_randomizeOptions.keys && s_randomizes == 3, "rewards and keys can be asked for on their own");
	s_randomizeOptions = (struct AdventureRandomizerOptions){0};
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSSES);
	AdventureFrame(menu, BTN_CROSS);
	for (int row = 0; row < (int)len(s_randomizeBossRows); row++)
	{
		menu->rowSelected = (s16)row;
		AdventureFrame(menu, BTN_RIGHT);
	}
	sdata->ptrDesiredMenu = NULL;
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == NULL && s_randomizeMainRows[menu->rowSelected].page == ADV_RANDOMIZE_PAGE_BOSSES, "Back leaves the bosses' page for the row that opened it");
	CTR_TEST_CHECK(s_randomizeOptions.bossCharacters && s_randomizeOptions.bossWeapons && s_randomizeOptions.bossTracks,
	               "bosses, their weapons and their tracks are asked for apart");
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK_EQ(s_randomizes, 4, "bosses can be randomized on their own");
	s_randomizeOptions = (struct AdventureRandomizerOptions){0};
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS);
	AdventureFrame(menu, BTN_CROSS);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS_GATES);
	AdventureFrame(menu, BTN_RIGHT);
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_randomizeOptions.gateRequirements && !s_randomizeOptions.portalRequirements && !s_randomizeOptions.bossRequirements &&
	                   s_randomizeMainRows[menu->rowSelected].page == ADV_RANDOMIZE_PAGE_REQUIREMENTS,
	               "the requirements have a page that asks for each kind apart");
	s_randomizeOptions = (struct AdventureRandomizerOptions){0};
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_CUP_TRACKS);
	AdventureFrame(menu, BTN_RIGHT);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizeOptions.cupTracks && s_randomizes == 5, "so can the tracks of the gem cups");
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL);
	AdventureFrame(menu, BTN_CROSS);
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CUSTOM);
	AdventureFrame(menu, BTN_LEFT);
	CTR_TEST_CHECK_EQ(s_randomizeOptions.customTracks, ADV_RANDOMIZER_CUSTOM_COMPLETE, "the pool's page picks the custom tracks");
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CHOOSE);
	const s16 chooseRow = menu->rowSelected;
	s_poolTracks = 0;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizePage == ADV_RANDOMIZE_PAGE_POOL && s_randomizeNotice == LNG_EXPANDED_ADVENTURE_RANDOMIZE_NO_TRACKS, "without any there is nothing to choose");
	s_poolTracks = len(s_poolExcluded);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizePage == ADV_RANDOMIZE_PAGE_TRACKS && s_drawnRows == s_poolTracks, "otherwise each has a row");
	AdventureFrame(menu, BTN_DOWN);
	AdventureFrame(menu, BTN_CROSS);
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(!s_poolExcluded[0] && s_poolExcluded[1] && s_randomizePage == ADV_RANDOMIZE_PAGE_POOL && menu->rowSelected == chooseRow,
	               "that leaves it out, and Back returns to the pool");
	s_randomizeOptions.customTracks = ADV_RANDOMIZER_CUSTOM_NONE;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizePage == ADV_RANDOMIZE_PAGE_POOL, "with custom tracks off they cannot be chosen");
	AdventureFrame(menu, BTN_TRIANGLE);
	s_lacksTracks = true;
	SelectRandomizeRow(LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_randomizes == 5 && s_randomizeNotice == LNG_EXPANDED_ADVENTURE_RANDOMIZE_NO_TRACKS, "an empty pool is told apart");
	s_lacksTracks = false;
	s_randomizeOptions = (struct AdventureRandomizerOptions){.destinations = true};
	sdata->ptrDesiredMenu = NULL;
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &sdata->adventureOptionsMenu, "Back returns to Adventure Options");
}

static void TestAdventureOptionsScreen(void)
{
	CTR_TEST_SECTION("Adventure Options sets up Chaos and starts or leaves the new Adventure");
	EnterSetup();
	sdata->chaosSettings.armed = false;
	s_nameEntries = 0;
	s_racerReturns = 0;
	struct RectMenu *menu = MM_AdventureOptions_Enter();
	CTR_TEST_CHECK(menu == &sdata->adventureOptionsMenu, "the screen is resident");
	CTR_TEST_CHECK_EQ(menu->rowSelected, 6, "the cursor starts on Start, with no Chaos Setup row while Chaos is off");

	menu->rowSelected = 0;
	AdventureFrame(menu, BTN_RIGHT);
	CTR_TEST_CHECK(sdata->chaosSettings.armed, "Right turns Chaos on");
	menu->rowSelected = 1;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &sdata->chaosMenu.menu, "the row it adds opens Chaos Setup");
	MM_AdventureOptions_Resume();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == menu, "which comes back here");

	menu->rowSelected = 4;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(!s_surpriseOpen, "the original campaign has no Surprise Mode");

	for (int row = 5; row <= 6; row++)
	{
		menu->rowSelected = (s16)row;
		AdventureFrame(menu, 0);
		AdventureFrame(menu, BTN_CROSS);
	}
	CTR_TEST_CHECK(s_libraryLoads == 1 && s_librarySaves == 1, "Load and Save Configuration use the library");

	s_custom = true;
	menu->rowSelected = 2;
	sdata->ptrDesiredMenu = NULL;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &sdata->adventureRandomizeMenu && s_randomizes == 0, "Randomize opens its own screen");
	TestRandomizeScreen();
	sdata->ptrDesiredMenu = NULL;

	menu->rowSelected = 3;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &sdata->adventureCustomizeMenu && s_customizes == 1, "so does Customize");
	sdata->ptrDesiredMenu = NULL;

	menu->rowSelected = 4;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_surpriseOpen && menu->rowSelected == 0, "a custom adventure can have Surprise Mode, a page of its own");
	menu->rowSelected = 1;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_RIGHT);
	CTR_TEST_CHECK(s_surprise.rewards && !s_surprise.destination, "which can hide the rewards alone");
	menu->rowSelected = 0;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_RIGHT);
	CTR_TEST_CHECK(s_surprise.rewards && s_surprise.destination, "or the portals too");
	menu->rowSelected = 1;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_RIGHT);
	CTR_TEST_CHECK(!s_surprise.rewards && s_surprise.destination, "or only them");
	s_racerReturns = 0;
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(!s_surpriseOpen && menu->rowSelected == 4 && s_racerReturns == 0, "Back returns to the row that opened it");
	menu->rowSelected = 7;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(s_secrets.destination && !s_secrets.rewards, "Start hides what was chosen");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &data.menuSubmitName && s_nameEntries == 1, "Start goes on to name entry");

	sdata->chaosSettings.durationSeconds = 25;
	menu->rowSelected = 0;
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(!sdata->chaosSettings.armed && sdata->chaosSettings.durationSeconds == 25, "turning Chaos off keeps its rules");
	AdventureFrame(menu, BTN_TRIANGLE);
	CTR_TEST_CHECK_EQ(s_racerReturns, 1, "Back returns to character selection");

	sdata->chaosSettings.armed = true;
	memset(sdata->chaosSettings.effects, 0, sizeof(sdata->chaosSettings.effects));
	sdata->chaosSettings.enabledCount = 0;
	menu = MM_AdventureOptions_Enter();
	sdata->ptrDesiredMenu = NULL;
	AdventureFrame(menu, 0);
	AdventureFrame(menu, BTN_CROSS);
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == NULL, "Chaos with no effect left cannot start");
}

int main(void)
{
	TestAdventureOptionsScreen();
	TestCompatibleEffectRows();
	TestIncompatibleSelectionCannotConfirm();
	TestTriggerLayoutAndIntervalRetention();
	TestEffectsCommitAndPageTransitions();
	TestRosterIsCountedOnEntry();
	TestConfirmRequiresAnEffect();
	TestLiveValuesAndInputKinds();
	TestResidentRestore();
	TestPauseEntryVisibility();
	TestReadOnlyPauseView();
	TestFilteredActiveEffects();
	TestChaosRaceShortcut();
	TestSessionSetup();
	TestPersonalDistributionSetup();
	TestAdventureDistributionSetup();
	TestAdventureHubRules();
	TestPlayerSelection();
	return CtrTest_Summary();
}
