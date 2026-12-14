#include <common.h>
#include "menu-helpers/MM_FullScreenMenu.c"

#include <game/adventure-rules/AdventureRandomizer.h>
#include <level_info.h>
#include <text/content_text.h>

// Opened from Adventure Options: what to randomize, and Apply, which rearranges the new
// Adventure. Requirements, Bosses and Track Pool are pages of their own, and the pool's custom
// tracks another below it; Back leaves them first.

enum AdventureRandomizePageID
{
	ADV_RANDOMIZE_PAGE_MAIN,
	ADV_RANDOMIZE_PAGE_REQUIREMENTS,
	ADV_RANDOMIZE_PAGE_BOSSES,
	ADV_RANDOMIZE_PAGE_POOL,
	// The custom tracks of the pool, one by one.
	ADV_RANDOMIZE_PAGE_TRACKS,
	ADV_RANDOMIZE_PAGE_COUNT,
};

enum
{
	ADV_RANDOMIZE_TITLE_SIZE = 160,
	// What a track's title leaves for its value.
	ADV_RANDOMIZE_ON_OFF_WIDTH = 60,
};

enum AdventureRandomizeRowKind
{
	ADV_RANDOMIZE_ROW_TOGGLE,
	ADV_RANDOMIZE_ROW_CUSTOM_TRACKS,
	ADV_RANDOMIZE_ROW_PAGE,
	ADV_RANDOMIZE_ROW_APPLY,
};

struct AdventureRandomizeRow
{
	int label;
	enum AdventureRandomizeRowKind kind;
	bool *toggle;
	enum AdventureRandomizePageID page;
};

// What the player asked to randomize, kept for the next visit. The original gates keep the hubs in order.
static struct AdventureRandomizerOptions s_randomizeOptions = {
	.destinations = true,
	.cupTracks = true,
	.rewards = true,
	.keys = true,
	.bossCharacters = true,
	.bossWeapons = true,
	.bossTracks = true,
	.portalRequirements = true,
	.bossRequirements = true,
	.gateRequirements = false,
	.retailTracks = true,
	.customTracks = ADV_RANDOMIZER_CUSTOM_WITH_BOTS,
	.ensureCups = true,
	.ensureArenas = true,
};
static int s_randomizeNotice;
static enum AdventureRandomizePageID s_randomizePage;
// Where each page was left for one below it.
static s16 s_randomizeRowOfPage[ADV_RANDOMIZE_PAGE_COUNT];
// The levels on the tracks' page, listed when it opens.
static struct AdventureRandomizerTrack *s_randomizeTracks;
static int s_randomizeTrackCount;

static const struct AdventureRandomizeRow s_randomizeMainRows[] = {
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_DESTINATIONS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.destinations},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_CUP_TRACKS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.cupTracks},
	{.label = LNG_EXPANDED_ADVENTURE_ONE_LAP_CUPS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.oneLapCups},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REWARDS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.rewards},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_KEYS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.keys},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS, .kind = ADV_RANDOMIZE_ROW_PAGE, .page = ADV_RANDOMIZE_PAGE_REQUIREMENTS},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSSES, .kind = ADV_RANDOMIZE_ROW_PAGE, .page = ADV_RANDOMIZE_PAGE_BOSSES},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL, .kind = ADV_RANDOMIZE_ROW_PAGE, .page = ADV_RANDOMIZE_PAGE_POOL},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_APPLY, .kind = ADV_RANDOMIZE_ROW_APPLY},
};
static const struct AdventureRandomizeRow s_randomizeRequirementRows[] = {
	{.label = LNG_EXPANDED_ADVENTURE_PORTALS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.portalRequirements},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS_BOSSES, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.bossRequirements},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS_GATES, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.gateRequirements},
};
static const struct AdventureRandomizeRow s_randomizeBossRows[] = {
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_CHARACTERS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.bossCharacters},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_WEAPONS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.bossWeapons},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSS_TRACKS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.bossTracks},
};
static const struct AdventureRandomizeRow s_randomizePoolRows[] = {
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_RETAIL, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.retailTracks},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CUSTOM, .kind = ADV_RANDOMIZE_ROW_CUSTOM_TRACKS},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CHOOSE, .kind = ADV_RANDOMIZE_ROW_PAGE, .page = ADV_RANDOMIZE_PAGE_TRACKS},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_ENSURE_CUPS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.ensureCups},
	{.label = LNG_EXPANDED_ADVENTURE_RANDOMIZE_ENSURE_ARENAS, .kind = ADV_RANDOMIZE_ROW_TOGGLE, .toggle = &s_randomizeOptions.ensureArenas},
};

