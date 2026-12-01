// Expanded character select. With more active custom characters than the retail grid
// has slots, every player browses their own scrolling list of the unlocked retail
// characters, then the active custom ones, below their own preview window.
// Included by MM_Characters.c after the shared helpers.

#include "character_select_list.h"

// A character confirmed by another player: dimmed and not selectable.
static const Color s_expandedTakenColor = COLOR_CODE_PACKED_INIT(0x404040);

struct MM_CharactersExpandedLayout
{
	SVec2 windowPos[MM_CHARACTER_SELECT_MAX_PLAYERS];
	// Top-left corner of each player's grid, before transitions and widescreen.
	SVec2 gridPos[MM_CHARACTER_SELECT_MAX_PLAYERS];
	// Retail layout whose window size, name height and model placement apply.
	s16 retailLayout;
	s16 columns;
	s16 visibleRows;
	s16 columnStep;
	s16 rowStep;
	s32 iconScale;
};

// Indexed by player count - 1. 1P keeps the retail full layout; 2P gives each half
// five columns of three-quarter icons; 3P and 4P give each player a quadrant with
// half-size icons.
static struct MM_CharactersExpandedLayout s_expandedLayouts[MM_CHARACTER_SELECT_MAX_PLAYERS] = {
	{.windowPos = {{.x = 0x7F, .y = 0xA}}, .gridPos = {{.x = 0, .y = 96}},
	 .retailLayout = MM_CHARACTER_SELECT_LAYOUT_1P, .columns = 8, .visibleRows = 3, .columnStep = 64, .rowStep = 39, .iconScale = FP(1.0)},
	{.windowPos = {{.x = 0xA, .y = 0xA}, {.x = 0x110, .y = 0xA}}, .gridPos = {{.x = 2, .y = 96}, {.x = 264, .y = 96}},
	 .retailLayout = MM_CHARACTER_SELECT_LAYOUT_2P, .columns = 5, .visibleRows = 4, .columnStep = 48, .rowStep = 29, .iconScale = FP(0.75)},
	{.windowPos = {{.x = 48, .y = 1}, {.x = 304, .y = 1}, {.x = 48, .y = 109}},
	 .gridPos = {{.x = 19, .y = 68}, {.x = 275, .y = 68}, {.x = 19, .y = 176}},
	 .retailLayout = MM_CHARACTER_SELECT_LAYOUT_4P, .columns = 7, .visibleRows = 2, .columnStep = 32, .rowStep = 19, .iconScale = FP(0.5)},
	{.windowPos = {{.x = 48, .y = 1}, {.x = 304, .y = 1}, {.x = 48, .y = 109}, {.x = 304, .y = 109}},
	 .gridPos = {{.x = 19, .y = 68}, {.x = 275, .y = 68}, {.x = 19, .y = 176}, {.x = 275, .y = 176}},
	 .retailLayout = MM_CHARACTER_SELECT_LAYOUT_4P, .columns = 7, .visibleRows = 2, .columnStep = 32, .rowStep = 19, .iconScale = FP(0.5)},
};

struct MM_CharactersExpandedPlayer
{
	// Index into s_expandedEntries.
	int cursor;
	int firstRow;
};

static bool s_expandedActive;
// Roster entries in list order: unlocked retail characters by ID, then custom ones.
static int *s_expandedEntries;
static int s_expandedCount;
static struct MM_CharactersExpandedPlayer s_expandedPlayers[MM_CHARACTER_SELECT_MAX_PLAYERS];
static int s_expandedPlayerIDs[MM_CHARACTER_SELECT_MAX_PLAYERS] = {0, 1, 2, 3};

static bool MM_CharactersExpanded_IsActive(void)
{
	return s_expandedActive;
}

