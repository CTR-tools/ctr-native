#include <common.h>
#include "menu-helpers/MM_FullScreenMenu.c"

#include <game/adventure-rules/AdventureRulesFiles.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/native_folder_dialog.h>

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
};

// The file dialog being waited on, and what the last one led to (0 for nothing to say).
static enum AdventureOption s_pendingFile = ADV_OPTION_COUNT;
static int s_notice;

// Whether the new Adventure hides what its portals hold, kept for the next visit.
static bool s_surprise;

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
	case ADV_OPTION_RANDOMIZE:
	case ADV_OPTION_LOAD_CONFIGURATION:
	case ADV_OPTION_SAVE_CONFIGURATION:
		return true;
	case ADV_OPTION_START:
		return !sdata->chaosSettings.armed || MM_ChaosConfig_CanConfirm();
	case ADV_OPTION_SURPRISE:
		// The original campaign holds no surprises.
		return AdventureSession_IsCustom();
	case ADV_OPTION_CUSTOMIZE:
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
	else if (rows[row] == ADV_OPTION_SURPRISE && AdventureSession_IsCustom())
	{
		FullScreenMenu_DrawOnOff(s_surprise, y, ot);
	}
	else if (rows[row] == ADV_OPTION_LOAD_CONFIGURATION && AdventureSession_IsCustom())
	{
		FullScreenMenu_DrawValueText(LANG_GetString(LNG_EXPANDED_ADVENTURE_CONFIGURATION_CUSTOM), y, ot);
	}
}

static void AdventureOptions_OpenFile(enum AdventureOption option)
{
	const int opened = option == ADV_OPTION_LOAD_CONFIGURATION ? NativeFileDialog_OpenAdventureRules() : NativeFileDialog_SaveAdventureRules();
	if (opened)
	{
		s_pendingFile = option;
	}
	else
	{
		s_notice = LNG_EXPANDED_ADVENTURE_DIALOG_FAILED;
	}
}

static int AdventureOptions_UseFile(enum AdventureOption option, const char *path)
{
	if (option == ADV_OPTION_SAVE_CONFIGURATION)
	{
		return AdventureRulesFiles_Export(path) ? LNG_EXPANDED_ADVENTURE_CONFIGURATION_SAVED : LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED;
	}
	static const int loads[] = {
	    [ADV_RULES_IMPORTED] = LNG_EXPANDED_ADVENTURE_CONFIGURATION_LOADED,
	    [ADV_RULES_IMPORT_UNREADABLE] = LNG_EXPANDED_ADVENTURE_RULES_UNUSABLE,
	    [ADV_RULES_IMPORT_BLOCKED] = LNG_EXPANDED_ADVENTURE_CONFIGURATION_BLOCKED,
	};
	return loads[AdventureRulesFiles_Import(path)];
}

// Cancelling a dialog leaves the screen as it was.
static void AdventureOptions_PollFile(void)
{
	const enum NativeFolderDialogResult result = NativeFolderDialog_Result();
	if (result == NATIVE_FOLDER_DIALOG_PENDING)
	{
		return;
	}
	if (result == NATIVE_FOLDER_DIALOG_SELECTED)
	{
		s_notice = AdventureOptions_UseFile(s_pendingFile, NativeFolderDialog_Path());
	}
	else if (result == NATIVE_FOLDER_DIALOG_ERROR)
	{
		s_notice = LNG_EXPANDED_ADVENTURE_DIALOG_FAILED;
	}
	s_pendingFile = ADV_OPTION_COUNT;
	// The keys that answered the dialog are not for the menu.
	RECTMENU_ClearInput();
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
	if (option == ADV_OPTION_SURPRISE && AdventureSession_IsCustom() && FullScreenMenu_ChoiceDirection(tapped) != 0)
	{
		s_surprise = !s_surprise;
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
	else if (option == ADV_OPTION_RANDOMIZE)
	{
		RECTMENU_ClearInput();
		sdata->ptrDesiredMenu = MM_AdventureRandomize_Enter();
	}
	else if (option == ADV_OPTION_START)
	{
		AdventureSession_HidePads(s_surprise && AdventureSession_IsCustom());
		RECTMENU_ClearInput();
		SubmitName_RestoreName(0);
		sdata->ptrDesiredMenu = &data.menuSubmitName;
	}
	else
	{
		AdventureOptions_OpenFile(option);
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
		s_notice = 0;
	}
	FullScreenMenu_NavScroll(pad, scroll, &menu->rowSelected, numRows);
	if (FullScreenMenu_Back(tapped))
	{
		MM_NewLoad_ReopenCharacterSelect();
		return;
	}
	AdventureOptions_Activate(rows[menu->rowSelected], tapped);
}

static void MM_MenuProc_AdventureOptions(struct RectMenu *menu)
{
	static struct FullScreenMenu_Scroll scroll;
	struct GameTracker *gGT = sdata->gGT;

	if (s_pendingFile != ADV_OPTION_COUNT)
	{
		AdventureOptions_PollFile();
	}
	else
	{
		AdventureOptions_Input(menu, &scroll);
	}

	// Toggling Chaos adds or removes the row below it.
	enum AdventureOption rows[ADV_OPTION_COUNT];
	const int numRows = AdventureOptions_Rows(rows);
	FullScreenMenu_FollowScroll(&scroll, &menu->rowSelected, numRows);
	if (s_notice != 0)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(s_notice), gGT->backBuffer->otMem.uiOT);
	}
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_ADVENTURE_OPTIONS), 0, &scroll, numRows, menu->rowSelected, AdventureOptions_DrawRow, rows,
	                          gGT, gGT->backBuffer->otMem.uiOT);
}

struct RectMenu *MM_AdventureOptions_Enter(void)
{
	// Chaos Setup's rows decide whether its rules can start an Adventure.
	MM_ChaosConfig_OnEnter();
	FullScreenMenu_SetShadedFrame(true);
	s_pendingFile = ADV_OPTION_COUNT;
	s_notice = 0;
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
