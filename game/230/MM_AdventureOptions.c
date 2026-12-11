#include <common.h>
#include "menu-helpers/MM_FullScreenMenu.c"

// The screen between character selection and name entry, where a new Adventure is set up.
// Leaving it forwards starts the Adventure; leaving it back returns to the racers.

enum AdventureOption
{
	ADV_OPTION_CHAOS,
	ADV_OPTION_CHAOS_SETUP,
	ADV_OPTION_RANDOMIZE,
	ADV_OPTION_CUSTOMIZE,
	ADV_OPTION_LOAD_CONFIGURATION,
	ADV_OPTION_SAVE_CONFIGURATION,
	ADV_OPTION_START,
	ADV_OPTION_COUNT,
};

static const int s_adventureOptionLabels[ADV_OPTION_COUNT] = {
	[ADV_OPTION_CHAOS] = LNG_EXPANDED_CHAOS,
	[ADV_OPTION_CHAOS_SETUP] = LNG_EXPANDED_CHAOS_SETUP_TITLE,
	[ADV_OPTION_RANDOMIZE] = LNG_EXPANDED_ADVENTURE_RANDOMIZE,
	[ADV_OPTION_CUSTOMIZE] = LNG_EXPANDED_ADVENTURE_CUSTOMIZE,
	[ADV_OPTION_LOAD_CONFIGURATION] = LNG_EXPANDED_ADVENTURE_LOAD_CONFIGURATION,
	[ADV_OPTION_SAVE_CONFIGURATION] = LNG_EXPANDED_ADVENTURE_SAVE_CONFIGURATION,
	[ADV_OPTION_START] = LNG_EXPANDED_ADVENTURE_START,
};

// The rows on screen, in order: Chaos Setup only shows while Chaos is on.
static int AdventureOptions_Rows(enum AdventureOption rows[ADV_OPTION_COUNT])
{
	int count = 0;
	for (int option = 0; option < ADV_OPTION_COUNT; option++)
	{
		if (option != ADV_OPTION_CHAOS_SETUP || sdata->chaosSettings.armed)
		{
			rows[count++] = (enum AdventureOption)option;
		}
	}
	return count;
}

static bool AdventureOptions_Enabled(enum AdventureOption option)
{
	switch (option)
	{
	case ADV_OPTION_CHAOS:
	case ADV_OPTION_CHAOS_SETUP:
		return true;
	case ADV_OPTION_START:
		return !sdata->chaosSettings.armed || MM_ChaosConfig_CanConfirm();
	case ADV_OPTION_RANDOMIZE:
	case ADV_OPTION_CUSTOMIZE:
	case ADV_OPTION_LOAD_CONFIGURATION:
	case ADV_OPTION_SAVE_CONFIGURATION:
	case ADV_OPTION_COUNT:
		break;
	}
	// Not offered yet.
	return false;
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
}

static void AdventureOptions_Activate(enum AdventureOption option, u32 tapped)
{
	if (option == ADV_OPTION_CHAOS && FullScreenMenu_ChoiceDirection(tapped) != 0)
	{
		// The rules chosen in Chaos Setup stay while Chaos is off.
		sdata->chaosSettings.armed = !sdata->chaosSettings.armed;
		FullScreenMenu_PlayChoiceSound(tapped);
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
	else if (option == ADV_OPTION_START)
	{
		RECTMENU_ClearInput();
		SubmitName_RestoreName(0);
		sdata->ptrDesiredMenu = &data.menuSubmitName;
	}
}

static void MM_MenuProc_AdventureOptions(struct RectMenu *menu)
{
	static struct FullScreenMenu_Scroll scroll;
	struct GameTracker *gGT = sdata->gGT;
	const struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	const u32 tapped = (u32)pad->buttonsTapped;
	enum AdventureOption rows[ADV_OPTION_COUNT];
	int numRows = AdventureOptions_Rows(rows);
	s16 selected = menu->rowSelected;

	FullScreenMenu_NavScroll(&sdata->gGamepads->gamepad[0], &scroll, &selected, numRows);
	if (FullScreenMenu_Back(tapped))
	{
		MM_NewLoad_ReopenCharacterSelect();
	}
	else
	{
		AdventureOptions_Activate(rows[selected], tapped);
	}

	// Toggling Chaos adds or removes the row below it.
	numRows = AdventureOptions_Rows(rows);
	FullScreenMenu_FollowScroll(&scroll, &selected, numRows);
	menu->rowSelected = selected;
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_ADVENTURE_OPTIONS), 0, &scroll, numRows, selected, AdventureOptions_DrawRow, rows, gGT,
	                          gGT->backBuffer->otMem.uiOT);
}

struct RectMenu *MM_AdventureOptions_Enter(void)
{
	// Chaos Setup's rows decide whether its rules can start an Adventure.
	MM_ChaosConfig_OnEnter();
	FullScreenMenu_SetShadedFrame(true);
	sdata->adventureOptionsMenu = (struct RectMenu){
		.stringIndexTitle = RECTMENU_STRING_NONE,
		.state = EXECUTE_FUNCPTR | DISABLE_INPUT_ALLOW_FUNCPTRS,
		.funcPtr = MM_MenuProc_AdventureOptions,
	};
	enum AdventureOption rows[ADV_OPTION_COUNT];
	sdata->adventureOptionsMenu.rowSelected = (s16)(AdventureOptions_Rows(rows) - 1);
	return &sdata->adventureOptionsMenu;
}

void MM_AdventureOptions_Resume(void)
{
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->adventureOptionsMenu;
}
