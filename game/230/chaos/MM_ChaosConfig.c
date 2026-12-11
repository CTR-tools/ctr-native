#include <common.h>
#include <chaos/chaos_event.h>
#include <game/custom-characters/character_skins.h>
#include "MM_ChaosTestRace.h"
#include "../menu-helpers/MM_FullScreenMenu.c"

_Static_assert(LNG_EXPANDED_CHAOS_EFFECT_TILT_PANIC - LNG_EXPANDED_CHAOS_EFFECT_BASE + 1 == CHAOS_EFFECT_COUNT,
               "Chaos effect text IDs must match effect IDs");

// Shared settings: editable during creation/session setup, read-only from pause.
// Page changes draw immediately; leaving the screen happens after drawing.
static void MM_MenuProc_ChaosConfig(struct RectMenu *menu);

enum
{
	CHAOS_DURATION_MIN_SECONDS = 5,
	CHAOS_DURATION_MAX_SECONDS = 60,
	CHAOS_DURATION_STEP_SECONDS = 5,
	CHAOS_INTERVAL_MIN_SECONDS = 5,
	CHAOS_INTERVAL_MAX_SECONDS = 120,
	CHAOS_INTERVAL_STEP_SECONDS = 5,
	CHAOS_COOLDOWN_MAX_SECONDS = 120,
	CHAOS_COOLDOWN_STEP_SECONDS = 5,
};

static const int s_chaosTriggerNames[CHAOS_TRIGGER_COUNT] = {
	[CHAOS_TRIGGER_RANDOM] = LNG_EXPANDED_RANDOM,
	[CHAOS_TRIGGER_PICKUP] = LNG_EXPANDED_PICKUP,
	[CHAOS_TRIGGER_INTERVAL] = LNG_EXPANDED_INTERVAL,
	[CHAOS_TRIGGER_EXTERNAL] = LNG_EXPANDED_EXTERNAL,
};

static const int s_chaosDistributionNames[CHAOS_DISTRIBUTION_COUNT] = {
	[CHAOS_DISTRIBUTION_SHARED] = LNG_EXPANDED_CHAOS_SHARED,
	[CHAOS_DISTRIBUTION_PER_PLAYER] = LNG_EXPANDED_CHAOS_PER_PLAYER,
};

static bool Chaos_TriggerIsTimed(int trigger)
{
	return trigger == CHAOS_TRIGGER_RANDOM || trigger == CHAOS_TRIGGER_INTERVAL || trigger == CHAOS_TRIGGER_EXTERNAL;
}

static int Chaos_MenuPlayerCount(void)
{
	const struct GameTracker *tracker = sdata->gGT;
	const bool readOnly = sdata->chaosMenu.returnMenu != NULL;
	int players = readOnly ? tracker->numPlyrCurrGame : tracker->numPlyrNextGame;
	if (readOnly && (tracker->gameMode1 & (ADVENTURE_MODE | ADVENTURE_ARENA)) == (ADVENTURE_MODE | ADVENTURE_ARENA))
	{
		// The hub has one kart even when the saved Adventure races have two players.
		players = sdata->advMultiplayer.numPlayers;
	}
	return players < CHAOS_MAX_HUMAN_PLAYERS ? players : CHAOS_MAX_HUMAN_PLAYERS;
}

static bool Chaos_HasDistributionChoice(void)
{
	return Chaos_MenuPlayerCount() > 1;
}

static bool Chaos_SettingsArePersonal(void)
{
	return Chaos_HasDistributionChoice() &&
	       sdata->chaosSettings.distribution == CHAOS_DISTRIBUTION_PER_PLAYER;
}

