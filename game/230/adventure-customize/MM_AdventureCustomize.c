#include <common.h>
#include "../menu-helpers/MM_FullScreenMenu.c"

#include <character_reference.h>
#include <game/adventure-rules/AdventureSession.h>
#include <game/adventure-rules/AdventureValidation.h>
#include <platform/custom-tracks/native_track_library.h>
#include <text/content_text.h>
#include <text/text_format.h>

#include "MM_CustomizeText.c"

// Edits a copy of some rules, hub by hub: the new Adventure's from Adventure Options, or a library
// entry's. Apply hands the copy over, and only offers itself while it can be completed.

enum CustomizePage
{
	CUSTOMIZE_PAGE_MAIN,
	CUSTOMIZE_PAGE_HUB,
	// A portal of the hub, or its garage.
	CUSTOMIZE_PAGE_PORTAL,
	CUSTOMIZE_PAGE_LEVELS,
	CUSTOMIZE_PAGE_GATES,
	CUSTOMIZE_PAGE_REQUIREMENT,
	// What Fix Requirements would change.
	CUSTOMIZE_PAGE_FIX,
	CUSTOMIZE_PAGE_DISCARD,
	CUSTOMIZE_PAGE_COUNT,
};

enum CustomizeRowKind
{
	CUSTOMIZE_ROW_HUB,
	CUSTOMIZE_ROW_GATES,
	CUSTOMIZE_ROW_ONE_LAP_CUPS,
	CUSTOMIZE_ROW_FIX,
	CUSTOMIZE_ROW_APPLY,
	CUSTOMIZE_ROW_PORTAL,
	CUSTOMIZE_ROW_GATE,
	CUSTOMIZE_ROW_DESTINATION,
	CUSTOMIZE_ROW_CUP_TRACK,
	CUSTOMIZE_ROW_EVENT,
	CUSTOMIZE_ROW_REWARD,
	CUSTOMIZE_ROW_ACCESS,
	CUSTOMIZE_ROW_BOSS_CHARACTER,
	CUSTOMIZE_ROW_BOSS_WEAPONS,
	CUSTOMIZE_ROW_CLAUSE,
};

// A row and what it edits: a hub, portal, door, cup race, event kind, activation or counter.
struct CustomizeRow
{
	int kind; // enum CustomizeRowKind
	int index;
	// The reward position of an event, or the argument of a counter.
	int detail;
};

enum
{
	CUSTOMIZE_GATE_COUNT = ADV_RULES_DOOR_COUNT + LOAD_ADV_HUB_COUNT * ADV_RULES_PORTAL_LOOKUP_COUNT * ADV_ACTIVATION_COUNT,
	// Not a race of a cup: the level of the portal itself is being chosen.
	CUSTOMIZE_NO_CUP_RACE = -1,
};

enum
{
	CUSTOMIZE_DISCARD_NO,
	CUSTOMIZE_DISCARD_YES,
	CUSTOMIZE_DISCARD_COUNT,
};

// A clause that Fix Requirements lowers: its gate, numbered as Customize_Gate does, and its place there.
struct CustomizeChange
{
	int gate;
	int clause;
};

static struct
{
	struct AdventureRules rules;
	// The rules as the screen opened, or as last applied.
	struct AdventureRules savedRules;
	struct AdventureRules fixedRules;
	struct CustomizeChange changes[CUSTOMIZE_GATE_COUNT * ADV_RULES_MAX_CLAUSES];
	int changeCount;

	// Worked out again after every edit: whether the copy can be completed, what stops it and
	// everything that can be collected in it.
	bool playable;
	bool explained;
	struct AdventureBlock block;
	struct AdventureProgress everything;

	int page; // enum CustomizePage
	s16 rowOfPage[CUSTOMIZE_PAGE_COUNT];
	int hub;
	int portal;
	// The gate being edited, numbered as Customize_Gate does.
	int gate;
	// The choices of the list of levels, and the cup race being chosen.
	int16_t *levels;
	int levelCount;
	int cupRace;
	int notice;
	// What Apply does, and where leaving goes.
	bool (*apply)(const struct AdventureRules *rules);
	struct RectMenu *returnMenu;
} s_customize;

static void Customize_ShowPage(enum CustomizePage page)
{
	s_customize.page = page;
	s_customize.rowOfPage[page] = 0;
}

#include "MM_CustomizeRules.c"
#include "MM_CustomizeRows.c"
#include "MM_CustomizeDraw.c"

static void Customize_OpenGate(int gate)
{
	s_customize.gate = gate;
	Customize_ShowPage(CUSTOMIZE_PAGE_REQUIREMENT);
}