// Built when the screen is entered, after the custom roster snapshot.
static void MM_CharactersExpanded_Prepare(void)
{
	free(s_expandedEntries);
	s_expandedEntries = NULL;
	s_expandedCount = 0;
	s_expandedActive = s_characterSelectCustomCount > CHARACTER_SELECT_EXTRA_SLOT_CAPACITY;
	if (!s_expandedActive) { return; }
	s_expandedEntries = malloc((size_t)(CHARACTER_SELECT_RETAIL_SLOT_COUNT + s_characterSelectCustomCount) * sizeof(*s_expandedEntries));
	if (s_expandedEntries == NULL)
	{
		// The retail grid still offers the first custom characters.
		s_expandedActive = false;
		return;
	}
	for (int id = 0; id < CHARACTER_SELECT_RETAIL_SLOT_COUNT; id++)
	{
		if (MM_Characters_IsCharacterUnlocked((s16)id)) { s_expandedEntries[s_expandedCount++] = id; }
	}
	for (int index = 0; index < s_characterSelectCustomCount; index++)
	{
		s_expandedEntries[s_expandedCount++] = CHARACTER_SELECT_RETAIL_SLOT_COUNT + index;
	}
}

static void MM_CharactersExpanded_ResetCursors(void)
{
	memset(s_expandedPlayers, 0, sizeof(s_expandedPlayers));
}

static struct MM_CharactersExpandedLayout *MM_CharactersExpanded_Layout(void)
{
	int players = GAME_TRACKER->numPlyrNextGame;
	if (players < 1) { players = 1; }
	if (players > MM_CHARACTER_SELECT_MAX_PLAYERS) { players = MM_CHARACTER_SELECT_MAX_PLAYERS; }
	return &s_expandedLayouts[players - 1];
}

static int MM_CharactersExpanded_HoveredEntry(int playerIndex)
{
	int cursor = s_expandedPlayers[playerIndex].cursor;
	return cursor >= 0 && cursor < s_expandedCount ? s_expandedEntries[cursor] : CRASH_BANDICOOT;
}

// Another player has confirmed this list position's character.
static bool MM_CharactersExpanded_IsTaken(int position, int playerIndex)
{
	for (int other = 0; other < GAME_TRACKER->numPlyrNextGame; other++)
	{
		if (other != playerIndex && MM_Characters_IsConfirmed(other) &&
		    MM_CharactersExpanded_HoveredEntry(other) == s_expandedEntries[position])
		{
			return true;
		}
	}
	return false;
}

static bool MM_CharactersExpanded_IsFree(int position, void *context)
{
	return !MM_CharactersExpanded_IsTaken(position, *(const int *)context);
}

static struct CharacterSelectList MM_CharactersExpanded_List(int playerIndex)
{
	const struct MM_CharactersExpandedLayout *layout = MM_CharactersExpanded_Layout();
	return (struct CharacterSelectList){
		.count = s_expandedCount, .columns = layout->columns, .visibleRows = layout->visibleRows,
		.selectable = MM_CharactersExpanded_IsFree, .context = &s_expandedPlayerIDs[playerIndex],
	};
}

static void MM_CharactersExpanded_SetCursor(int playerIndex, int position)
{
	struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
	struct MM_CharactersExpandedPlayer *player = &s_expandedPlayers[playerIndex];
	player->cursor = position;
	player->firstRow = CharacterSelectList_ScrollTo(&list, player->firstRow, position);
}