static const struct FullScreenMenu_Row s_chaosSettings[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = CHAOS_DURATION_MIN_SECONDS, .max = CHAOS_DURATION_MAX_SECONDS,
		.step = CHAOS_DURATION_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_TRIGGER] = {
		.kind = FULLSCREEN_ROW_CHOICE, .numChoices = CHAOS_TRIGGER_COUNT, .choiceLabels = s_chaosTriggerNames},
	[CHAOS_SETTING_INTERVAL] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = CHAOS_INTERVAL_MIN_SECONDS, .max = CHAOS_INTERVAL_MAX_SECONDS,
		.step = CHAOS_INTERVAL_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_COOLDOWN] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = 0, .max = CHAOS_COOLDOWN_MAX_SECONDS,
		.step = CHAOS_COOLDOWN_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_DISTRIBUTION] = {
		.kind = FULLSCREEN_ROW_CHOICE, .numChoices = CHAOS_DISTRIBUTION_COUNT, .choiceLabels = s_chaosDistributionNames},
	[CHAOS_SETTING_PLAYERS] = {.kind = FULLSCREEN_ROW_ACTION},
	[CHAOS_SETTING_EFFECTS] = {.kind = FULLSCREEN_ROW_ACTION},
	[CHAOS_SETTING_CONFIRM] = {.kind = FULLSCREEN_ROW_ACTION},
};

static const int s_chaosSettingLabels[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = LNG_EXPANDED_DURATION,
	[CHAOS_SETTING_TRIGGER] = LNG_EXPANDED_TRIGGER,
	[CHAOS_SETTING_DISTRIBUTION] = LNG_EXPANDED_CHAOS_DISTRIBUTION,
	[CHAOS_SETTING_PLAYERS] = LNG_PLAYERS,
	[CHAOS_SETTING_INTERVAL] = LNG_EXPANDED_INTERVAL,
	[CHAOS_SETTING_COOLDOWN] = LNG_EXPANDED_CHAOS_COOLDOWN,
	[CHAOS_SETTING_EFFECTS] = LNG_EXPANDED_EFFECTS,
	[CHAOS_SETTING_CONFIRM] = LNG_EXPANDED_CONFIRM,
};

static const int s_chaosPageTitles[CHAOS_PAGE_COUNT] = {
	[CHAOS_PAGE_SETTINGS] = LNG_EXPANDED_CHAOS_SETUP_TITLE,
	[CHAOS_PAGE_EFFECTS] = LNG_EXPANDED_CHAOS_EFFECTS_TITLE,
	[CHAOS_PAGE_PLAYERS] = LNG_PLAYERS,
};

static const int s_chaosReadOnlyPageTitles[CHAOS_PAGE_COUNT] = {
	[CHAOS_PAGE_SETTINGS] = LNG_EXPANDED_CHAOS_RULES,
	[CHAOS_PAGE_EFFECTS] = LNG_EXPANDED_ACTIVE_EFFECTS,
	[CHAOS_PAGE_PLAYERS] = LNG_PLAYERS,
};

static void Chaos_BuildSettingRows(void)
{
	struct ChaosMenuState *state = &sdata->chaosMenu;
	const struct ChaosSettings *settings = &sdata->chaosSettings;
	state->numSettings = 0;

	for (int setting = 0; setting < CHAOS_SETTING_COUNT; setting++)
	{
		if ((setting == CHAOS_SETTING_DISTRIBUTION || setting == CHAOS_SETTING_PLAYERS) && !Chaos_HasDistributionChoice())
		{
			continue;
		}
		if (setting == CHAOS_SETTING_CONFIRM && state->returnMenu != NULL)
		{
			continue;
		}
		if (setting == CHAOS_SETTING_INTERVAL && !Chaos_TriggerIsTimed(settings->trigger))
		{
			continue;
		}
		if (setting == CHAOS_SETTING_EFFECTS)
		{
			state->effectsRow = state->numSettings;
		}
		if (setting == CHAOS_SETTING_PLAYERS)
		{
			state->playersRow = state->numSettings;
		}
		state->visibleSettings[state->numSettings++] = (enum ChaosSetting)setting;
	}
}

// Where each editable setting is stored. The rows work on ints; these read and write the
// field with its stored width.
#define CHAOS_FIELD(member) {offsetof(struct ChaosSettings, member), sizeof(((struct ChaosSettings *)0)->member)}

static const struct
{
	size_t offset;
	size_t size;
} s_chaosFields[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = CHAOS_FIELD(durationSeconds),
	[CHAOS_SETTING_TRIGGER] = CHAOS_FIELD(trigger),
	[CHAOS_SETTING_INTERVAL] = CHAOS_FIELD(triggerIntervalSeconds),
	[CHAOS_SETTING_COOLDOWN] = CHAOS_FIELD(cooldownSeconds),
	[CHAOS_SETTING_DISTRIBUTION] = CHAOS_FIELD(distribution),
};