static struct RectMenu *Customize_BossPicked(const struct CharacterReference *character)
{
	if (character != NULL)
	{
		struct AdventureBoss *boss = &s_customize.rules.bosses[s_customize.hub];
		*boss = (struct AdventureBoss){.character = (uint8_t)character->baseID, .weapons = boss->weapons};
		if (character->identity != NULL)
		{
			snprintf(boss->custom, sizeof(boss->custom), "%s", character->identity);
		}
	}
	RECTMENU_ClearInput();
	return &sdata->adventureCustomizeMenu;
}

static void Customize_PickBoss(void)
{
	const struct AdventureBoss *boss = &s_customize.rules.bosses[s_customize.hub];
	const struct CharacterReference current = {.baseID = boss->character, .identity = boss->custom};
	MM_Characters_Pick(current, Customize_BossPicked);
}

// Rows that open something or act on the whole adventure.
static void Customize_Open(const struct CustomizeRow *row)
{
	switch (row->kind)
	{
	case CUSTOMIZE_ROW_HUB:
		s_customize.hub = row->index;
		Customize_ShowPage(CUSTOMIZE_PAGE_HUB);
		break;
	case CUSTOMIZE_ROW_GATES: Customize_ShowPage(CUSTOMIZE_PAGE_GATES); break;
	case CUSTOMIZE_ROW_FIX: Customize_PrepareFix(); break;
	case CUSTOMIZE_ROW_APPLY:
		s_customize.notice = LNG_EXPANDED_ADVENTURE_CONFIGURATION_NOT_SAVED;
		if (s_customize.apply(&s_customize.rules))
		{
			s_customize.savedRules = s_customize.rules;
			s_customize.notice = LNG_EXPANDED_ADVENTURE_CUSTOMIZED;
		}
		break;
	case CUSTOMIZE_ROW_PORTAL:
		s_customize.portal = row->index;
		Customize_ShowPage(CUSTOMIZE_PAGE_PORTAL);
		break;
	case CUSTOMIZE_ROW_GATE: Customize_OpenGate(row->index); break;
	case CUSTOMIZE_ROW_BOSS_CHARACTER: Customize_PickBoss(); break;
	case CUSTOMIZE_ROW_DESTINATION: Customize_OpenLevels(CUSTOMIZE_NO_CUP_RACE); break;
	case CUSTOMIZE_ROW_CUP_TRACK: Customize_OpenLevels(row->index); break;
	case CUSTOMIZE_ROW_ACCESS: Customize_OpenGate(Customize_PortalGate(s_customize.hub, s_customize.portal, row->index)); break;
	default: break;
	}
}

// Steps a row with a value of its own; false for the others.
static bool Customize_Step(const struct CustomizeRow *row, int direction)
{
	struct AdventureBoss *boss = &s_customize.rules.bosses[s_customize.hub];
	switch (row->kind)
	{
	case CUSTOMIZE_ROW_ONE_LAP_CUPS: s_customize.rules.oneLapCups = !s_customize.rules.oneLapCups; return true;
	case CUSTOMIZE_ROW_EVENT: Customize_ToggleEvent(row->index); return true;
	case CUSTOMIZE_ROW_REWARD:
	{
		uint8_t *reward = &s_customize.rules.events[Customize_Portal()->events[row->index]].positions[row->detail];
		// Every reward but the finale, which comes last; a position always gives something.
		*reward = (uint8_t)(ADV_REWARD_KIND_TROPHY +
		                    FullScreenMenu_CycleChoice(*reward - ADV_REWARD_KIND_TROPHY, ADV_REWARD_KIND_FINALE - ADV_REWARD_KIND_TROPHY, direction));
		return true;
	}
	case CUSTOMIZE_ROW_BOSS_WEAPONS: boss->weapons = (uint8_t)FullScreenMenu_CycleChoice(boss->weapons, LOAD_ADV_HUB_COUNT, direction); return true;
	default: return false;
	}
}

static void Customize_StepAmount(const struct CustomizeRow *row, u32 tapped, u32 held)
{
	struct AdventureRequirement *gate = Customize_Gate(&s_customize.rules, s_customize.gate);
	int amount = AdventureRules_Amount(gate, row->index, row->detail);
	if (FullScreenMenu_OptionAdjust(&amount, tapped, held, 0, Customize_MostOf(row, amount), 1))
	{
		AdventureRules_SetAmount(gate, row->index, row->detail, amount);
		Customize_Refresh();
	}
}

static void Customize_Activate(const struct CustomizeRow *row, u32 tapped, u32 held)
{
	const int direction = FullScreenMenu_ChoiceDirection(tapped);
	if (!Customize_Enabled(row))
	{
		return;
	}
	if (row->kind == CUSTOMIZE_ROW_CLAUSE)
	{
		Customize_StepAmount(row, tapped, held);
	}
	else if (direction != 0 && Customize_Step(row, direction))
	{
		FullScreenMenu_PlayChoiceSound(tapped);
		Customize_Refresh();
	}
	else if (FullScreenMenu_Confirm(tapped))
	{
		Customize_Open(row);
	}
}