static void MM_CharactersExpanded_SetMenuLayout(void)
{
	struct MM_CharactersExpandedLayout *layout = MM_CharactersExpanded_Layout();
	const int layoutIndex = (int)(layout - s_expandedLayouts);
	const int retail = layout->retailLayout;
	MM_CHARACTER_SELECT_ROSTER_EXPANDED = true;
	MM_CHARACTER_SELECT_LAYOUT_INDEX = layoutIndex;
	MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS = layout->windowPos;
	MM_ACTIVE_CHARACTER_SELECT_META = D230.characterSelectEntries;
	MM_CHARACTER_SELECT_WINDOW_WIDTH = MM_CHARACTER_SELECT_LAYOUT_WINDOW_W[retail];
	MM_CHARACTER_SELECT_WINDOW_HEIGHT = MM_CHARACTER_SELECT_LAYOUT_WINDOW_H[retail];
	MM_CHARACTER_SELECT_NAME_TEXT_Y = MM_CHARACTER_SELECT_LAYOUT_TEXT_Y[retail];
	MM_CHARACTER_SELECT_DRIVER_POS.y = MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Y[retail];
	MM_CHARACTER_SELECT_DRIVER_POS.z = MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Z[retail];
	MM_CHARACTER_SELECT_TRANSITION_META = MM_CHARACTER_SELECT_TRANSITION_BY_PLAYER_COUNT[layoutIndex];
}

// Places the cursor on the player's current character, or the first entry.
static void MM_CharactersExpanded_RestoreCursor(int playerIndex)
{
	int entry = GAME_CHARACTER_IDS[playerIndex];
	if (CustomCharacter_IsSelected(playerIndex))
	{
		for (int index = 0; index < s_characterSelectCustomCount; index++)
		{
			if (strcmp(sdata->customCharacters[playerIndex].identity, s_characterSelectCustomEntries[index]->identity) == 0)
			{
				entry = CHARACTER_SELECT_RETAIL_SLOT_COUNT + index;
				break;
			}
		}
	}
	int position = 0;
	for (int index = 0; index < s_expandedCount; index++)
	{
		if (s_expandedEntries[index] == entry)
		{
			position = index;
			break;
		}
	}
	s_expandedPlayers[playerIndex].firstRow = 0;
	MM_CharactersExpanded_SetCursor(playerIndex, position);
}

static void MM_CharactersExpanded_HandleInput(int playerIndex)
{
	MM_Characters_HandleEngineInput(playerIndex);
	u32 button = MM_GAME_BUTTON_TAPS[playerIndex];
	if (MM_CHARACTER_SELECT_MENU_STATE != IN_MENU || (button & (MM_CHARACTER_SELECT_INPUT_DPAD | MM_CHARACTER_SELECT_INPUT_MENU)) == 0)
	{
		return;
	}
	const bool confirmed = MM_Characters_IsConfirmed(playerIndex);
	struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
	int cursor = s_expandedPlayers[playerIndex].cursor;
	if (!confirmed && (button & MM_CHARACTER_SELECT_INPUT_DPAD) != 0)
	{
		int next = CharacterSelectList_Move(&list, cursor, MM_Characters_ReadDirection(playerIndex, button));
		if (next != cursor)
		{
			OtherFX_Play(0, 1);
			MM_CharactersExpanded_SetCursor(playerIndex, next);
			sdata->selectedEngineClass[playerIndex] = 0;
		}
	}
	// A character another player confirmed in the same frame cannot be confirmed too.
	if (!confirmed && !CharacterSelectList_IsSelectable(&list, s_expandedPlayers[playerIndex].cursor))
	{
		button &= ~MM_CHARACTER_SELECT_INPUT_CONFIRM;
	}
	MM_Characters_HandleButtons(playerIndex, button, confirmed);
	MM_GAME_BUTTON_TAPS[playerIndex] = 0;
}

// Cursors resting on a character another player has just confirmed move to the
// nearest free one.
static void MM_CharactersExpanded_ReleaseTaken(void)
{
	for (int playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
		int cursor = s_expandedPlayers[playerIndex].cursor;
		if (MM_Characters_IsConfirmed(playerIndex) || CharacterSelectList_IsSelectable(&list, cursor)) { continue; }
		int nearest = CharacterSelectList_NearestSelectable(&list, cursor);
		if (nearest >= 0)
		{
			MM_CharactersExpanded_SetCursor(playerIndex, nearest);
			sdata->selectedEngineClass[playerIndex] = 0;
		}
	}
}