static int Chaos_SettingValue(enum ChaosSetting setting)
{
	const void *field = (const u8 *)&sdata->chaosSettings + s_chaosFields[setting].offset;

	switch (s_chaosFields[setting].size)
	{
	case sizeof(u8):
		return *(const u8 *)field;
	case sizeof(u16):
		return *(const u16 *)field;
	default:
		return 0;
	}
}

// Shared row operations work on ints; commit only the changed field with its stored type.
static struct FullScreenMenu_Row Chaos_SettingSpec(enum ChaosSetting setting)
{
	struct FullScreenMenu_Row spec = s_chaosSettings[setting];
	// External is the final choice and has no personal provider yet.
	if (setting == CHAOS_SETTING_TRIGGER && Chaos_SettingsArePersonal())
	{
		spec.numChoices = CHAOS_TRIGGER_EXTERNAL;
	}
	return spec;
}

static void Chaos_CommitSetting(enum ChaosSetting setting, int value)
{
	struct ChaosSettings *settings = &sdata->chaosSettings;
	const bool wasTimed = Chaos_TriggerIsTimed(settings->trigger);
	void *field = (u8 *)settings + s_chaosFields[setting].offset;

	if (s_chaosFields[setting].size == sizeof(u8))
	{
		*(u8 *)field = (u8)value;
	}
	else
	{
		*(u16 *)field = (u16)value;
	}

	// A personal setup cannot keep the external trigger, which has no personal provider yet.
	if (setting == CHAOS_SETTING_DISTRIBUTION && Chaos_SettingsArePersonal() && settings->trigger == CHAOS_TRIGGER_EXTERNAL)
	{
		settings->trigger = CHAOS_TRIGGER_INTERVAL;
	}

	// The interval row only exists for the timed triggers.
	if (wasTimed != Chaos_TriggerIsTimed(settings->trigger))
	{
		Chaos_BuildSettingRows();
	}
}

// What the confirm button does to a setting.
static void Chaos_ActivateSetting(enum ChaosSetting setting)
{
	const struct FullScreenMenu_Row spec = Chaos_SettingSpec(setting);
	int value = Chaos_SettingValue(setting);

	if (FullScreenMenu_RowChange(&spec, &value, 1))
	{
		Chaos_CommitSetting(setting, value);
	}
}

// What the directions do to a setting.
static void Chaos_AdjustSetting(enum ChaosSetting setting, u32 tapped, u32 held)
{
	const struct FullScreenMenu_Row spec = Chaos_SettingSpec(setting);
	int value = Chaos_SettingValue(setting);

	if (FullScreenMenu_RowAdjust(&spec, &value, tapped, held))
	{
		Chaos_CommitSetting(setting, value);
	}
}

static int Chaos_MenuGameMode(void)
{
	const int mode = sdata->gGT->gameMode1;
	// An Adventure file spans every event type, not just the current hub/race.
	return (mode & ADVENTURE_MODE) != 0 ? ADVENTURE_MODE : mode & ~MAIN_MENU;
}

static void Chaos_CountEventRacers(void)
{
	const int players = Chaos_MenuPlayerCount();
	sdata->chaosMenu.bots = LOAD_PredictRaceFieldSize(Chaos_MenuGameMode(), sdata->gGT->cup.cupID, players) - players;
	sdata->chaosMenu.characters = CustomCharacter_RosterCount();
}

static void Chaos_OnEnter(struct RectMenu *returnMenu, bool sessionSetup)
{
	if (returnMenu == NULL && sdata->gGT->numPlyrNextGame == 1)
	{
		sdata->chaosSettings.distribution = CHAOS_DISTRIBUTION_SHARED;
		sdata->chaosSettings.disabledPlayers[0] = false;
	}
	sdata->chaosMenu = (struct ChaosMenuState){
		.menu = {
			.stringIndexTitle = RECTMENU_STRING_NONE,
			.state = EXECUTE_FUNCPTR | DISABLE_INPUT_ALLOW_FUNCPTRS,
			.funcPtr = MM_MenuProc_ChaosConfig,
		},
		.page = CHAOS_PAGE_SETTINGS,
		.returnMenu = returnMenu,
		.sessionSetup = sessionSetup,
	};
	FullScreenMenu_SetShadedFrame(returnMenu == NULL);
	Chaos_BuildSettingRows();
	Chaos_CountEventRacers();
}