static const int s_randomizeCustomTracks[ADV_RANDOMIZER_CUSTOM_COUNT] = {
	[ADV_RANDOMIZER_CUSTOM_NONE] = LNG_EXPANDED_OFF,
	[ADV_RANDOMIZER_CUSTOM_WITH_BOTS] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_WITH_BOTS,
	[ADV_RANDOMIZER_CUSTOM_COMPLETE] = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_COMPLETE,
};

static const struct
{
	int title;
	const struct AdventureRandomizeRow *rows; // NULL for the tracks' page.
	int rowCount;
	enum AdventureRandomizePageID parent;
} s_randomizePages[ADV_RANDOMIZE_PAGE_COUNT] = {
	[ADV_RANDOMIZE_PAGE_MAIN] = {LNG_EXPANDED_ADVENTURE_RANDOMIZE, s_randomizeMainRows, len(s_randomizeMainRows)},
	[ADV_RANDOMIZE_PAGE_REQUIREMENTS] = {LNG_EXPANDED_ADVENTURE_RANDOMIZE_REQUIREMENTS, s_randomizeRequirementRows, len(s_randomizeRequirementRows)},
	[ADV_RANDOMIZE_PAGE_BOSSES] = {LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSSES, s_randomizeBossRows, len(s_randomizeBossRows)},
	[ADV_RANDOMIZE_PAGE_POOL] = {LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL, s_randomizePoolRows, len(s_randomizePoolRows)},
	[ADV_RANDOMIZE_PAGE_TRACKS] = {.title = LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CUSTOM, .parent = ADV_RANDOMIZE_PAGE_POOL},
};

static bool AdventureRandomize_AnyAsked(void)
{
	const struct AdventureRandomizerOptions *asked = &s_randomizeOptions;
	return asked->destinations || asked->cupTracks || asked->oneLapCups || asked->rewards || asked->keys || asked->portalRequirements ||
	       asked->bossRequirements || asked->gateRequirements || asked->bossCharacters || asked->bossWeapons || asked->bossTracks;
}

static bool AdventureRandomize_Enabled(const struct AdventureRandomizeRow *row)
{
	if (row->kind == ADV_RANDOMIZE_ROW_PAGE && row->page == ADV_RANDOMIZE_PAGE_TRACKS)
	{
		return s_randomizeOptions.customTracks != ADV_RANDOMIZER_CUSTOM_NONE;
	}
	return row->kind != ADV_RANDOMIZE_ROW_APPLY || AdventureRandomize_AnyAsked();
}

static int AdventureRandomize_RowCount(void)
{
	return s_randomizePage == ADV_RANDOMIZE_PAGE_TRACKS ? s_randomizeTrackCount : s_randomizePages[s_randomizePage].rowCount;
}

static void AdventureRandomize_DrawRow(const void *context, int index, int y, bool selected, uint32_t *ot)
{
	const struct AdventureRandomizeRow *row = (const struct AdventureRandomizeRow *)context + index;
	(void)selected;
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(row->label), AdventureRandomize_Enabled(row), y, ot);
	if (row->kind == ADV_RANDOMIZE_ROW_TOGGLE)
	{
		FullScreenMenu_DrawOnOff(*row->toggle, y, ot);
	}
	else if (row->kind == ADV_RANDOMIZE_ROW_CUSTOM_TRACKS)
	{
		FullScreenMenu_DrawValueText(LANG_GetString(s_randomizeCustomTracks[s_randomizeOptions.customTracks]), y, ot);
	}
}

static void AdventureRandomize_DrawTrack(const void *context, int index, int y, bool selected, uint32_t *ot)
{
	(void)context;
	char buffer[ADV_RANDOMIZE_TITLE_SIZE];
	char title[ADV_RANDOMIZE_TITLE_SIZE];
	const int level = s_randomizeTracks[index].level;
	snprintf(title, sizeof(title), "%s", LevelInfo_DisplayTitle(level, sdata->lngStrings, buffer, sizeof(buffer)));
	ContentText_Scroll(title, FULLSCREEN_MENU_VALUE_X - FULLSCREEN_MENU_LABEL_X - ADV_RANDOMIZE_ON_OFF_WIDTH, FONT_SMALL,
	                   selected ? (u32)GAME_TRACKER->timer : 0);
	FullScreenMenu_DrawRowLabel(title, y, ot);
	FullScreenMenu_DrawOnOff(!s_randomizeTracks[index].excluded, y, ot);
}

static void AdventureRandomize_Apply(void)
{
	if (AdventureRandomizer_LacksTracks(&s_randomizeOptions))
	{
		s_randomizeNotice = LNG_EXPANDED_ADVENTURE_RANDOMIZE_NO_TRACKS;
		return;
	}
	s_randomizeNotice = AdventureRandomizer_Apply(&s_randomizeOptions, Platform_RandomSeed()) ? LNG_EXPANDED_ADVENTURE_RANDOMIZED : LNG_EXPANDED_ADVENTURE_RANDOMIZE_FAILED;
}

