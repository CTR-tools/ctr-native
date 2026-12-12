#include <common.h>
#include "menu-helpers/MM_FullScreenMenu.c"

#include <game/adventure-rules/AdventureRandomizer.h>

// Opened from Adventure Options: what to randomize, and Apply, which rearranges the new
// Adventure. Back returns to Adventure Options.

enum AdventureRandomizeRow
{
	ADV_RANDOMIZE_DESTINATIONS,
	ADV_RANDOMIZE_CUP_TRACKS,
	ADV_RANDOMIZE_REWARDS,
	ADV_RANDOMIZE_KEYS,
	ADV_RANDOMIZE_BOSS_CHARACTERS,
	ADV_RANDOMIZE_BOSS_WEAPONS,
	ADV_RANDOMIZE_BOSS_TRACKS,
	ADV_RANDOMIZE_REQUIREMENTS,
	ADV_RANDOMIZE_ENSURE_CUPS,
	ADV_RANDOMIZE_ENSURE_ARENAS,
	ADV_RANDOMIZE_POOL,
	ADV_RANDOMIZE_SURPRISE,
	ADV_RANDOMIZE_APPLY,
	ADV_RANDOMIZE_ROW_COUNT,
};

static const int s_adventureRandomizeLabels[ADV_RANDOMIZE_ROW_COUNT] = {
	[ADV_RANDOMIZE_DESTINATIONS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_DESTINATIONS,
	[ADV_RANDOMIZE_CUP_TRACKS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_CUP_TRACKS,
	[ADV_RANDOMIZE_REWARDS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REWARDS,
	[ADV_RANDOMIZE_KEYS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_KEYS,
	[ADV_RANDOMIZE_BOSS_CHARACTERS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_CHARACTERS,
	[ADV_RANDOMIZE_BOSS_WEAPONS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_WEAPONS,
	[ADV_RANDOMIZE_BOSS_TRACKS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_TRACKS,
	[ADV_RANDOMIZE_REQUIREMENTS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS,
	[ADV_RANDOMIZE_ENSURE_CUPS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_ENSURE_CUPS,
	[ADV_RANDOMIZE_ENSURE_ARENAS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_ENSURE_ARENAS,
	[ADV_RANDOMIZE_POOL] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL,
	[ADV_RANDOMIZE_SURPRISE] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_SURPRISE,
	[ADV_RANDOMIZE_APPLY] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY,
};

// What the player asked to randomize, kept for the next visit.
static struct AdventureRandomizerOptions s_randomizeOptions = {.destinations = true};
static int s_randomizeNotice;

static bool *AdventureRandomize_Toggle(enum AdventureRandomizeRow row)
{
	bool *toggles[ADV_RANDOMIZE_ROW_COUNT] = {
		[ADV_RANDOMIZE_DESTINATIONS] = &s_randomizeOptions.destinations,
		[ADV_RANDOMIZE_CUP_TRACKS] = &s_randomizeOptions.cupTracks,
		[ADV_RANDOMIZE_REWARDS] = &s_randomizeOptions.rewards,
		[ADV_RANDOMIZE_KEYS] = &s_randomizeOptions.keys,
		[ADV_RANDOMIZE_BOSS_CHARACTERS] = &s_randomizeOptions.bossCharacters,
		[ADV_RANDOMIZE_BOSS_WEAPONS] = &s_randomizeOptions.bossWeapons,
		[ADV_RANDOMIZE_BOSS_TRACKS] = &s_randomizeOptions.bossTracks,
		[ADV_RANDOMIZE_REQUIREMENTS] = &s_randomizeOptions.requirements,
	};
	return toggles[row];
}

// The other rows are not offered yet.
static bool AdventureRandomize_Enabled(enum AdventureRandomizeRow row)
{
	if (row == ADV_RANDOMIZE_APPLY)
	{
		for (int other = 0; other < ADV_RANDOMIZE_APPLY; other++)
		{
			const bool *toggle = AdventureRandomize_Toggle((enum AdventureRandomizeRow)other);
			if (toggle != NULL && *toggle)
			{
				return true;
			}
		}
		return false;
	}
	return AdventureRandomize_Toggle(row) != NULL;
}

static void AdventureRandomize_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)context;
	(void)selected;
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(s_adventureRandomizeLabels[row]), AdventureRandomize_Enabled((enum AdventureRandomizeRow)row), y, ot);
	const bool *toggle = AdventureRandomize_Toggle((enum AdventureRandomizeRow)row);
	if (toggle != NULL)
	{
		FullScreenMenu_DrawOnOff(*toggle, y, ot);
	}
}

static void AdventureRandomize_Activate(struct RectMenu *menu, u32 tapped)
{
	bool *toggle = AdventureRandomize_Toggle((enum AdventureRandomizeRow)menu->rowSelected);
	if (toggle != NULL && FullScreenMenu_ChoiceDirection(tapped) != 0)
	{
		*toggle = !*toggle;
		FullScreenMenu_PlayChoiceSound(tapped);
	}
	else if (menu->rowSelected == ADV_RANDOMIZE_APPLY && AdventureRandomize_Enabled(ADV_RANDOMIZE_APPLY) && FullScreenMenu_Confirm(tapped))
	{
		s_randomizeNotice = AdventureRandomizer_Apply(&s_randomizeOptions, Platform_RandomSeed()) ? LNG_EXPANDED_ADVENTURE_RANDOMIZED : LNG_EXPANDED_ADVENTURE_RANDOMIZE_FAILED;
	}
}

static void MM_MenuProc_AdventureRandomize(struct RectMenu *menu)
{
	static struct FullScreenMenu_Scroll scroll;
	struct GameTracker *gGT = sdata->gGT;
	struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	const u32 tapped = (u32)pad->buttonsTapped;

	if (tapped != 0)
	{
		s_randomizeNotice = 0;
	}
	FullScreenMenu_NavScroll(pad, &scroll, &menu->rowSelected, ADV_RANDOMIZE_ROW_COUNT);
	if (FullScreenMenu_Back(tapped))
	{
		MM_AdventureOptions_Resume();
		return;
	}
	AdventureRandomize_Activate(menu, tapped);
	FullScreenMenu_FollowScroll(&scroll, &menu->rowSelected, ADV_RANDOMIZE_ROW_COUNT);
	if (s_randomizeNotice != 0)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(s_randomizeNotice), gGT->backBuffer->otMem.uiOT);
	}
	FullScreenMenu_DrawScreen(LANG_GetString(LNG_EXPANDED_ADVENTURE_RANDOMIZE), 0, &scroll, ADV_RANDOMIZE_ROW_COUNT, menu->rowSelected,
	                          AdventureRandomize_DrawRow, NULL, gGT, gGT->backBuffer->otMem.uiOT);
}

struct RectMenu *MM_AdventureRandomize_Enter(void)
{
	s_randomizeNotice = 0;
	sdata->adventureRandomizeMenu = (struct RectMenu){
		.stringIndexTitle = RECTMENU_STRING_NONE,
		.state = EXECUTE_FUNCPTR | DISABLE_INPUT_ALLOW_FUNCPTRS,
		.funcPtr = MM_MenuProc_AdventureRandomize,
	};
	return &sdata->adventureRandomizeMenu;
}