static void MM_CharactersExpanded_ApplySelections(void)
{
	for (int playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		int entry = MM_CharactersExpanded_HoveredEntry(playerIndex);
		GAME_CHARACTER_IDS[playerIndex] = (s16)MM_Characters_GetReference(entry).baseID;
		CustomCharacter_Select(playerIndex, playerIndex < GAME_TRACKER->numPlyrNextGame ? MM_Characters_CustomEntry(entry) : NULL);
	}
}

struct MM_CharactersExpandedGrid
{
	int originX;
	int originY;
	int centerX;
	int cellW;
	int cellH;
	int scale;
	const struct MM_CharactersExpandedLayout *layout;
};

// The grid follows its player's window transition, so both slide in together.
static struct MM_CharactersExpandedGrid MM_CharactersExpanded_Grid(int playerIndex)
{
	const struct MM_CharactersExpandedLayout *layout = MM_CharactersExpanded_Layout();
	const struct TransitionMeta *transition = &MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST + playerIndex];
	struct MM_CharactersExpandedGrid grid = {
		.originX = layout->gridPos[playerIndex].x + transition->currX,
		.originY = layout->gridPos[playerIndex].y + transition->currY,
		.cellW = FP_MULT(MM_CHARACTER_SELECT_ICON_RECT_W, layout->iconScale),
		.cellH = FP_MULT(MM_CHARACTER_SELECT_ICON_RECT_H, layout->iconScale),
		.scale = layout->iconScale,
		.layout = layout,
	};
	grid.centerX = grid.originX + ((layout->columns - 1) * layout->columnStep + grid.cellW) / 2;
	return grid;
}

// Cell rectangle at a list position, narrowed toward the grid's centre in widescreen.
static RECT MM_CharactersExpanded_CellRect(const struct MM_CharactersExpandedGrid *grid, int position, int firstRow)
{
	const int columns = grid->layout->columns;
	const int x = grid->originX + (position % columns) * grid->layout->columnStep;
	const int cellCenter = x + grid->cellW / 2;
	return (RECT){
		.x = (s16)(grid->centerX + Widescreen_ScaleWidth(cellCenter - grid->centerX) - grid->cellW / 2),
		.y = (s16)(grid->originY + (position / columns - firstRow) * grid->layout->rowStep),
		.w = (s16)grid->cellW,
		.h = (s16)grid->cellH,
	};
}

static void MM_CharactersExpanded_DrawCursor(int playerIndex, const struct MM_CharactersExpandedGrid *grid, int firstRow)
{
	struct GameTracker *gGT = GAME_TRACKER;
	const int cursor = s_expandedPlayers[playerIndex].cursor;
	RECT rect = MM_CharactersExpanded_CellRect(grid, cursor, firstRow);
	const int labelY = rect.y + FP_MULT(MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_Y, grid->scale);
	Widescreen_CompressRect(&rect);
	Color playerColor;
	MM_Characters_AnimateColors((u8 *)&playerColor, playerIndex, (int)(s16)(MM_CHARACTER_SELECT_FLAGS & (u16)(1 << playerIndex)));
	const Color *outline = &MM_CHARACTER_SELECT_OUTLINE_COLOR;
	if (!MM_Characters_IsConfirmed(playerIndex))
	{
		const int font = grid->scale < FP(1.0) ? FONT_SMALL : FONT_BIG;
		DecalFont_DrawLine(MM_PLAYER_NUMBER_STRINGS[playerIndex], rect.x + FP_MULT(MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_X, grid->scale),
		                   labelY, font, WHITE);
		outline = &playerColor;
	}
	RECTMENU_DrawOuterRect_HighLevel(&rect, outline, 0, gGT->backBuffer->otMem.uiOT);
}