// A page keeps its place for when one below it is left.
static void AdventureRandomize_OpenPage(struct RectMenu *menu, enum AdventureRandomizePageID page)
{
	if (page == ADV_RANDOMIZE_PAGE_TRACKS)
	{
		free(s_randomizeTracks);
		s_randomizeTracks = AdventureRandomizer_ListCustomTracks(&s_randomizeOptions, &s_randomizeTrackCount);
		if (s_randomizeTrackCount == 0)
		{
			s_randomizeNotice = LNG_EXPANDED_ADVENTURE_RANDOMIZE_NO_TRACKS;
			return;
		}
	}
	s_randomizeRowOfPage[s_randomizePage] = menu->rowSelected;
	menu->rowSelected = 0;
	s_randomizePage = page;
}

static void AdventureRandomize_LeavePage(struct RectMenu *menu)
{
	s_randomizePage = s_randomizePages[s_randomizePage].parent;
	menu->rowSelected = s_randomizeRowOfPage[s_randomizePage];
}

static void AdventureRandomize_ActivateTrack(int index, u32 tapped)
{
	if (FullScreenMenu_ChoiceDirection(tapped) != 0)
	{
		AdventureRandomizer_ToggleExcluded(&s_randomizeOptions, &s_randomizeTracks[index]);
		FullScreenMenu_PlayChoiceSound(tapped);
	}
}

static void AdventureRandomize_Activate(struct RectMenu *menu, u32 tapped)
{
	if (s_randomizePage == ADV_RANDOMIZE_PAGE_TRACKS)
	{
		AdventureRandomize_ActivateTrack(menu->rowSelected, tapped);
		return;
	}
	const struct AdventureRandomizeRow *row = &s_randomizePages[s_randomizePage].rows[menu->rowSelected];
	const int direction = FullScreenMenu_ChoiceDirection(tapped);
	if (row->kind == ADV_RANDOMIZE_ROW_TOGGLE && direction != 0)
	{
		*row->toggle = !*row->toggle;
		FullScreenMenu_PlayChoiceSound(tapped);
	}
	else if (row->kind == ADV_RANDOMIZE_ROW_CUSTOM_TRACKS && direction != 0)
	{
		s_randomizeOptions.customTracks = FullScreenMenu_CycleChoice(s_randomizeOptions.customTracks, ADV_RANDOMIZER_CUSTOM_COUNT, direction);
		FullScreenMenu_PlayChoiceSound(tapped);
	}
	else if (row->kind == ADV_RANDOMIZE_ROW_PAGE && AdventureRandomize_Enabled(row) && FullScreenMenu_Confirm(tapped))
	{
		AdventureRandomize_OpenPage(menu, row->page);
	}
	else if (row->kind == ADV_RANDOMIZE_ROW_APPLY && AdventureRandomize_AnyAsked() && FullScreenMenu_Confirm(tapped))
	{
		AdventureRandomize_Apply();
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
	FullScreenMenu_NavScroll(pad, &scroll, &menu->rowSelected, AdventureRandomize_RowCount());
	if (!FullScreenMenu_Back(tapped))
	{
		AdventureRandomize_Activate(menu, tapped);
	}
	else if (s_randomizePage != ADV_RANDOMIZE_PAGE_MAIN)
	{
		AdventureRandomize_LeavePage(menu);
	}
	else
	{
		MM_AdventureOptions_Resume();
		return;
	}
	const struct AdventureRandomizeRow *rows = s_randomizePages[s_randomizePage].rows;
	const int rowCount = AdventureRandomize_RowCount();
	FullScreenMenu_FollowScroll(&scroll, &menu->rowSelected, rowCount);
	if (s_randomizeNotice != 0)
	{
		FullScreenMenu_DrawPrompt(LANG_GetString(s_randomizeNotice), gGT->backBuffer->otMem.uiOT);
	}
	FullScreenMenu_DrawScreen(LANG_GetString(s_randomizePages[s_randomizePage].title), 0, &scroll, rowCount, menu->rowSelected,
	                          rows != NULL ? AdventureRandomize_DrawRow : AdventureRandomize_DrawTrack, rows, gGT, gGT->backBuffer->otMem.uiOT);
}

struct RectMenu *MM_AdventureRandomize_Enter(void)
{
	s_randomizeNotice = 0;
	s_randomizePage = ADV_RANDOMIZE_PAGE_MAIN;
	sdata->adventureRandomizeMenu = FullScreenMenu_Create(MM_MenuProc_AdventureRandomize);
	return &sdata->adventureRandomizeMenu;
}
