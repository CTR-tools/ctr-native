#include <common.h>

#ifndef CTR_NATIVE_MM_FULLSCREEN_MENU_C
#define CTR_NATIVE_MM_FULLSCREEN_MENU_C

#include <stdio.h>

// ================= shared full-screen menu layout and navigation =================
//
// Any menu that is a full-screen box: an opaque frame, a title, and a scrolling list of
// label and value pairs.

// The box the menu sits in: the title screen's menus cast a drop shadow, the pause
// menu's are flat. Screens opened from either follow the menu they came from so they
// look like a sibling of the rows beside them.
enum
{
	FULLSCREEN_MENU_DRAW_STYLE_SHADED = 0,
	FULLSCREEN_MENU_DRAW_STYLE_FLAT = 4,
};

// Row geometry.
#define FULLSCREEN_MENU_TITLE_X     0x100
#define FULLSCREEN_MENU_MAIN_X      0x180
#define FULLSCREEN_MENU_TITLE_Y     0x18
#define FULLSCREEN_MENU_CENTER_Y    0x6C
#define FULLSCREEN_MENU_ROW_START_Y 0x3C
#define FULLSCREEN_MENU_ROW_SPACING 0x0E
#define FULLSCREEN_MENU_CONTENT_X   0x20
#define FULLSCREEN_MENU_CONTENT_W   0x1C0
#define FULLSCREEN_MENU_ROW_PADDING 8
#define FULLSCREEN_MENU_LABEL_X     (FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_ROW_PADDING)
#define FULLSCREEN_MENU_VALUE_X     (FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_CONTENT_W - FULLSCREEN_MENU_ROW_PADDING)

// Vertically centres FONT_SMALL hints alongside a FONT_BIG title.
#define FULLSCREEN_MENU_TITLE_BASELINE_NUDGE_Y \
	((data.font_charPixHeight[FONT_BIG] - data.font_charPixHeight[FONT_SMALL]) / 2)

// Rows visible at once; the rest are reached by scrolling.
#define FULLSCREEN_MENU_MAX_VISIBLE_ROWS 11

// Centred layout for section lists and settings lists, sized to the content row count.
static int FullScreenMenu_VisibleRows(int numRows);
static int FullScreenMenu_Height(int numRows);
static int FullScreenMenu_TitleY(int numRows);

// Matches the box of the menu that opened the screen; flat until a caller says otherwise.
static int s_frameDrawStyle = FULLSCREEN_MENU_DRAW_STYLE_FLAT;

static inline void FullScreenMenu_SetShadedFrame(bool shaded)
{
	s_frameDrawStyle = shaded ? FULLSCREEN_MENU_DRAW_STYLE_SHADED : FULLSCREEN_MENU_DRAW_STYLE_FLAT;
}

// Vertical centre of content-sized frames. A screen that reserves part of the
// display for something else moves its frame, then restores the default.
static int s_frameCenterY = FULLSCREEN_MENU_CENTER_Y;

static inline void FullScreenMenu_SetCenterY(int centerY)
{
	s_frameCenterY = centerY;
}

// Background, separator and the highlighted row. Shared so that every screen of this kind
// sits in the same box, whichever menu it belongs to.
//
// Note the OT draws back to front: a primitive added later sits behind the ones already
// in the list, which is why the frame can be drawn after every row and still leave the
// text visible.
// Distance from the content to the frame's outer edge.
#define FULLSCREEN_MENU_FRAME_MARGIN 6

static void FullScreenMenu_DrawFrame(int numRows)
{
	struct RectMenu frame = {
		.stringIndexTitle = LNG_OPTIONS,
		.state = USE_SMALL_FONT | BIG_TEXT_IN_TITLE,
		.drawStyle = s_frameDrawStyle,
	};
	RECT bounds = {FULLSCREEN_MENU_CONTENT_X - FULLSCREEN_MENU_FRAME_MARGIN, FullScreenMenu_TitleY(numRows) - 4,
	               FULLSCREEN_MENU_CONTENT_W + 2 * FULLSCREEN_MENU_FRAME_MARGIN, FullScreenMenu_Height(numRows)};
	RECTMENU_DrawFullRect(&frame, &bounds);
}

static void FullScreenMenu_DrawRowHighlight(struct GameTracker *gGT, uint32_t *ot, int y)
{
	RECT sel = {FULLSCREEN_MENU_CONTENT_X, y - 2, FULLSCREEN_MENU_CONTENT_W, 0x0C};
	CTR_Box_DrawClearBox(&sel, &sdata->menuRowHighlight_Normal, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);
}

// The screen's title, centred above the rows. Every screen draws one, so the font, the
// colour and the column are written once here rather than per screen.
static void FullScreenMenu_DrawTitle(const char *title, int numRows, int nudgeY, uint32_t *ot)
{
	DecalFont_DrawLineOT((char *)title, FULLSCREEN_MENU_TITLE_X, FullScreenMenu_TitleY(numRows) + nudgeY, FONT_BIG, JUSTIFY_CENTER | ORANGE, ot);
}