static void MM_CharactersExpanded_DrawIcons(int playerIndex, const struct MM_CharactersExpandedGrid *grid, int first, int end, int firstRow)
{
	struct GameTracker *gGT = GAME_TRACKER;
	for (int position = first; position < end; position++)
	{
		RECT cell = MM_CharactersExpanded_CellRect(grid, position, firstRow);
		const Color color = MM_CharactersExpanded_IsTaken(position, playerIndex) ? s_expandedTakenColor : MM_CHARACTER_SELECT_NEUTRAL_COLOR;
		MM_RECTMENU_DRAW_POLY_GT4(LOAD_GetCharacterIcon(MM_Characters_GetReference(s_expandedEntries[position])),
		                          cell.x + FP_MULT(MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_X, grid->scale),
		                          cell.y + FP_MULT(MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y, grid->scale),
		                          &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, color, color, color, color, TRANS_50_DECAL, grid->scale);
	}
}

// The flashing box under an unconfirmed player's icon.
static void MM_CharactersExpanded_DrawHighlight(int playerIndex, const struct MM_CharactersExpandedGrid *grid, int firstRow)
{
	if (MM_Characters_IsConfirmed(playerIndex)) { return; }
	struct GameTracker *gGT = GAME_TRACKER;
	Color color;
	MM_Characters_AnimateColors((u8 *)&color, playerIndex, 0);
	color.r = MM_Characters_ScaleColor(color.r);
	color.g = MM_Characters_ScaleColor(color.g);
	color.b = MM_Characters_ScaleColor(color.b);
	RECT rect = MM_CharactersExpanded_CellRect(grid, s_expandedPlayers[playerIndex].cursor, firstRow);
	rect.x += FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_X, grid->scale);
	rect.y += FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_Y, grid->scale);
	rect.w = FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_W, grid->scale);
	rect.h = FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_H, grid->scale);
	Widescreen_CompressRect(&rect);
	MM_DRAW_SOLID_BOX_WITH_PRIM_MEM(&rect, &color, gGT->backBuffer->otMem.uiOT, &gGT->backBuffer->primMem);
}

// Submitted top layer first: within a UI slot the last primitive is drawn first.
static void MM_CharactersExpanded_DrawGrid(int playerIndex)
{
	struct MM_CharactersExpandedGrid grid = MM_CharactersExpanded_Grid(playerIndex);
	const int firstRow = s_expandedPlayers[playerIndex].firstRow;
	const int first = firstRow * grid.layout->columns;
	int end = first + grid.layout->visibleRows * grid.layout->columns;
	if (end > s_expandedCount) { end = s_expandedCount; }

	MM_CharactersExpanded_DrawCursor(playerIndex, &grid, firstRow);
	MM_CharactersExpanded_DrawIcons(playerIndex, &grid, first, end, firstRow);
	MM_CharactersExpanded_DrawHighlight(playerIndex, &grid, firstRow);
	for (int position = first; position < end; position++)
	{
		RECT cell = MM_CharactersExpanded_CellRect(&grid, position, firstRow);
		Widescreen_CompressRect(&cell);
		RECTMENU_DrawInnerRect(&cell, 0, GAME_TRACKER->backBuffer->otMem.uiOT);
	}
}

// Input, selection and drawing after the shared menu state has drawn the previews.
static void MM_CharactersExpanded_Update(void)
{
	const int players = GAME_TRACKER->numPlyrNextGame;
	for (int playerIndex = 0; playerIndex < players; playerIndex++)
	{
		MM_CharactersExpanded_HandleInput(playerIndex);
	}
	MM_CharactersExpanded_ReleaseTaken();
	MM_CharactersExpanded_ApplySelections();
	for (int playerIndex = 0; playerIndex < players; playerIndex++)
	{
		MM_Characters_DrawName(playerIndex, (s16)MM_CharactersExpanded_HoveredEntry(playerIndex));
		MM_CHARACTER_SELECT_ANGLE[playerIndex] += MM_CHARACTER_SELECT_SPIN_STEP;
		MM_CharactersExpanded_DrawGrid(playerIndex);
	}
	MM_Characters_DrawWindowFrames();
}