static bool Chaos_EffectIsAvailable(ChaosEffectId effect)
{
	return ChaosEvent_EffectFits(effect, Chaos_MenuGameMode(), Chaos_MenuPlayerCount(),
	                             sdata->chaosMenu.bots, sdata->chaosMenu.characters);
}

static bool Chaos_CanConfirm(void)
{
	if (Chaos_HasDistributionChoice())
	{
		bool anyEnabled = false;
		for (int player = 0; player < Chaos_MenuPlayerCount(); player++)
		{
			anyEnabled |= !sdata->chaosSettings.disabledPlayers[player];
		}
		if (!anyEnabled)
		{
			return false;
		}
	}
	if (Chaos_SettingsArePersonal() && sdata->chaosSettings.trigger == CHAOS_TRIGGER_EXTERNAL)
	{
		return false;
	}
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		if (sdata->chaosSettings.effects[id] && Chaos_EffectIsAvailable((ChaosEffectId)id))
		{
			return true;
		}
	}
	return false;
}

void MM_ChaosConfig_OnEnter(void)
{
	Chaos_OnEnter(NULL, false);
}

void MM_ChaosConfig_OpenSession(void)
{
	Chaos_OnEnter(NULL, true);
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->chaosMenu.menu;
}

void MM_ChaosConfig_OpenReadOnly(struct RectMenu *returnMenu)
{
	Chaos_OnEnter(returnMenu, false);
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->chaosMenu.menu;
}

static bool Chaos_EffectRowIsVisible(ChaosEffectId effect)
{
	return Chaos_EffectIsAvailable(effect) &&
	       (sdata->chaosMenu.returnMenu == NULL || sdata->chaosSettings.effects[effect]);
}

// The effects the page lists, in order. Returns how many there are.
static int Chaos_VisibleEffects(ChaosEffectId effects[CHAOS_EFFECT_COUNT])
{
	int count = 0;

	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		if (Chaos_EffectRowIsVisible((ChaosEffectId)id))
		{
			effects[count++] = (ChaosEffectId)id;
		}
	}

	return count;
}

static ChaosEffectId Chaos_EffectForRow(int row)
{
	ChaosEffectId effects[CHAOS_EFFECT_COUNT];
	const int count = Chaos_VisibleEffects(effects);

	return row >= 0 && row < count ? effects[row] : CHAOS_EFFECT_NONE;
}

// The Players and Effects pages list one on/off entry per row; their values live in an array
// and a bit mask, so they are read and written through these two.
static const struct FullScreenMenu_Row s_chaosToggleRow = {.kind = FULLSCREEN_ROW_TOGGLE};

static int Chaos_ListValue(enum ChaosPage page, int row)
{
	const struct ChaosSettings *settings = &sdata->chaosSettings;

	if (page == CHAOS_PAGE_PLAYERS)
	{
		return !settings->disabledPlayers[row];
	}

	return ChaosEffect_IsEnabled(settings->effects, Chaos_EffectForRow(row));
}

static void Chaos_CommitListValue(enum ChaosPage page, int row, int value)
{
	struct ChaosSettings *settings = &sdata->chaosSettings;

	if (page == CHAOS_PAGE_PLAYERS)
	{
		settings->disabledPlayers[row] = value == 0;
		return;
	}

	const ChaosEffectId effect = Chaos_EffectForRow(row);

	if ((value != 0) != ChaosEffect_IsEnabled(settings->effects, effect))
	{
		ChaosEffect_Toggle(settings->effects, &settings->enabledCount, effect);
	}
}

static void Chaos_ToggleListEntry(enum ChaosPage page, int row)
{
	int value = Chaos_ListValue(page, row);

	if (FullScreenMenu_RowChange(&s_chaosToggleRow, &value, 1))
	{
		Chaos_CommitListValue(page, row, value);
	}
}