/* Keep the end of the edited text visible and underline its last character. */
static inline void FullScreenMenu_DrawEditableText(const char *text, int width, int x, int y,
                                                  int font, int justify, int color, uint32_t *ot)
{
	while (*text != '\0' && DecalFont_GetLineWidth((char *)text, font) > width)
	{
		text++;
	}
	int cursorX = x;
	if (justify == JUSTIFY_CENTER) { cursorX += DecalFont_GetLineWidth((char *)text, font) / 2; }
	DecalFont_DrawLineOT((char *)text, x, y, font, justify | color, ot);
	enum { CURSOR_PERIOD = 30, CURSOR_VISIBLE = 15, CURSOR_OFFSET_Y = 3 };
	if ((unsigned int)sdata->frameCounter % CURSOR_PERIOD < CURSOR_VISIBLE)
	{
		DecalFont_DrawLineOT("_", cursorX, y + CURSOR_OFFSET_Y, font, JUSTIFY_RIGHT | ORANGE, ot);
	}
}

static inline void FullScreenMenu_DrawEditableTitle(const char *text, int numRows, uint32_t *ot)
{
	FullScreenMenu_DrawEditableText(text, FULLSCREEN_MENU_CONTENT_W - 2 * FULLSCREEN_MENU_ROW_PADDING,
	                                FULLSCREEN_MENU_TITLE_X, FullScreenMenu_TitleY(numRows),
	                                FONT_BIG, JUSTIFY_CENTER, ORANGE, ot);
}

// A row's label, in the left column. Shared so a row looks the same whichever screen it is
// on; the value beside it is left to the caller, because what a value looks like is what
// separates one kind of row from another.
static void FullScreenMenu_DrawRowLabel(const char *label, int y, uint32_t *ot)
{
	DecalFont_DrawLineOT((char *)label, FULLSCREEN_MENU_LABEL_X, y, FONT_SMALL, ORANGE, ot);
}

// Whether the row under the cursor was drawn greyed out on the last frame. The row's own draw
// callback decides, so the screen needs no second rule to tell that an attempt to use it is refused.
// The row and frame it was drawn on are kept so that a cursor moved elsewhere, or a screen drawn
// some other way, never inherits it.
static bool s_drawingSelectedRow;
static bool s_selectedRowDisabled;
static int s_drawnSelectedRow = -1;
static int s_drawnFrame;

// Set by NavTapped for the frame it ran in, for Confirm to reject the same row.
static bool s_rowRefused;
static int s_rowRefusedFrame;

static inline bool FullScreenMenu_RowRefused(void)
{
	return s_rowRefused && s_rowRefusedFrame == sdata->frameCounter;
}

// A row that cannot be used right now has its label greyed out.
static inline void FullScreenMenu_DrawRowLabelEnabled(const char *label, bool enabled, int y, uint32_t *ot)
{
	if (s_drawingSelectedRow)
	{
		s_selectedRowDisabled = !enabled;
	}

	DecalFont_DrawLineOT((char *)label, FULLSCREEN_MENU_LABEL_X, y, FONT_SMALL, enabled ? ORANGE : GRAY, ot);
}

// ================= option rows: for menus that edit settings =================

// ================= value column =================
//
// Everything that can sit in the value column goes through here, so the column, the font
// and the colour are written once. What a value looks like is the only thing that differs
// between rows, and that is what these four are for.

// A piece of text: an option's name, or what a row that has no number of its own shows.
static void FullScreenMenu_DrawValueTextColored(const char *text, int y, int color, uint32_t *ot)
{
	DecalFont_DrawLineOT((char *)text, FULLSCREEN_MENU_VALUE_X, y, FONT_SMALL, JUSTIFY_RIGHT | color, ot);
}

static void FullScreenMenu_DrawValueText(const char *text, int y, uint32_t *ot)
{
	FullScreenMenu_DrawValueTextColored(text, y, WHITE, ot);
}

static inline void FullScreenMenu_DrawEditableValue(const char *text, int width, int y, uint32_t *ot)
{
	FullScreenMenu_DrawEditableText(text, width, FULLSCREEN_MENU_VALUE_X, y, FONT_SMALL, JUSTIFY_RIGHT, WHITE, ot);
}

static void FullScreenMenu_DrawOnOffColored(bool on, int y, int color, uint32_t *ot)
{
	FullScreenMenu_DrawValueTextColored(LANG_GetString(on ? LNG_EXPANDED_ON : LNG_EXPANDED_OFF), y, color, ot);
}

static void FullScreenMenu_DrawOnOff(bool on, int y, uint32_t *ot)
{
	FullScreenMenu_DrawOnOffColored(on, y, WHITE, ot);
}

// A number with a unit after it, for a setting that is not a percentage: seconds, frames,
// megabytes. The unit is what tells two settings apart when both are plain numbers.
static void FullScreenMenu_DrawValueWithSuffixColored(int value, const char *suffix, int y, int color, uint32_t *ot)
{
	char text[16];

	snprintf(text, sizeof(text), "%d%s", value, suffix);
	FullScreenMenu_DrawValueTextColored(text, y, color, ot);
}

static void FullScreenMenu_DrawValueWithSuffix(int value, const char *suffix, int y, uint32_t *ot)
{
	FullScreenMenu_DrawValueWithSuffixColored(value, suffix, y, WHITE, ot);
}

