// Expanded character select. With more standalone custom characters than the retail
// grid has slots, or with skins, every player browses their own scrolling list of the
// unlocked retail characters, then the standalone custom ones, below their own preview
// window. Confirming a character with skins opens that player's skin table in the same
// place: the character, then its skins.
// Included by MM_Characters.c after the shared helpers.

#include "character_select_list.h"

// A character confirmed by another player: dimmed and not selectable.
static const Color s_expandedTakenColor = COLOR_CODE_PACKED_INIT(0x404040);

enum
{
	MM_CHARACTERS_EXPANDED_SCROLLBAR_GAP = 5,
};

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

// A roster position's family: its entry, then the entries of its skins.
struct MM_CharactersExpandedFamily
{
	// Index into s_expandedMembers.
	int firstMember;
	int memberCount;
};

struct MM_CharactersExpandedPlayer
{
	// Index into s_expandedEntries.
	int cursor;
	int firstRow;
	// The skin table of the family under the cursor, and its position in it.
	bool skinsOpen;
	int skinCursor;
	int skinFirstRow;
};

static bool s_expandedActive;
// Roster entries in list order: unlocked retail characters by ID, then standalone custom ones.
static int *s_expandedEntries;
static int s_expandedCount;
// Indexed by list position.
static struct MM_CharactersExpandedFamily *s_expandedFamilies;
static int *s_expandedMembers;
static int s_expandedMemberCount;
static struct MM_CharactersExpandedPlayer s_expandedPlayers[MM_CHARACTER_SELECT_MAX_PLAYERS];
static int s_expandedPlayerIDs[MM_CHARACTER_SELECT_MAX_PLAYERS] = {0, 1, 2, 3};

static bool MM_CharactersExpanded_IsActive(void)
{
	return s_expandedActive;
}

static void MM_CharactersExpanded_Release(void)
{
	free(s_expandedEntries);
	free(s_expandedFamilies);
	free(s_expandedMembers);
	s_expandedEntries = NULL;
	s_expandedFamilies = NULL;
	s_expandedMembers = NULL;
	s_expandedCount = 0;
	s_expandedMemberCount = 0;
	s_expandedActive = false;
}

// Appends a list position for entry, with the skins of its family.
static void MM_CharactersExpanded_AddEntry(int entry)
{
	const int family = MM_Characters_EntryFamily(entry);
	const int firstSkin = CHARACTER_SELECT_RETAIL_SLOT_COUNT + s_characterSelectCustomCount;
	s_expandedFamilies[s_expandedCount] = (struct MM_CharactersExpandedFamily){.firstMember = s_expandedMemberCount, .memberCount = 1};
	s_expandedMembers[s_expandedMemberCount++] = entry;
	for (int skin = firstSkin; skin < firstSkin + s_characterSelectSkinCount; skin++)
	{
		if (MM_Characters_EntryFamily(skin) == family)
		{
			s_expandedMembers[s_expandedMemberCount++] = skin;
			s_expandedFamilies[s_expandedCount].memberCount++;
		}
	}
	s_expandedEntries[s_expandedCount++] = entry;
}