static void Chaos_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)context;
	(void)selected;
	if (sdata->chaosMenu.page == CHAOS_PAGE_PLAYERS)
	{
		FullScreenMenu_DrawRowLabel(LANG_GetString(LNG_PLAYER_1 + row), y, ot);
		FullScreenMenu_DrawRowValue(&s_chaosToggleRow, Chaos_ListValue(CHAOS_PAGE_PLAYERS, row), y, ot);
	}
	else if (sdata->chaosMenu.page == CHAOS_PAGE_EFFECTS)
	{
		const ChaosEffectId effect = Chaos_EffectForRow(row);
		FullScreenMenu_DrawRowLabel(LANG_GetString(LNG_EXPANDED_CHAOS_EFFECT_BASE + effect), y, ot);
		if (sdata->chaosMenu.returnMenu == NULL)
		{
			FullScreenMenu_DrawRowValue(&s_chaosToggleRow, Chaos_ListValue(CHAOS_PAGE_EFFECTS, row), y, ot);
		}
	}
	else
	{
		const enum ChaosSetting setting = sdata->chaosMenu.visibleSettings[row];
		const char *label = LANG_GetString(setting == CHAOS_SETTING_EFFECTS && sdata->chaosMenu.returnMenu != NULL
		                                       ? LNG_EXPANDED_ACTIVE_EFFECTS : s_chaosSettingLabels[setting]);
		FullScreenMenu_DrawRowLabelEnabled(label, setting != CHAOS_SETTING_CONFIRM || Chaos_CanConfirm(), y, ot);
		FullScreenMenu_DrawRowValue(&s_chaosSettings[setting], Chaos_SettingValue(setting), y, ot);
	}
}

static int Chaos_PageRowCount(const struct ChaosMenuState *state)
{
	if (state->page == CHAOS_PAGE_PLAYERS)
	{
		return Chaos_MenuPlayerCount();
	}
	if (state->page == CHAOS_PAGE_SETTINGS)
	{
		return state->numSettings;
	}
	ChaosEffectId effects[CHAOS_EFFECT_COUNT];

	return Chaos_VisibleEffects(effects);
}

// What Confirm does on the selected row: flip a list entry, open a page, finish the setup or
// move a setting on to its next value.
static void Chaos_ActivateRow(struct ChaosMenuState *state, s16 *selected, bool *finish)
{
	if (state->page != CHAOS_PAGE_SETTINGS)
	{
		Chaos_ToggleListEntry(state->page, *selected);
		return;
	}

	const enum ChaosSetting setting = state->visibleSettings[*selected];
	switch (setting)
	{
	case CHAOS_SETTING_PLAYERS:
		state->page = CHAOS_PAGE_PLAYERS;
		*selected = 0;
		break;
	case CHAOS_SETTING_EFFECTS:
		state->page = CHAOS_PAGE_EFFECTS;
		*selected = 0;
		break;
	case CHAOS_SETTING_CONFIRM:
		*finish = true;
		break;
	case CHAOS_SETTING_DURATION:
	case CHAOS_SETTING_DISTRIBUTION:
	case CHAOS_SETTING_TRIGGER:
	case CHAOS_SETTING_INTERVAL:
	case CHAOS_SETTING_COOLDOWN:
		Chaos_ActivateSetting(setting);
		break;
	case CHAOS_SETTING_COUNT:
		break;
	}
}

// Back returns from a list page to the row that opened it. Reports whether it leaves the menu.
static bool Chaos_Back(struct ChaosMenuState *state, s16 *selected)
{
	if (state->page == CHAOS_PAGE_SETTINGS)
	{
		return true;
	}

	*selected = state->page == CHAOS_PAGE_PLAYERS ? state->playersRow : state->effectsRow;
	state->page = CHAOS_PAGE_SETTINGS;

	return false;
}