static inline void FullScreenMenu_DrawPercentColored(int percent, int y, int color, uint32_t *ot)
{
	FullScreenMenu_DrawValueWithSuffixColored(percent, "%", y, color, ot);
}

static inline void FullScreenMenu_DrawPercent(int percent, int y, uint32_t *ot)
{
	FullScreenMenu_DrawPercentColored(percent, y, WHITE, ot);
}

// A held button repeats after a short delay, so one press moves a single step and holding
// runs through a value's range or a list at a pace that can be seen.
#define FULLSCREEN_MENU_HOLD_DELAY_FRAMES 12
#define FULLSCREEN_MENU_STEP_REPEAT_FRAMES 3
#define FULLSCREEN_MENU_REPEAT_BUTTONS (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_L1 | BTN_R1 | BTN_L2 | BTN_R2)

// The buttons of `mask` that are held and due to repeat this frame. Takes the held buttons
// rather than a pad. The hold is timed once per frame, by whichever caller comes first, so
// any number of callers can ask about different buttons. A gap of frames restarts the delay.
static u32 FullScreenMenu_HeldRepeat(u32 held, u32 mask)
{
	static u32 s_heldButtons;
	static int s_heldFrames;
	static int s_timedFrame = -1;

	if (s_timedFrame != (int)sdata->frameCounter)
	{
		const u32 heldNow = held & FULLSCREEN_MENU_REPEAT_BUTTONS;

		const bool continuous = (int)sdata->frameCounter - s_timedFrame <= 1;

		s_timedFrame = (int)sdata->frameCounter;
		s_heldFrames = continuous && heldNow == s_heldButtons ? s_heldFrames + 1 : 0;
		s_heldButtons = heldNow;
	}

	const int framesPastDelay = s_heldFrames - FULLSCREEN_MENU_HOLD_DELAY_FRAMES;
	if (framesPastDelay < 0 || framesPastDelay % FULLSCREEN_MENU_STEP_REPEAT_FRAMES != 0)
	{
		return 0;
	}

	return s_heldButtons & mask;
}

// Applies one clamped step. Reports whether the value moved, so a caller can commit only
// on a real change instead of once per frame while a direction is held.
static bool FullScreenMenu_OptionStep(int *value, int direction, int min, int max, int step)
{
	const int before = *value;
	int wanted = before + (direction * step);

	if (wanted < min)
	{
		wanted = min;
	}
	else if (wanted > max)
	{
		wanted = max;
	}

	*value = wanted;

	return *value != before;
}

// The sound of moving the cursor, also made by a value that steps.
static inline void FullScreenMenu_PlayMoveSound(void)
{
	OtherFX_Play(0, 1);
}

// The sound of a toggle or choice that just changed: Confirm's own, or the cursor's for the
// directions.
static inline void FullScreenMenu_PlayChoiceSound(u32 tapped)
{
	OtherFX_Play((tapped & (BTN_CROSS | BTN_CIRCLE)) != 0 ? 1 : 0, 1);
}

// Which way a choice moves for these tapped buttons: Left goes back, Right and the confirm
// buttons go forward, and 0 when none was pressed.
static inline int FullScreenMenu_ChoiceDirection(u32 tapped)
{
	return (tapped & BTN_LEFT) != 0 ? -1 : (tapped & (BTN_RIGHT | BTN_CROSS | BTN_CIRCLE)) != 0;
}

// The choice `direction` steps from `value` in a list of `count`, wrapping at either end.
static inline int FullScreenMenu_CycleChoice(int value, int count, int direction)
{
	if (count <= 0)
	{
		return value;
	}

	return ((value + direction) % count + count) % count;
}

// Steps a value when `button` was tapped, or held long enough to repeat, this frame, and
// makes the move sound when it moved. Reports whether the value moved.
static bool FullScreenMenu_OptionStepButton(int *value, u32 tapped, u32 held, u32 button, int direction,
                                            int min, int max, int step)
{
	if (((tapped | FullScreenMenu_HeldRepeat(held, button)) & button) == 0 ||
	    !FullScreenMenu_OptionStep(value, direction, min, max, step))
	{
		return false;
	}

	FullScreenMenu_PlayMoveSound();

	return true;
}

// Left and Right step a value down and up. Reports whether it moved.
static bool FullScreenMenu_OptionAdjust(int *value, u32 tapped, u32 held, int min, int max, int step)
{
	return FullScreenMenu_OptionStepButton(value, tapped, held, BTN_LEFT, -1, min, max, step) ||
	       FullScreenMenu_OptionStepButton(value, tapped, held, BTN_RIGHT, 1, min, max, step);
}

// ================= shared list navigation =================

static int FullScreenMenu_ScrollLimit(const struct FullScreenMenu_Scroll *scroll)
{
	return scroll->visibleRows > 0 ? scroll->visibleRows : FULLSCREEN_MENU_MAX_VISIBLE_ROWS;
}

// Items a grouped list shows at once, when each item is `itemHeight` pixels tall.
static int FullScreenMenu_GroupedPageItems(int itemHeight)
{
	const int items = FULLSCREEN_MENU_MAX_VISIBLE_ROWS * FULLSCREEN_MENU_ROW_SPACING / itemHeight;
	return items > 0 ? items : 1;
}