// Built when the screen is entered, after the custom roster snapshot. Skins of a
// locked retail character stay hidden with it.
static void MM_CharactersExpanded_Prepare(void)
{
	MM_CharactersExpanded_Release();
	if (s_characterSelectCustomCount <= CHARACTER_SELECT_EXTRA_SLOT_CAPACITY && s_characterSelectSkinCount == 0) { return; }
	const size_t positions = (size_t)(CHARACTER_SELECT_RETAIL_SLOT_COUNT + s_characterSelectCustomCount);
	s_expandedEntries = malloc(positions * sizeof(*s_expandedEntries));
	s_expandedFamilies = malloc(positions * sizeof(*s_expandedFamilies));
	s_expandedMembers = malloc((positions + (size_t)s_characterSelectSkinCount) * sizeof(*s_expandedMembers));
	if (s_expandedEntries == NULL || s_expandedFamilies == NULL || s_expandedMembers == NULL)
	{
		// The retail grid still offers the first custom characters.
		MM_CharactersExpanded_Release();
		return;
	}
	for (int id = 0; id < CHARACTER_SELECT_RETAIL_SLOT_COUNT; id++)
	{
		if (MM_Characters_IsCharacterUnlocked((s16)id)) { MM_CharactersExpanded_AddEntry(id); }
	}
	for (int index = 0; index < s_characterSelectCustomCount; index++)
	{
		MM_CharactersExpanded_AddEntry(CHARACTER_SELECT_RETAIL_SLOT_COUNT + index);
	}
	s_expandedActive = s_characterSelectCustomCount > CHARACTER_SELECT_EXTRA_SLOT_CAPACITY || s_expandedMemberCount > s_expandedCount;
	if (!s_expandedActive) { MM_CharactersExpanded_Release(); }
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

// What a player browses: the roster, or the skin table of the family under its cursor.
struct MM_CharactersExpandedView
{
	const int *entries;
	int count;
	int cursor;
	int firstRow;
};

static struct MM_CharactersExpandedView MM_CharactersExpanded_View(int playerIndex)
{
	const struct MM_CharactersExpandedPlayer *player = &s_expandedPlayers[playerIndex];
	if (player->skinsOpen)
	{
		const struct MM_CharactersExpandedFamily *family = &s_expandedFamilies[player->cursor];
		return (struct MM_CharactersExpandedView){
			.entries = &s_expandedMembers[family->firstMember], .count = family->memberCount,
			.cursor = player->skinCursor, .firstRow = player->skinFirstRow,
		};
	}
	return (struct MM_CharactersExpandedView){
		.entries = s_expandedEntries, .count = s_expandedCount, .cursor = player->cursor, .firstRow = player->firstRow,
	};
}

static int MM_CharactersExpanded_HoveredEntry(int playerIndex)
{
	const struct MM_CharactersExpandedView view = MM_CharactersExpanded_View(playerIndex);
	return view.cursor >= 0 && view.cursor < view.count ? view.entries[view.cursor] : CRASH_BANDICOOT;
}

// Another player has confirmed this entry's character.
static bool MM_CharactersExpanded_IsEntryTaken(int entry, int playerIndex)
{
	for (int other = 0; other < GAME_TRACKER->numPlyrNextGame; other++)
	{
		if (other != playerIndex && MM_Characters_IsConfirmed(other) && MM_CharactersExpanded_HoveredEntry(other) == entry)
		{
			return true;
		}
	}
	return false;
}

// A position of the player's view another player has taken. A roster position
// is taken only once every member of its family is.
static bool MM_CharactersExpanded_IsTaken(int position, int playerIndex)
{
	if (s_expandedPlayers[playerIndex].skinsOpen)
	{
		return MM_CharactersExpanded_IsEntryTaken(MM_CharactersExpanded_View(playerIndex).entries[position], playerIndex);
	}
	const struct MM_CharactersExpandedFamily *family = &s_expandedFamilies[position];
	for (int member = 0; member < family->memberCount; member++)
	{
		if (!MM_CharactersExpanded_IsEntryTaken(s_expandedMembers[family->firstMember + member], playerIndex)) { return false; }
	}
	return true;
}

static bool MM_CharactersExpanded_IsFree(int position, void *context)
{
	return !MM_CharactersExpanded_IsTaken(position, *(const int *)context);
}

static struct CharacterSelectList MM_CharactersExpanded_List(int playerIndex)
{
	const struct MM_CharactersExpandedLayout *layout = MM_CharactersExpanded_Layout();
	return (struct CharacterSelectList){
		.count = MM_CharactersExpanded_View(playerIndex).count, .columns = layout->columns, .visibleRows = layout->visibleRows,
		.selectable = MM_CharactersExpanded_IsFree, .context = &s_expandedPlayerIDs[playerIndex],
	};
}

static void MM_CharactersExpanded_SetCursor(int playerIndex, int position)
{
	struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
	struct MM_CharactersExpandedPlayer *player = &s_expandedPlayers[playerIndex];
	int *cursor = player->skinsOpen ? &player->skinCursor : &player->cursor;
	int *firstRow = player->skinsOpen ? &player->skinFirstRow : &player->firstRow;
	*cursor = position;
	*firstRow = CharacterSelectList_ScrollTo(&list, *firstRow, position);
}

// Opens the skin table on its first free member.
static void MM_CharactersExpanded_OpenSkins(int playerIndex)
{
	struct MM_CharactersExpandedPlayer *player = &s_expandedPlayers[playerIndex];
	player->skinsOpen = true;
	player->skinFirstRow = 0;
	struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
	const int member = CharacterSelectList_NearestSelectable(&list, 0);
	MM_CharactersExpanded_SetCursor(playerIndex, member >= 0 ? member : 0);
	sdata->selectedEngineClass[playerIndex] = 0;
}

static void MM_CharactersExpanded_CloseSkins(int playerIndex)
{
	s_expandedPlayers[playerIndex].skinsOpen = false;
	sdata->selectedEngineClass[playerIndex] = 0;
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

// The list position of the family entry belongs to, or the first position.
static int MM_CharactersExpanded_FamilyPosition(int entry)
{
	for (int position = 0; position < s_expandedCount; position++)
	{
		const struct MM_CharactersExpandedFamily *family = &s_expandedFamilies[position];
		for (int member = 0; member < family->memberCount; member++)
		{
			if (s_expandedMembers[family->firstMember + member] == entry) { return position; }
		}
	}
	return 0;
}

// Places the cursor on the family of the player's current character, or the first entry.
static void MM_CharactersExpanded_RestoreCursor(int playerIndex)
{
	int entry = GAME_CHARACTER_IDS[playerIndex];
	if (CustomCharacter_IsSelected(playerIndex))
	{
		for (int index = 0; index < s_characterSelectCustomCount + s_characterSelectSkinCount; index++)
		{
			if (strcmp(sdata->customCharacters[playerIndex].identity, s_characterSelectCustomEntries[index]->identity) == 0)
			{
				entry = CHARACTER_SELECT_RETAIL_SLOT_COUNT + index;
				break;
			}
		}
	}
	s_expandedPlayers[playerIndex].firstRow = 0;
	MM_CharactersExpanded_SetCursor(playerIndex, MM_CharactersExpanded_FamilyPosition(entry));
}

// Back closes an unconfirmed player's skin table, and confirming a family with skins
// opens it; true when either consumed the input.
static bool MM_CharactersExpanded_HandleSkinButtons(int playerIndex, u32 button)
{
	struct MM_CharactersExpandedPlayer *player = &s_expandedPlayers[playerIndex];
	if (player->skinsOpen && (button & MM_CHARACTER_SELECT_INPUT_BACK) != 0)
	{
		OtherFX_Play(2, 1);
		MM_CharactersExpanded_CloseSkins(playerIndex);
		return true;
	}
	if (!player->skinsOpen && (button & MM_CHARACTER_SELECT_INPUT_CONFIRM) != 0 &&
	    s_expandedFamilies[player->cursor].memberCount > 1)
	{
		OtherFX_Play(1, 1);
		MM_CharactersExpanded_OpenSkins(playerIndex);
		return true;
	}
	return false;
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
	int cursor = MM_CharactersExpanded_View(playerIndex).cursor;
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
	if (!confirmed && !CharacterSelectList_IsSelectable(&list, MM_CharactersExpanded_View(playerIndex).cursor))
	{
		button &= ~MM_CHARACTER_SELECT_INPUT_CONFIRM;
	}
	if (confirmed || !MM_CharactersExpanded_HandleSkinButtons(playerIndex, button))
	{
		MM_Characters_HandleButtons(playerIndex, button, confirmed);
	}
	MM_GAME_BUTTON_TAPS[playerIndex] = 0;
}

// Moves an unconfirmed cursor resting on a taken position to the nearest free one;
// false when its view has none.
static bool MM_CharactersExpanded_ReleaseCursor(int playerIndex)
{
	struct CharacterSelectList list = MM_CharactersExpanded_List(playerIndex);
	int cursor = MM_CharactersExpanded_View(playerIndex).cursor;
	if (CharacterSelectList_IsSelectable(&list, cursor)) { return true; }
	int nearest = CharacterSelectList_NearestSelectable(&list, cursor);
	if (nearest < 0) { return false; }
	MM_CharactersExpanded_SetCursor(playerIndex, nearest);
	sdata->selectedEngineClass[playerIndex] = 0;
	return true;
}

// Cursors resting on a character another player has just confirmed move to the
// nearest free one; a skin table without free members closes.
static void MM_CharactersExpanded_ReleaseTaken(void)
{
	for (int playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		if (MM_Characters_IsConfirmed(playerIndex) || MM_CharactersExpanded_ReleaseCursor(playerIndex)) { continue; }
		if (s_expandedPlayers[playerIndex].skinsOpen)
		{
			MM_CharactersExpanded_CloseSkins(playerIndex);
			MM_CharactersExpanded_ReleaseCursor(playerIndex);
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

static void MM_CharactersExpanded_DrawCursor(int playerIndex, const struct MM_CharactersExpandedGrid *grid,
                                            const struct MM_CharactersExpandedView *view)
{
	struct GameTracker *gGT = GAME_TRACKER;
	RECT rect = MM_CharactersExpanded_CellRect(grid, view->cursor, view->firstRow);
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

static void MM_CharactersExpanded_DrawIcons(int playerIndex, const struct MM_CharactersExpandedGrid *grid,
                                           const struct MM_CharactersExpandedView *view, int first, int end)
{
	struct GameTracker *gGT = GAME_TRACKER;
	for (int position = first; position < end; position++)
	{
		RECT cell = MM_CharactersExpanded_CellRect(grid, position, view->firstRow);
		const Color color = MM_CharactersExpanded_IsTaken(position, playerIndex) ? s_expandedTakenColor : MM_CHARACTER_SELECT_NEUTRAL_COLOR;
		MM_RECTMENU_DRAW_POLY_GT4(LOAD_GetCharacterIcon(MM_Characters_GetReference(view->entries[position])),
		                          cell.x + FP_MULT(MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_X, grid->scale),
		                          cell.y + FP_MULT(MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y, grid->scale),
		                          &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, color, color, color, color, TRANS_50_DECAL, grid->scale);
	}
}

// The flashing box under an unconfirmed player's icon.
static void MM_CharactersExpanded_DrawHighlight(int playerIndex, const struct MM_CharactersExpandedGrid *grid,
                                               const struct MM_CharactersExpandedView *view)
{
	if (MM_Characters_IsConfirmed(playerIndex)) { return; }
	struct GameTracker *gGT = GAME_TRACKER;
	Color color;
	MM_Characters_AnimateColors((u8 *)&color, playerIndex, 0);
	color.r = MM_Characters_ScaleColor(color.r);
	color.g = MM_Characters_ScaleColor(color.g);
	color.b = MM_Characters_ScaleColor(color.b);
	RECT rect = MM_CharactersExpanded_CellRect(grid, view->cursor, view->firstRow);
	rect.x += FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_X, grid->scale);
	rect.y += FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_OFFSET_Y, grid->scale);
	rect.w = FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_W, grid->scale);
	rect.h = FP_MULT(MM_CHARACTER_SELECT_HIGHLIGHT_H, grid->scale);
	Widescreen_CompressRect(&rect);
	MM_DRAW_SOLID_BOX_WITH_PRIM_MEM(&rect, &color, gGT->backBuffer->otMem.uiOT, &gGT->backBuffer->primMem);
}

// Scrollbar right of the grid, when its rows do not all fit.
static void MM_CharactersExpanded_DrawScrollbar(const struct MM_CharactersExpandedGrid *grid,
                                               const struct MM_CharactersExpandedView *view)
{
	const struct MM_CharactersExpandedLayout *layout = grid->layout;
	RECT lastColumn = MM_CharactersExpanded_CellRect(grid, layout->columns - 1, view->firstRow);
	Widescreen_CompressRect(&lastColumn);
	const RECT bounds = {
		.x = (s16)(lastColumn.x + lastColumn.w + MM_CHARACTERS_EXPANDED_SCROLLBAR_GAP),
		.y = (s16)grid->originY,
		.w = FULLSCREEN_MENU_SCROLLBAR_WIDTH,
		.h = (s16)((layout->visibleRows - 1) * layout->rowStep + grid->cellH),
	};
	const int totalRows = (view->count + layout->columns - 1) / layout->columns;

	FullScreenMenu_DrawScrollbarInRect(&bounds, view->firstRow, layout->visibleRows, totalRows,
	                                   GAME_TRACKER->backBuffer->otMem.uiOT);
}

// Submitted top layer first: within a UI slot the last primitive is drawn first.
static void MM_CharactersExpanded_DrawGrid(int playerIndex)
{
	struct MM_CharactersExpandedGrid grid = MM_CharactersExpanded_Grid(playerIndex);
	const struct MM_CharactersExpandedView view = MM_CharactersExpanded_View(playerIndex);
	const int first = view.firstRow * grid.layout->columns;
	int end = first + grid.layout->visibleRows * grid.layout->columns;
	if (end > view.count) { end = view.count; }

	MM_CharactersExpanded_DrawScrollbar(&grid, &view);
	MM_CharactersExpanded_DrawCursor(playerIndex, &grid, &view);
	MM_CharactersExpanded_DrawIcons(playerIndex, &grid, &view, first, end);
	MM_CharactersExpanded_DrawHighlight(playerIndex, &grid, &view);
	for (int position = first; position < end; position++)
	{
		RECT cell = MM_CharactersExpanded_CellRect(&grid, position, view.firstRow);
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
