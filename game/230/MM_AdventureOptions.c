#include <common.h>
#include "menu-helpers/MM_ContentMenu.c"

#include <game/adventure-rules/AdventureSession.h>

// The screen between character selection and name entry, where a new Adventure is set up.
// Leaving it forwards starts the Adventure; leaving it back returns to the racers.

enum AdventureOption
{
	ADV_OPTION_CHAOS,
	ADV_OPTION_CHAOS_SETUP,
	ADV_OPTION_RANDOMIZE,
	ADV_OPTION_CUSTOMIZE,
	ADV_OPTION_SURPRISE,
	ADV_OPTION_LOAD_CONFIGURATION,
	ADV_OPTION_SAVE_CONFIGURATION,
	ADV_OPTION_START,
	// Surprise Mode's page
	ADV_OPTION_SURPRISE_PORTALS,
	ADV_OPTION_SURPRISE_REWARDS,
	ADV_OPTION_COUNT,
};

static const int s_adventureOptionLabels[ADV_OPTION_COUNT] = {
	[ADV_OPTION_CHAOS] = LNG_EXPANDED_CHAOS,
	[ADV_OPTION_CHAOS_SETUP] = LNG_EXPANDED_CHAOS_SETUP_TITLE,
	[ADV_OPTION_RANDOMIZE] = LNG_EXPANDED_ADVENTURE_RANDOMIZE,
	[ADV_OPTION_CUSTOMIZE] = LNG_EXPANDED_ADVENTURE_CUSTOMIZE,
	[ADV_OPTION_SURPRISE] = LNG_EXPANDED_ADVENTURE_SURPRISE,
	[ADV_OPTION_LOAD_CONFIGURATION] = LNG_EXPANDED_ADVENTURE_LOAD_CONFIGURATION,
	[ADV_OPTION_SAVE_CONFIGURATION] = LNG_EXPANDED_ADVENTURE_SAVE_CONFIGURATION,
	[ADV_OPTION_START] = LNG_EXPANDED_ADVENTURE_START,
	[ADV_OPTION_SURPRISE_PORTALS] = LNG_EXPANDED_ADVENTURE_PORTALS,
	[ADV_OPTION_SURPRISE_REWARDS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REWARDS,
};

// What the last action led to, empty for nothing to say.
static char s_notice[CONTENT_MENU_NOTICE_BYTES];

// What the new Adventure hides, kept for the next visit, and whether the page to choose it is open.
static struct AdventureSecrets s_surprise;
static bool s_surpriseOpen;

// The rows on screen, in order: Chaos Setup only shows while Chaos is on.
static int AdventureOptions_Rows(enum AdventureOption rows[ADV_OPTION_COUNT])
{
	int count = 0;
	for (int option = 0; option < ADV_OPTION_COUNT; option++)
	{
		const bool surprise = option == ADV_OPTION_SURPRISE_PORTALS || option == ADV_OPTION_SURPRISE_REWARDS;
		if (surprise == s_surpriseOpen && (option != ADV_OPTION_CHAOS_SETUP || sdata->chaosSettings.armed))
		{
			rows[count++] = (enum AdventureOption)option;
		}
	}
	return count;
}

static bool AdventureOptions_Enabled(enum AdventureOption option)
{
	if (option == ADV_OPTION_START)
	{
		return !sdata->chaosSettings.armed || MM_ChaosConfig_CanConfirm();
	}
	// The original campaign holds no surprises.
	return option != ADV_OPTION_SURPRISE || AdventureSession_IsCustom();
}

static void AdventureOptions_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const enum AdventureOption *rows = context;
	(void)selected;
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(s_adventureOptionLabels[rows[row]]), AdventureOptions_Enabled(rows[row]), y, ot);
	if (rows[row] == ADV_OPTION_CHAOS)
	{
		FullScreenMenu_DrawOnOff(sdata->chaosSettings.armed, y, ot);
	}
	else if (rows[row] == ADV_OPTION_SURPRISE_PORTALS)
	{
		FullScreenMenu_DrawOnOff(s_surprise.destination, y, ot);
	}
	else if (rows[row] == ADV_OPTION_SURPRISE_REWARDS)
	{
		FullScreenMenu_DrawOnOff(s_surprise.rewards, y, ot);
	}
	else if (rows[row] == ADV_OPTION_LOAD_CONFIGURATION && AdventureSession_IsCustom())
	{
		FullScreenMenu_DrawValueText(LANG_GetString(LNG_EXPANDED_ADVENTURE_CONFIGURATION_CUSTOM), y, ot);
	}
}

void MM_AdventureOptions_Notify(int text)
{
	ContentText_Copy(s_notice, sizeof(s_notice), LANG_GetString(text));
}

static void AdventureOptions_ShowSurprise(struct RectMenu *menu, bool open)
{
	s_surpriseOpen = open;
	menu->rowSelected = 0;
	enum AdventureOption rows[ADV_OPTION_COUNT];
	const int count = AdventureOptions_Rows(rows);
	for (int row = 0; row < count; row++)
	{
		if (rows[row] == ADV_OPTION_SURPRISE)
		{
			menu->rowSelected = (s16)row;
		}
	}
}