// Navigation state for a grouped list, so page jumps match the items it shows.
static inline struct FullScreenMenu_Scroll FullScreenMenu_GroupedScroll(int itemHeight)
{
	return (struct FullScreenMenu_Scroll){.visibleRows = FullScreenMenu_GroupedPageItems(itemHeight)};
}

// Rows the list shows at once, which also size its frame.
static int FullScreenMenu_ScrollRows(const struct FullScreenMenu_Scroll *scroll, int numRows)
{
	const int limit = FullScreenMenu_ScrollLimit(scroll);
	return numRows < limit ? numRows : limit;
}

// First visible row, given the current selection and how many rows there are.
static int FullScreenMenu_ScrollOffsetFor(const struct FullScreenMenu_Scroll *scroll, int selected, int numRows)
{
	const int limit = FullScreenMenu_ScrollLimit(scroll);
	int offset = scroll->offset;

	if (selected < offset)
	{
		offset = selected;
	}
	else if (selected >= offset + limit)
	{
		offset = selected - limit + 1;
	}

	if (offset > numRows - limit)
	{
		offset = numRows - limit;
	}

	if (offset < 0)
	{
		offset = 0;
	}

	return offset;
}

// Row a screen should stop on, for a list of this many rows. Keeps the selection inside
// the list even when a row it was pointing at has just gone away.
static int FullScreenMenu_ClampRow(int selected, int numRows)
{
	if (numRows <= 0)
	{
		return 0;
	}

	if (selected < 0)
	{
		return 0;
	}

	if (selected > numRows - 1)
	{
		return numRows - 1;
	}

	return selected;
}

// Where the list ends on screen: the last visible row, clamped to the end of the list so
// a short list does not report rows that are not there.
static int FullScreenMenu_VisibleEnd(const struct FullScreenMenu_Scroll *scroll, int numRows)
{
	int end = scroll->offset + FullScreenMenu_ScrollLimit(scroll);

	if (end > numRows)
	{
		end = numRows;
	}

	return end;
}

static int FullScreenMenu_VisibleRows(int numRows)
{
	return numRows < FULLSCREEN_MENU_MAX_VISIBLE_ROWS ? numRows : FULLSCREEN_MENU_MAX_VISIBLE_ROWS;
}

static int FullScreenMenu_Height(int numRows)
{
	return data.font_charPixHeight[FONT_BIG] + 9 +
	       FullScreenMenu_VisibleRows(numRows) * FULLSCREEN_MENU_ROW_SPACING + 8;
}

// Title centred vertically inside the content-sized frame. Row Ys start right below it.
static int FullScreenMenu_TitleY(int numRows)
{
	return s_frameCenterY - FullScreenMenu_Height(numRows) / 2 + 4;
}

// Where a picture of the given proportions sits in the title row: the space between
// the frame's top border and the separator below the title, with an equal gap on both sides, against the right edge, so it
// needs no draw order of its own.
enum { FULLSCREEN_MENU_FRAME_BORDER = 2, FULLSCREEN_MENU_TITLE_SEPARATOR_OFFSET = 6, FULLSCREEN_MENU_FRAME_TOP_OFFSET = 4, FULLSCREEN_MENU_TITLE_SLOT_GAP = 1 };

static inline RECT FullScreenMenu_TitleSlot(int numRows, int sourceWidth, int sourceHeight)
{
	const int top = FullScreenMenu_TitleY(numRows) - FULLSCREEN_MENU_FRAME_TOP_OFFSET + FULLSCREEN_MENU_FRAME_BORDER +
	                FULLSCREEN_MENU_TITLE_SLOT_GAP;
	const int separator = FullScreenMenu_TitleY(numRows) - FULLSCREEN_MENU_FRAME_TOP_OFFSET +
	                      FULLSCREEN_MENU_TITLE_SEPARATOR_OFFSET + data.font_charPixHeight[FONT_BIG];
	const int height = separator - FULLSCREEN_MENU_TITLE_SLOT_GAP - top;
	const int width = sourceWidth * height / sourceHeight;
	return (RECT){FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_CONTENT_W - width - FULLSCREEN_MENU_ROW_PADDING, top, width, height};
}

// Y of the row at visible index `i`, counted from the top of the list.
static int FullScreenMenu_RowY(int i, int numRows)
{
	return FullScreenMenu_TitleY(numRows) + data.font_charPixHeight[FONT_BIG] + 9 +
	       i * FULLSCREEN_MENU_ROW_SPACING;
}

// Moves the selection by one row, wrapping at either end, and follows it with the scroll
// so the selected row is always on screen. One direction per press, so holding does not
// run: lists step per tap, unlike a value's Left/Right, which runs on a timer.
static int FullScreenMenu_MoveRow(struct FullScreenMenu_Scroll *scroll, int selected, int direction, int numRows)
{
	if (numRows <= 0)
	{
		return 0;
	}

	if (direction < 0)
	{
		selected = (selected > 0) ? selected - 1 : numRows - 1;
	}
	else
	{
		selected = (selected < numRows - 1) ? selected + 1 : 0;
	}

	scroll->offset = FullScreenMenu_ScrollOffsetFor(scroll, selected, numRows);

	return selected;
}