// False once the screen itself is left.
static bool Customize_GoBack(void)
{
	switch (s_customize.page)
	{
	case CUSTOMIZE_PAGE_MAIN:
		if (!Customize_IsDirty())
		{
			return false;
		}
		Customize_ShowPage(CUSTOMIZE_PAGE_DISCARD);
		break;
	case CUSTOMIZE_PAGE_PORTAL: s_customize.page = CUSTOMIZE_PAGE_HUB; break;
	case CUSTOMIZE_PAGE_LEVELS:
		Customize_CloseLevels();
		s_customize.page = CUSTOMIZE_PAGE_PORTAL;
		break;
	case CUSTOMIZE_PAGE_REQUIREMENT: s_customize.page = s_customize.gate < ADV_RULES_DOOR_COUNT ? CUSTOMIZE_PAGE_GATES : CUSTOMIZE_PAGE_PORTAL; break;
	default: s_customize.page = CUSTOMIZE_PAGE_MAIN; break;
	}
	return true;
}

// False once the screen itself is left.
static bool Customize_Input(const struct CustomizeRows *list, u32 tapped, u32 held)
{
	const int row = s_customize.rowOfPage[s_customize.page];
	if (FullScreenMenu_Back(tapped))
	{
		return Customize_GoBack();
	}
	switch (s_customize.page)
	{
	case CUSTOMIZE_PAGE_LEVELS:
		if (FullScreenMenu_Confirm(tapped))
		{
			Customize_ChooseLevel(s_customize.levels[row]);
		}
		return true;
	case CUSTOMIZE_PAGE_FIX:
		if (row == s_customize.changeCount && FullScreenMenu_Confirm(tapped))
		{
			s_customize.rules = s_customize.fixedRules;
			s_customize.page = CUSTOMIZE_PAGE_MAIN;
			Customize_Refresh();
		}
		return true;
	case CUSTOMIZE_PAGE_DISCARD:
		if (FullScreenMenu_Confirm(tapped))
		{
			s_customize.page = CUSTOMIZE_PAGE_MAIN;
			return row != CUSTOMIZE_DISCARD_YES;
		}
		return true;
	default: Customize_Activate(&list->rows[row], tapped, held); return true;
	}
}

static void MM_MenuProc_AdventureCustomize(struct RectMenu *menu)
{
	static struct FullScreenMenu_Scroll scroll;
	struct GamepadBuffer *pad = &sdata->gGamepads->gamepad[0];
	const u32 tapped = (u32)pad->buttonsTapped;
	if (tapped != 0)
	{
		s_customize.notice = 0;
	}
	struct CustomizeRows list = Customize_Rows();
	FullScreenMenu_NavScroll(pad, &scroll, &s_customize.rowOfPage[s_customize.page], Customize_RowCount(&list));
	if (!Customize_Input(&list, tapped, (u32)pad->buttonsHeldCurrFrame))
	{
		RECTMENU_ClearInput();
		sdata->ptrDesiredMenu = s_customize.returnMenu;
		return;
	}

	// An edit can add or take away rows, or open another page.
	list = Customize_Rows();
	const int count = Customize_RowCount(&list);
	s16 *row = &s_customize.rowOfPage[s_customize.page];
	FullScreenMenu_FollowScroll(&scroll, row, count);
	menu->rowSelected = *row;
	Customize_DrawPage(&list, &scroll, count, *row);
}

static bool Customize_BeginAdventure(const struct AdventureRules *rules)
{
	AdventureSession_Customize(rules);
	return true;
}

struct RectMenu *MM_AdventureCustomize_Enter(void)
{
	return MM_AdventureCustomize_Edit(AdventureSession_Rules(), Customize_BeginAdventure, &sdata->adventureOptionsMenu);
}

struct RectMenu *MM_AdventureCustomize_Edit(const struct AdventureRules *rules, bool (*apply)(const struct AdventureRules *rules),
                                            struct RectMenu *returnMenu)
{
	Customize_CloseLevels();
	s_customize.apply = apply;
	s_customize.returnMenu = returnMenu;
	s_customize.rules = *rules;
	AdventureRules_CountBossTrophiesAnywhere(&s_customize.rules);
	s_customize.savedRules = s_customize.rules;
	s_customize.notice = 0;
	Customize_ShowPage(CUSTOMIZE_PAGE_MAIN);
	Customize_Refresh();
	sdata->adventureCustomizeMenu = FullScreenMenu_Create(MM_MenuProc_AdventureCustomize);
	return &sdata->adventureCustomizeMenu;
}