static void MM_MenuProc_ChaosConfig(struct RectMenu *menu)
{
	struct GameTracker *gGT = sdata->gGT;
	uint32_t *ot = gGT->backBuffer->otMem.uiOT;
	struct ChaosMenuState *state = &sdata->chaosMenu;
	const bool readOnly = state->returnMenu != NULL;
	// From pause, any player's buttons drive the viewer.
	struct GamepadBuffer anyPlayer = {.buttonsTapped = sdata->AnyPlayerTap, .buttonsHeldCurrFrame = sdata->AnyPlayerHold};
	struct GamepadBuffer *pad = readOnly ? &anyPlayer : &sdata->gGamepads->gamepad[0];
	s16 selected = menu->rowSelected;
	bool leave = false;
	bool finish = false;
	ChaosEffectId testEffect = CHAOS_EFFECT_NONE;

	FullScreenMenu_NavScroll(pad, &state->scroll[state->page], &selected, Chaos_PageRowCount(state));
	if (!readOnly && !state->sessionSetup && state->page == CHAOS_PAGE_EFFECTS && g_config.chaosQuickRace &&
	    (pad->buttonsTapped & BTN_START) != 0)
	{
		testEffect = Chaos_EffectForRow(selected);
	}
	if (!readOnly && state->page == CHAOS_PAGE_SETTINGS)
	{
		Chaos_AdjustSetting(state->visibleSettings[selected], (u32)pad->buttonsTapped, (u32)pad->buttonsHeldCurrFrame);
	}

	const bool effectsAction = state->page == CHAOS_PAGE_SETTINGS && state->visibleSettings[selected] == CHAOS_SETTING_EFFECTS;
	const bool playersAction = state->page == CHAOS_PAGE_SETTINGS && state->visibleSettings[selected] == CHAOS_SETTING_PLAYERS;
	const bool confirmDisabled = state->page == CHAOS_PAGE_SETTINGS &&
	                             state->visibleSettings[selected] == CHAOS_SETTING_CONFIRM && !Chaos_CanConfirm();
	// Left and Right also flip the entries of the Players and Effects pages.
	const bool sideToggle = !readOnly && (state->page == CHAOS_PAGE_PLAYERS || state->page == CHAOS_PAGE_EFFECTS) &&
	                        (pad->buttonsTapped & (BTN_LEFT | BTN_RIGHT)) != 0;
	if (sideToggle || ((pad->buttonsTapped & (BTN_CROSS | BTN_CIRCLE)) != 0 && (!readOnly || effectsAction || playersAction) && !confirmDisabled))
	{
		FullScreenMenu_PlayChoiceSound((u32)pad->buttonsTapped);
		Chaos_ActivateRow(state, &selected, &finish);
	}

	if ((pad->buttonsTapped & BTN_TRIANGLE) != 0)
	{
		OtherFX_Play(2, 1);
		leave = Chaos_Back(state, &selected);
	}
	if (readOnly && (pad->buttonsTapped & (BTN_START | BTN_SQUARE_one)) != 0)
	{
		OtherFX_Play(2, 1);
		leave = true;
	}

	struct FullScreenMenu_Scroll *scroll = &state->scroll[state->page];
	const int numRows = Chaos_PageRowCount(state);
	FullScreenMenu_FollowScroll(scroll, &selected, numRows);
	menu->rowSelected = selected;
	const char *title = LANG_GetString(readOnly ? s_chaosReadOnlyPageTitles[state->page] : s_chaosPageTitles[state->page]);
	FullScreenMenu_DrawScreen(title, 0, scroll, numRows, selected,
	                          Chaos_DrawRow, NULL, gGT, ot);

	if (testEffect != CHAOS_EFFECT_NONE)
	{
		MM_ChaosTestRace_Start(testEffect);
	}
	else if (finish)
	{
		if (state->sessionSetup)
		{
			MM_ChaosSession_FinishSetup(true);
		}
		else
		{
			MM_NewLoad_FinishChaosSetup();
		}
	}
	else if (leave)
	{
		if (readOnly)
		{
			RECTMENU_ClearInput();
			sdata->ptrDesiredMenu = state->returnMenu;
		}
		else if (state->sessionSetup)
		{
			MM_ChaosSession_FinishSetup(false);
		}
		else
		{
			MM_NewLoad_ReturnFromChaosSetup();
		}
	}
}