// Moves the selection by one page, stopping at either end instead of wrapping, and follows
// it with the scroll. Reports whether the selection moved.
static bool FullScreenMenu_MovePage(struct FullScreenMenu_Scroll *scroll, s16 *selected, int direction, int numRows)
{
	const int before = *selected;
	int target = before + direction * FullScreenMenu_ScrollLimit(scroll);

	if (target > numRows - 1)
	{
		target = numRows - 1;
	}

	if (target < 0)
	{
		target = 0;
	}

	*selected = (s16)target;
	scroll->offset = FullScreenMenu_ScrollOffsetFor(scroll, target, numRows);

	return target != before;
}

// ================= settings list =================
//
// Row metadata and value operations, independent of how a screen stores its settings.

enum FullScreenMenu_RowKind
{
	FULLSCREEN_ROW_TOGGLE, // ON or OFF
	FULLSCREEN_ROW_CHOICE, // one name out of a list
	FULLSCREEN_ROW_STEP,   // a number in a range, drawn with a unit
	FULLSCREEN_ROW_ACTION, // no value of its own; the screen answers it
};

struct FullScreenMenu_Row
{
	const char *label;
	enum FullScreenMenu_RowKind kind;
	const int *choiceLabels;    // FULLSCREEN_ROW_CHOICE text IDs, one per choice
	int numChoices;             // FULLSCREEN_ROW_CHOICE
	int min;                    // FULLSCREEN_ROW_STEP
	int max;                    // FULLSCREEN_ROW_STEP
	int step;                   // FULLSCREEN_ROW_STEP
	const char *suffix;         // FULLSCREEN_ROW_STEP unit
};

static inline void FullScreenMenu_DrawRowValue(const struct FullScreenMenu_Row *row, int value, int y, uint32_t *ot)
{
	switch (row->kind)
	{
	case FULLSCREEN_ROW_TOGGLE:
		FullScreenMenu_DrawOnOff(value != 0, y, ot);
		break;

	case FULLSCREEN_ROW_CHOICE:
	{
		// A value outside the list shows the first name, so a setting restored from a file cannot leave its row blank.
		const bool inList = value >= 0 && value < row->numChoices;

		if (row->choiceLabels != NULL && row->numChoices > 0)
		{
			FullScreenMenu_DrawValueText(LANG_GetString(row->choiceLabels[inList ? value : 0]), y, ot);
		}
		break;
	}

	case FULLSCREEN_ROW_STEP:
		FullScreenMenu_DrawValueWithSuffix(value, row->suffix, y, ot);
		break;

	case FULLSCREEN_ROW_ACTION:
		// An action row has no value to put in the column.
		break;
	}
}

// What a direction does to a row that holds a value. A toggle flips and a choice moves to the
// next or previous name, round the end of the list. Reports whether the value moved.
static inline bool FullScreenMenu_RowChange(const struct FullScreenMenu_Row *row, int *value, int direction)
{
	switch (row->kind)
	{
	case FULLSCREEN_ROW_TOGGLE:
		*value = (*value != 0) ? 0 : 1;
		return true;

	case FULLSCREEN_ROW_CHOICE:
		if (row->numChoices <= 0)
		{
			return false;
		}

		*value = FullScreenMenu_CycleChoice(*value, row->numChoices, direction);
		return true;

	case FULLSCREEN_ROW_STEP:
	case FULLSCREEN_ROW_ACTION:
		return false;
	}

	return false;
}

// What the directions do to a row: a range steps, and holding runs it; a toggle or a choice
// changes once per tap. Reports whether the value moved.
static inline bool FullScreenMenu_RowAdjust(const struct FullScreenMenu_Row *row, int *value, u32 tapped, u32 held)
{
	if (row->kind == FULLSCREEN_ROW_STEP)
	{
		return FullScreenMenu_OptionAdjust(value, tapped, held, row->min, row->max, row->step);
	}

	const int direction = (tapped & (BTN_LEFT | BTN_RIGHT)) != 0 ? FullScreenMenu_ChoiceDirection(tapped) : 0;

	if (direction == 0 || !FullScreenMenu_RowChange(row, value, direction))
	{
		return false;
	}

	FullScreenMenu_PlayMoveSound();

	return true;
}

// Keeps the selection inside the list and the list scrolled to it, for when rows have been
// added or taken away since the last frame.
static void FullScreenMenu_FollowScroll(struct FullScreenMenu_Scroll *scroll, s16 *selected, int numRows)
{
	*selected = (s16)FullScreenMenu_ClampRow(*selected, numRows);
	scroll->offset = FullScreenMenu_ScrollOffsetFor(scroll, *selected, numRows);
}

// ================= driving a full-screen list =================

// A menu that `proc` drives and draws by itself.
static inline struct RectMenu FullScreenMenu_Create(void (*proc)(struct RectMenu *menu))
{
	return (struct RectMenu){.stringIndexTitle = RECTMENU_STRING_NONE, .state = EXECUTE_FUNCPTR | DISABLE_INPUT_ALLOW_FUNCPTRS, .funcPtr = proc};
}

// Holding Up, Down, L2 or R2 keeps navigating, like a held value keeps stepping.
#define FULLSCREEN_MENU_NAV_BUTTONS (BTN_UP | BTN_DOWN | BTN_L2 | BTN_R2)

