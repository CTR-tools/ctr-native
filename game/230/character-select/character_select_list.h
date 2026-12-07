#ifndef CTR_CHARACTER_SELECT_LIST_H
#define CTR_CHARACTER_SELECT_LIST_H

#include <stdbool.h>

// The expanded character select lays its entries out row by row; only the last
// row can be incomplete. Navigation wraps within a row or a column.
struct CharacterSelectList
{
	int count;
	int columns;
	int visibleRows;
	bool (*selectable)(int entry, void *context);
	void *context;
};

static inline int CharacterSelectList_Rows(const struct CharacterSelectList *list)
{
	return list->columns > 0 ? (list->count + list->columns - 1) / list->columns : 0;
}

static inline bool CharacterSelectList_IsSelectable(const struct CharacterSelectList *list, int entry)
{
	return entry >= 0 && entry < list->count && list->selectable(entry, list->context);
}

static inline int CharacterSelectList_Wrap(int value, int length)
{
	return (value % length + length) % length;
}

// Entries of row along a row, or rows that have column along a column.
static inline int CharacterSelectList_LineLength(const struct CharacterSelectList *list, int row, int column, bool horizontal)
{
	if (horizontal)
	{
		int remaining = list->count - row * list->columns;
		return remaining < list->columns ? remaining : list->columns;
	}
	return (list->count - column + list->columns - 1) / list->columns;
}

// The next selectable entry in direction, wrapping around; entry itself when there is none.
// Rows wrap over the rows and always change by one: a row too short for the current column
// is entered at its last entry.
static inline int CharacterSelectList_Move(const struct CharacterSelectList *list, int entry, int direction)
{
	if (entry < 0 || entry >= list->count || list->columns <= 0) { return entry; }
	bool horizontal = direction == CHARACTER_SELECT_DIR_LEFT || direction == CHARACTER_SELECT_DIR_RIGHT;
	int step = direction == CHARACTER_SELECT_DIR_LEFT || direction == CHARACTER_SELECT_DIR_UP ? -1 : 1;
	int row = entry / list->columns;
	int column = entry % list->columns;
	int length = horizontal ? CharacterSelectList_LineLength(list, row, column, true) : CharacterSelectList_Rows(list);
	int position = horizontal ? column : row;
	for (int moved = 1; moved < length; moved++)
	{
		position = CharacterSelectList_Wrap(position + step, length);
		int candidate = row * list->columns + position;
		if (!horizontal)
		{
			int rowLength = CharacterSelectList_LineLength(list, position, column, true);
			candidate = position * list->columns + (column < rowLength ? column : rowLength - 1);
		}
		if (CharacterSelectList_IsSelectable(list, candidate)) { return candidate; }
	}
	return entry;
}

// The selectable entry closest to entry in list order, preferring later entries
// at equal distance; -1 when none is selectable.
static inline int CharacterSelectList_NearestSelectable(const struct CharacterSelectList *list, int entry)
{
	if (CharacterSelectList_IsSelectable(list, entry)) { return entry; }
	for (int distance = 1; distance < list->count; distance++)
	{
		if (CharacterSelectList_IsSelectable(list, entry + distance)) { return entry + distance; }
		if (CharacterSelectList_IsSelectable(list, entry - distance)) { return entry - distance; }
	}
	return -1;
}

// The first visible row after scrolling the least needed to show entry's row.
static inline int CharacterSelectList_ScrollTo(const struct CharacterSelectList *list, int firstRow, int entry)
{
	int lastFirstRow = CharacterSelectList_Rows(list) - list->visibleRows;
	if (lastFirstRow < 0) { lastFirstRow = 0; }
	if (entry >= 0 && entry < list->count && list->columns > 0 && list->visibleRows > 0)
	{
		int row = entry / list->columns;
		if (row < firstRow) { firstRow = row; }
		if (row >= firstRow + list->visibleRows) { firstRow = row - list->visibleRows + 1; }
	}
	return firstRow < 0 ? 0 : firstRow > lastFirstRow ? lastFirstRow : firstRow;
}

#endif