static void AdventureOptions_Activate(struct RectMenu *menu, enum AdventureOption option, u32 tapped)
{
	if (option == ADV_OPTION_CHAOS && FullScreenMenu_ChoiceDirection(tapped) != 0)
	{
		// The rules chosen in Chaos Setup stay while Chaos is off.
		sdata->chaosSettings.armed = !sdata->chaosSettings.armed;
		FullScreenMenu_PlayChoiceSound(tapped);
		return;
	}
	if (option == ADV_OPTION_SURPRISE_PORTALS || option == ADV_OPTION_SURPRISE_REWARDS)
	{
		if (FullScreenMenu_ChoiceDirection(tapped) != 0)
		{
			bool *hidden = option == ADV_OPTION_SURPRISE_PORTALS ? &s_surprise.destination : &s_surprise.rewards;
			*hidden = !*hidden;
			FullScreenMenu_PlayChoiceSound(tapped);
		}
		return;
	}
	if (!FullScreenMenu_Confirm(tapped))
	{
		return;
	}
	if (option == ADV_OPTION_CHAOS_SETUP)
	{
		MM_ChaosConfig_OnEnter();
		RECTMENU_ClearInput();
		sdata->ptrDesiredMenu = &sdata->chaosMenu.menu;
	}
	else if (option == ADV_OPTION_RANDOMIZE)
	{
		RECTMENU_ClearInput();
		sdata->ptrDesiredMenu = MM_AdventureRandomize_Enter();
	}
	else if (option == ADV_OPTION_CUSTOMIZE)
	{
		RECTMENU_ClearInput();
		sdata->ptrDesiredMenu = MM_AdventureCustomize_Enter();
	}
	else if (option == ADV_OPTION_LOAD_CONFIGURATION)
	{
		sdata->ptrDesiredMenu = MM_AdventureLibrary_Load(menu);
	}
	else if (option == ADV_OPTION_SAVE_CONFIGURATION)
	{
		sdata->ptrDesiredMenu = MM_AdventureLibrary_Save(menu);
	}
	else if (option == ADV_OPTION_SURPRISE)
	{
		AdventureOptions_ShowSurprise(menu, true);
	}
	else if (option == ADV_OPTION_START)
	{
		if (AdventureSession_IsCustom())
		{
			AdventureSession_HidePortals(s_surprise);
		}
		RECTMENU_ClearInput();
		SubmitName_RestoreName(0);
		sdata->ptrDesiredMenu = &data.menuSubmitName;
	}
}

static void AdventureOptions_Input(struct RectMenu *menu, struct FullScreenMenu_Scroll *scroll)
{
	struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	const u32 tapped = (u32)pad->buttonsTapped;
	enum AdventureOption rows[ADV_OPTION_COUNT];
	const int numRows = AdventureOptions_Rows(rows);

	if (tapped != 0)
	{
		s_notice[0] = '\0';
	}
	FullScreenMenu_NavScroll(pad, scroll, &menu->rowSelected, numRows);
	if (!FullScreenMenu_Back(tapped))
	{
		AdventureOptions_Activate(menu, rows[menu->rowSelected], tapped);
	}
	else if (s_surpriseOpen)
	{
		AdventureOptions_ShowSurprise(menu, false);
	}
	else
	{
		MM_NewLoad_ReopenCharacterSelect();
	}
}

static void MM_MenuProc_AdventureOptions(struct RectMenu *menu)
{
	static struct FullScreenMenu_Scroll scroll;
	struct GameTracker *gGT = sdata->gGT;

	AdventureOptions_Input(menu, &scroll);

	// Toggling Chaos adds or removes the row below it.
	enum AdventureOption rows[ADV_OPTION_COUNT];
	const int numRows = AdventureOptions_Rows(rows);
	FullScreenMenu_FollowScroll(&scroll, &menu->rowSelected, numRows);
	if (s_notice[0] != '\0')
	{
		ContentMenu_DrawNotice(s_notice, gGT->backBuffer->otMem.uiOT);
	}
	const int title = s_surpriseOpen ? LNG_EXPANDED_ADVENTURE_SURPRISE : LNG_EXPANDED_ADVENTURE_OPTIONS;
	FullScreenMenu_DrawScreen(LANG_GetString(title), 0, &scroll, numRows, menu->rowSelected, AdventureOptions_DrawRow, rows,
	                          gGT, gGT->backBuffer->otMem.uiOT);
}

struct RectMenu *MM_AdventureOptions_Enter(void)
{
	// Chaos Setup's rows decide whether its rules can start an Adventure.
	MM_ChaosConfig_OnEnter();
	FullScreenMenu_SetShadedFrame(true);
	s_notice[0] = '\0';
	s_surpriseOpen = false;
	sdata->adventureOptionsMenu = FullScreenMenu_Create(MM_MenuProc_AdventureOptions);
	enum AdventureOption rows[ADV_OPTION_COUNT];
	sdata->adventureOptionsMenu.rowSelected = (s16)(AdventureOptions_Rows(rows) - 1);
	return &sdata->adventureOptionsMenu;
}

void MM_AdventureOptions_Resume(void)
{
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->adventureOptionsMenu;
}