static inline u32 FullScreenMenu_NavWithRepeat(u32 tapped, u32 held)
{
	return tapped | FullScreenMenu_HeldRepeat(held, FULLSCREEN_MENU_NAV_BUTTONS);
}

static void FullScreenMenu_NavTapped(u32 buttons, struct FullScreenMenu_Scroll *scroll, s16 *selected, int numRows)
{
	buttons |= FullScreenMenu_HeldRepeat((u32)sdata->AnyPlayerHold, FULLSCREEN_MENU_NAV_BUTTONS);

	s_rowRefused = s_selectedRowDisabled && *selected == s_drawnSelectedRow && sdata->frameCounter - s_drawnFrame <= 1;
	s_rowRefusedFrame = sdata->frameCounter;
	if (s_rowRefused && (buttons & (BTN_LEFT | BTN_RIGHT | BTN_CROSS | BTN_CIRCLE)) != 0)
	{
		OtherFX_Play(MENU_SFX_LOCKED, 1);
	}

	FullScreenMenu_FollowScroll(scroll, selected, numRows);

	if ((buttons & BTN_UP) != 0)
	{
		*selected = (s16)FullScreenMenu_MoveRow(scroll, *selected, -1, numRows);
		FullScreenMenu_PlayMoveSound();
	}

	if ((buttons & BTN_DOWN) != 0)
	{
		*selected = (s16)FullScreenMenu_MoveRow(scroll, *selected, 1, numRows);
		FullScreenMenu_PlayMoveSound();
	}

	if ((buttons & (BTN_L2 | BTN_R2)) != 0)
	{
		const int direction = (buttons & BTN_R2) != 0 ? 1 : -1;

		if (FullScreenMenu_MovePage(scroll, selected, direction, numRows))
		{
			FullScreenMenu_PlayMoveSound();
		}
	}
}

static inline void FullScreenMenu_NavScroll(struct GamepadBuffer *pad, struct FullScreenMenu_Scroll *scroll, s16 *selected, int numRows)
{
	FullScreenMenu_NavTapped(FullScreenMenu_NavWithRepeat((u32)pad->buttonsTapped, (u32)pad->buttonsHeldCurrFrame), scroll, selected, numRows);
}

// Submit prompts before other menu primitives so they appear in front of them.
static inline void FullScreenMenu_DrawPrompt(const char *text, uint32_t *ot)
{
	int y = SCREEN_HEIGHT - data.font_charPixHeight[FONT_SMALL] - 4;
	int height = DecalFont_DrawMultiLine((char *)text, 0x100, y, 400, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	RECT rect = {-10, y - 4, 0x214, height + 8};
	RECTMENU_DrawInnerRect(&rect, 4, ot);
}

static inline bool FullScreenMenu_Confirm(u32 tapped)
{
	// A refused row has its own sound, played by NavTapped.
	if ((tapped & (BTN_CROSS | BTN_CIRCLE)) == 0 || FullScreenMenu_RowRefused())
	{
		return false;
	}
	OtherFX_Play(1, 1);
	return true;
}

static inline bool FullScreenMenu_Back(u32 tapped)
{
	if ((tapped & (BTN_TRIANGLE | BTN_START)) == 0)
	{
		return false;
	}
	OtherFX_Play(2, 1);
	return true;
}

// Menus supply row content; clipping, placement and highlighting stay shared.
typedef void (*FullScreenMenu_DrawRow)(const void *context, int row, int y, bool selected, uint32_t *ot);

// Starts the rows of a screen: the selected row counts as usable until one is drawn greyed out.
static void FullScreenMenu_BeginRowDraw(int selected)
{
	s_selectedRowDisabled = false;
	s_drawnSelectedRow = selected;
	s_drawnFrame = sdata->frameCounter;
}

// Draws one row, noting whether the selected one is greyed out.
static void FullScreenMenu_CallDrawRow(FullScreenMenu_DrawRow drawRow, const void *context, int row, int y,
                                       bool selected, uint32_t *ot)
{
	s_drawingSelectedRow = selected;
	drawRow(context, row, y, selected, ot);
	s_drawingSelectedRow = false;
}

static inline void FullScreenMenu_DrawTextListRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	const char *const *labels = context;
	(void)selected;
	FullScreenMenu_DrawRowLabel(labels[row], y, ot);
}

// ================= scrollbar =================
//
// Shown only when a list has more entries than fit. The thumb is the font's orange gradient,
// the track is dark grey, and a black outline surrounds both.
#define FULLSCREEN_MENU_SCROLLBAR_WIDTH 3
#define FULLSCREEN_MENU_SCROLLBAR_OUTLINE 1
#define FULLSCREEN_MENU_SCROLLBAR_MIN_THUMB_HEIGHT 6
// The frame extends this far past the content on each side.

static const Color s_scrollbarTrackColor = COLOR_CODE_PACKED_INIT(0x303030);
static const Color s_scrollbarOutlineColor = COLOR_CODE_PACKED_INIT(0x000000);

// Draws a scrollbar whose track fills `bounds`. The thumb covers the `visibleCount` entries
// shown out of `totalCount`, starting at `firstVisible`.
static void FullScreenMenu_DrawScrollbarInRect(const RECT *bounds, int firstVisible, int visibleCount, int totalCount,
                                               uint32_t *ot)
{
	if (totalCount <= visibleCount)
	{
		return;
	}

	int thumbHeight = bounds->h * visibleCount / totalCount;
	if (thumbHeight < FULLSCREEN_MENU_SCROLLBAR_MIN_THUMB_HEIGHT)
	{
		thumbHeight = FULLSCREEN_MENU_SCROLLBAR_MIN_THUMB_HEIGHT;
	}
	const int hiddenCount = totalCount - visibleCount;
	const int thumbTravel = bounds->h - thumbHeight;

	RECT track = *bounds;
	RECT thumb = *bounds;
	thumb.y = (s16)(bounds->y + thumbTravel * firstVisible / hiddenCount);
	thumb.h = (s16)thumbHeight;
	RECT outline = {
		.x = (s16)(bounds->x - FULLSCREEN_MENU_SCROLLBAR_OUTLINE),
		.y = (s16)(bounds->y - FULLSCREEN_MENU_SCROLLBAR_OUTLINE),
		.w = (s16)(bounds->w + 2 * FULLSCREEN_MENU_SCROLLBAR_OUTLINE),
		.h = (s16)(bounds->h + 2 * FULLSCREEN_MENU_SCROLLBAR_OUTLINE),
	};

	const Color *fontGradient = (const Color *)data.ptrColor[ORANGE];
	const Color thumbTop = ColorCode_Load(&fontGradient[0]);
	const Color thumbBottom = ColorCode_Load(&fontGradient[2]);
	struct PrimMem *primMem = &sdata->gGT->backBuffer->primMem;

	// Submitted top layer first: within a slot the last primitive is drawn first.
	CTR_Box_DrawGradientBox(&thumb, &thumbTop, &thumbBottom, ot, primMem);
	CTR_Box_DrawSolidBox(&track, &s_scrollbarTrackColor, ot, primMem);
	CTR_Box_DrawSolidBox(&outline, &s_scrollbarOutlineColor, ot, primMem);
}

// The scrollbar of a full-screen list, over the frame's right border. `listRows` is how many
// rows the list occupies on screen, which sets the track's height.
static void FullScreenMenu_DrawScrollbar(int firstVisible, int visibleCount, int totalCount, int listRows, uint32_t *ot)
{
	const RECT bounds = {
		.x = FULLSCREEN_MENU_CONTENT_X + FULLSCREEN_MENU_CONTENT_W + FULLSCREEN_MENU_FRAME_MARGIN - FULLSCREEN_MENU_SCROLLBAR_WIDTH,
		.y = (s16)(FullScreenMenu_RowY(0, listRows) - 2),
		.w = FULLSCREEN_MENU_SCROLLBAR_WIDTH,
		.h = (s16)(listRows * FULLSCREEN_MENU_ROW_SPACING),
	};

	FullScreenMenu_DrawScrollbarInRect(&bounds, firstVisible, visibleCount, totalCount, ot);
}

static void FullScreenMenu_DrawRows(const struct FullScreenMenu_Scroll *scroll, int numRows, int selected,
                                   FullScreenMenu_DrawRow drawRow, const void *context,
                                   struct GameTracker *gGT, uint32_t *ot)
{
	const int visibleEnd = FullScreenMenu_VisibleEnd(scroll, numRows);
	const int layoutRows = FullScreenMenu_ScrollRows(scroll, numRows);

	// Submitted before the highlight so it is emitted after it, on top.
	FullScreenMenu_DrawScrollbar(scroll->offset, layoutRows, numRows, layoutRows, ot);

	FullScreenMenu_BeginRowDraw(selected);

	for (int i = scroll->offset; i < visibleEnd; i++)
	{
		const int y = FullScreenMenu_RowY(i - scroll->offset, layoutRows);

		FullScreenMenu_CallDrawRow(drawRow, context, i, y, i == selected, ot);

		if (i == selected)
		{
			FullScreenMenu_DrawRowHighlight(gGT, ot, y);
		}
	}
}

static void FullScreenMenu_DrawScreen(const char *title, int nudgeY, const struct FullScreenMenu_Scroll *scroll,
                                     int numRows, int selected, FullScreenMenu_DrawRow drawRow, const void *context,
                                     struct GameTracker *gGT, uint32_t *ot)
{
	const int layoutRows = FullScreenMenu_ScrollRows(scroll, numRows);
	FullScreenMenu_DrawTitle(title, layoutRows, nudgeY, ot);
	FullScreenMenu_DrawRows(scroll, numRows, selected, drawRow, context, gGT, ot);
	FullScreenMenu_DrawFrame(layoutRows);
}

// Large, content-sized section list: title menus sit right, pause menus centre.
static inline void FullScreenMenu_DrawSectionScreenMarked(const char *title, const char *const *labels,
                                            const struct FullScreenMenu_Scroll *scroll,
                                            int numRows, int selected, int marked, int columnX,
                                            struct GameTracker *gGT, uint32_t *ot)
{
	const int rowHeight = data.font_charPixHeight[FONT_BIG] + 3;
	const int visibleEnd = FullScreenMenu_VisibleEnd(scroll, numRows);
	const int visibleRows = visibleEnd - scroll->offset;
	const int height = (visibleRows + 1) * rowHeight + 6;
	const int titleY = FULLSCREEN_MENU_CENTER_Y - height / 2 + 2;
	int width = DecalFont_GetLineWidth((char *)title, FONT_BIG);
	for (int row = 0; row < numRows; row++)
	{
		const int labelWidth = DecalFont_GetLineWidth((char *)labels[row], FONT_BIG);
		if (labelWidth > width) { width = labelWidth; }
	}
	width += 2 * FULLSCREEN_MENU_ROW_PADDING;
	if (marked >= 0) { width += 12; }
	if (width > FULLSCREEN_MENU_CONTENT_W) { width = FULLSCREEN_MENU_CONTENT_W; }
	const int maxWidth = 2 * (SCREEN_WIDTH - 6 - columnX);
	if (width > maxWidth) { width = maxWidth; }
	DecalFont_DrawLineOT((char *)title, columnX, titleY, FONT_BIG, JUSTIFY_CENTER | ORANGE, ot);
	for (int row = scroll->offset; row < visibleEnd; row++)
	{
		const int y = titleY + rowHeight + 6 + (row - scroll->offset) * rowHeight;
		DecalFont_DrawLineOT((char *)labels[row], columnX, y, FONT_BIG, JUSTIFY_CENTER | ORANGE, ot);
		if (row == marked)
		{
			DecalFont_DrawLineOT("-", columnX - width / 2 + 4, y, FONT_BIG, ORANGE, ot);
		}
		if (row == selected)
		{
			RECT highlight = {columnX - width / 2, y - 1, width, rowHeight - 3};
			CTR_Box_DrawClearBox(&highlight, &sdata->menuRowHighlight_Normal, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);
		}
	}
	struct RectMenu frame = {.stringIndexTitle = LNG_OPTIONS, .drawStyle = s_frameDrawStyle};
	RECT bounds = {columnX - width / 2 - 6, titleY - 6, width + 12, height + 8};
	RECTMENU_DrawFullRect(&frame, &bounds);
}

static inline void FullScreenMenu_DrawSectionScreen(const char *title, const char *const *labels,
                                            const struct FullScreenMenu_Scroll *scroll,
                                            int numRows, int selected, int columnX,
                                            struct GameTracker *gGT, uint32_t *ot)
{
	FullScreenMenu_DrawSectionScreenMarked(title, labels, scroll, numRows, selected, -1, columnX, gGT, ot);
}

static inline void FullScreenMenu_DrawMessage(const char *title, const char *message, struct GameTracker *gGT, uint32_t *ot)
{
	const struct FullScreenMenu_Scroll scroll = {0};
	const char *labels[] = {message};
	FullScreenMenu_DrawScreen(title, 0, &scroll, 1, -1, FullScreenMenu_DrawTextListRow, labels, gGT, ot);
}

// Keep each selectable row together with its informational subrows while scrolling.
static inline void FullScreenMenu_DrawGroupedScreenSized(const char *title, int rowsPerItem, int itemHeight, int numItems, int selected,
                                                    FullScreenMenu_DrawRow drawRow, const void *context,
                                                    struct GameTracker *gGT, uint32_t *ot)
{
	int visibleItems = FullScreenMenu_GroupedPageItems(itemHeight);
	if (visibleItems > numItems) { visibleItems = numItems; }
	int first = selected >= visibleItems ? selected - visibleItems + 1 : 0;
	int visibleRows = (visibleItems * itemHeight + FULLSCREEN_MENU_ROW_SPACING - 1) / FULLSCREEN_MENU_ROW_SPACING;
	FullScreenMenu_DrawTitle(title, visibleRows, 0, ot);
	FullScreenMenu_DrawScrollbar(first, visibleItems, numItems, visibleRows, ot);
	FullScreenMenu_BeginRowDraw(selected);
	for (int item = first; item < first + visibleItems; item++)
	{
		int y = FullScreenMenu_RowY(0, visibleRows) + (item - first) * itemHeight;
		for (int subrow = 0; subrow < rowsPerItem; subrow++)
		{
			FullScreenMenu_CallDrawRow(drawRow, context, item * rowsPerItem + subrow,
			                           y + subrow * FULLSCREEN_MENU_ROW_SPACING, item == selected, ot);
		}
		if (item == selected)
		{
			RECT highlight = {FULLSCREEN_MENU_CONTENT_X, y - 2, FULLSCREEN_MENU_CONTENT_W, itemHeight};
			CTR_Box_DrawClearBox(&highlight, &sdata->menuRowHighlight_Normal, TRANS_50_DECAL, ot, &gGT->backBuffer->primMem);
		}
	}
	FullScreenMenu_DrawFrame(visibleRows);
}

static inline void FullScreenMenu_DrawGroupedScreen(const char *title, int rowsPerItem, int numItems, int selected,
                                                    FullScreenMenu_DrawRow drawRow, const void *context,
                                                    struct GameTracker *gGT, uint32_t *ot)
{
	FullScreenMenu_DrawGroupedScreenSized(title, rowsPerItem, rowsPerItem * FULLSCREEN_MENU_ROW_SPACING,
	                                     numItems, selected, drawRow, context, gGT, ot);
}

#endif // CTR_NATIVE_MM_FULLSCREEN_MENU_C
