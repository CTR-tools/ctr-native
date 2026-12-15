#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static struct DB s_buffer;
static struct GamepadSystem s_pads;
static int s_drawCount;
static const char *s_drawn[8];
static s16 s_drawX[len(s_drawn)];
static int s_callbackRow;
static int s_rngCalls, s_soundCalls, s_updateCalls, s_inputCalls, s_customDraws;
static struct RectMenu *s_replacement;
static RECT s_boxes[8];
static int s_boxCount;

#include <game/RECTMENU.c>

const char *LANG_GetString(s32 index)
{
	if (index == LNG_EXPANDED_MODE) { return "custom title"; }
	if (index == LNG_EXPANDED_CHAOS) { return "custom row"; }
	return "retail row";
}
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
void DecalFont_DrawLine(char *text, s16 x, s16 y, s16 font, s16 flags)
{
	(void)y; (void)font; (void)flags;
	if (s_drawCount < (int)len(s_drawn))
	{
		s_drawX[s_drawCount] = x;
		s_drawn[s_drawCount] = text;
	}
	s_drawCount++;
}
void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *memory, u32 *ot,
                          Color a, Color b, Color c, Color d, u8 transparency, s16 scale)
{
	(void)icon; (void)x; (void)y; (void)memory; (void)ot;
	(void)a; (void)b; (void)c; (void)d; (void)transparency; (void)scale;
}
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *memory)
{
	(void)color; (void)transparency; (void)ot; (void)memory;
	if (s_boxCount < (int)len(s_boxes)) { s_boxes[s_boxCount++] = *rect; }
}
void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *memory)
{
	(void)rect; (void)color; (void)ot; (void)memory;
}
int Widescreen_ScaleWidth(int width) { return width; }
s32 RngDeadCoed(struct RngDeadCoedState *state) { (void)state; s_rngCalls++; return 0; }
int OtherFX_Play(u32 sound, int flags) { (void)sound; (void)flags; s_soundCalls++; return 0; }
s32 RaceFlag_GetCanDraw(void) { return 1; }
void RaceFlag_SetCanDraw(s16 enabled) { (void)enabled; }
void NativePgxp_BindWrittenXY(const void *destination, u32 value) { (void)destination; (void)value; }
void AddPrim(void *ot, void *primitive) { (void)ot; (void)primitive; }
uint32_t NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)pointer; (void)file; (void)line; (void)function; return 1;
}

static void RecordSelection(struct RectMenu *menu) { s_callbackRow = menu->rowSelected; }

static void SwitchMenu(struct RectMenu *menu)
{
	switch (menu->funcState)
	{
	case RECTMENU_FUNC_STATE_UPDATE:
		s_updateCalls++;
		sdata->ptrActiveMenu = s_replacement;
		break;
	case RECTMENU_FUNC_STATE_INPUT:
		s_inputCalls++;
		break;
	case RECTMENU_FUNC_STATE_DRAW:
		s_customDraws++;
		break;
	}
}

static void CheckMenuTick(struct MenuRow *rows)
{
	struct RectMenu root = {.state = EXECUTE_FUNCPTR, .funcPtr = SwitchMenu};
	struct RectMenu child = {.rows = rows, .stringIndexTitle = -1, .state = USE_SMALL_FONT};
	struct RectMenu menu = {
		.rows = rows, .stringIndexTitle = -1, .funcPtr = SwitchMenu,
		.state = USE_SMALL_FONT | KEEP_INPUTS_IN_SUBMENU | RECTMENU_CLOSE_TRANSIENT,
		.posX_curr = 12,
	};
	s_tracker.numPlyrNextGame = 1;
	sdata->ptrActiveMenu = &root;
	sdata->activeSubMenu = &menu;
	s_replacement = &menu;
	s_pads.gamepad[0].buttonsTapped = BTN_DOWN | BTN_CROSS_one;
	sdata->framesRemainingInMenu = 3;
	sdata->Loading.stage = LOAD_REQUESTED;
	CTR_TEST_CHECK(!RECTMENU_RunTick(&s_tracker), "loading skips menu callbacks");
	CTR_TEST_CHECK_EQ(sdata->AnyPlayerTap, BTN_DOWN | BTN_CROSS_one, "loading still collects taps");
	CTR_TEST_CHECK_EQ(sdata->framesRemainingInMenu, 3, "loading preserves the timer");

	sdata->Loading.stage = LOAD_IDLE;
	s_drawCount = s_rngCalls = s_soundCalls = 0;
	struct RectMenu *prepared = RECTMENU_RunTick(&s_tracker);
	CTR_TEST_CHECK(prepared == &menu && menu.rowSelected == 1, "input targets the replacement menu");
	CTR_TEST_CHECK_EQ(menu.posX_prev, 12, "first draw commits position");
	CTR_TEST_CHECK(!(menu.state & RECTMENU_CLOSE_TRANSIENT), "first draw clears the transient marker");
	CTR_TEST_CHECK_EQ(s_drawCount, 2, "first draw emits both rows");
	menu.posX_curr = 42;
	menu.state |= RECTMENU_CLOSE_TRANSIENT;
	RECTMENU_Redraw(prepared);
	RECTMENU_Redraw(prepared);
	CTR_TEST_CHECK_EQ(s_drawCount, 6, "two redraws emit the same rows");
	CTR_TEST_CHECK(s_drawX[0] == 13 && s_drawX[2] == s_drawX[0] && s_drawX[4] == s_drawX[0], "redraw uses the committed origin");
	CTR_TEST_CHECK(menu.posX_prev == 12 && (menu.state & RECTMENU_CLOSE_TRANSIENT), "redraw leaves pending layout changes untouched");
	CTR_TEST_CHECK_EQ(sdata->framesRemainingInMenu, 2, "timer advances once");
	CTR_TEST_CHECK_EQ(s_rngCalls, 1, "redraw consumes no random numbers");
	CTR_TEST_CHECK_EQ(s_soundCalls, 2, "movement and confirm play once each");
	CTR_TEST_CHECK(s_updateCalls == 1 && s_inputCalls == 1, "callbacks run once");

	s_pads.gamepad[0].buttonsTapped = 0;
	menu.state |= DRAW_NEXT_MENU_IN_HIERARCHY;
	menu.ptrNextBox_InHierarchy = &child;
	s_drawCount = 0;
	prepared = RECTMENU_RunTick(&s_tracker);
	RECTMENU_Redraw(prepared);
	CTR_TEST_CHECK_EQ(s_drawCount, 8, "parent and child both redraw");
	child.state |= RECTMENU_DRAW_CALLBACK_FLAGS;
	child.funcPtr = SwitchMenu;
	prepared = RECTMENU_RunTick(&s_tracker);
	RECTMENU_Redraw(prepared);
	CTR_TEST_CHECK(!prepared && s_customDraws == 1, "custom child callbacks stay on the original tick");

	sdata->ptrActiveMenu = &root;
	s_replacement = NULL;
	CTR_TEST_CHECK(!RECTMENU_RunTick(&s_tracker) && !sdata->ptrActiveMenu, "update can remove the active menu");
	sdata->ptrActiveMenu = &menu;
	menu.state = NEEDS_TO_CLOSE | USE_SMALL_FONT;
	CTR_TEST_CHECK(!RECTMENU_RunTick(&s_tracker) && !sdata->ptrActiveMenu, "closed menus cannot be redrawn");
	s_drawCount = 0;
	RECTMENU_Redraw(&menu);
	CTR_TEST_CHECK_EQ(s_drawCount, 0, "inactive menus are ignored");
	s_tracker.gameMode1 = END_OF_RACE;
	s_pads.gamepad[0].buttonsTapped = BTN_TRIANGLE;
	RECTMENU_RunTick(&s_tracker);
	CTR_TEST_CHECK_EQ(sdata->AnyPlayerTap, BTN_TRIANGLE, "race results collect input without an active menu");
	sdata->activeSubMenu = NULL;
	s_replacement = NULL;
}

int main(void)
{
	sdata->gGT = &s_tracker;
	sdata->gGamepads = &s_pads;
	s_tracker.backBuffer = &s_buffer;
	data.font_charPixHeight[FONT_SMALL] = 8;
	data.font_charPixHeight[FONT_BIG] = 12;
	struct MenuRow rows[] = {
		{LNG_EXPANDED_CHAOS, 0, 1, 0, 0},
		{LNG_RESUME, 0, 1, 1, 1},
		{RECTMENU_STRING_NONE, 0, 0, 0, 0},
	};
	struct RectMenu menu = {
		.rows = rows, .stringIndexTitle = LNG_EXPANDED_MODE,
		.state = USE_SMALL_FONT | CENTER_MENU_TEXT, .funcPtr = RecordSelection,
	};
	CTR_TEST_SECTION("drawing resolves Expanded IDs without a retail language table");
	// A direct lngStrings lookup would dereference NULL for the title and rows.
	RECTMENU_DrawSelf(&menu, 0, 0, 80);
	CTR_TEST_CHECK_EQ(s_drawCount, 3, "the title and both rows are drawn");
	CTR_TEST_CHECK(strcmp(s_drawn[0], "custom title") == 0, "the title uses the central resolver");
	CTR_TEST_CHECK(strcmp(s_drawn[1], "custom row") == 0, "the Expanded row uses the central resolver");
	CTR_TEST_CHECK_EQ(menu.height, 30, "the small-font menu includes its title and two rows");

	CTR_TEST_SECTION("input callbacks retain selection and back semantics");
	sdata->activeSubMenu = &menu;
	sdata->buttonTapPerPlayer[0] = BTN_DOWN | BTN_CROSS_one;
	CTR_TEST_CHECK_EQ(RECTMENU_ProcessInput(&menu), 1, "direction and confirm invoke the callback");
	CTR_TEST_CHECK_EQ(s_callbackRow, 1, "the callback sees the newly selected row");
	sdata->buttonTapPerPlayer[0] = BTN_TRIANGLE;
	CTR_TEST_CHECK_EQ(RECTMENU_ProcessInput(&menu), -1, "back is reported to the caller");
	CTR_TEST_CHECK_EQ(s_callbackRow, -1, "the callback sees back as row minus one");
	CTR_TEST_CHECK_EQ(menu.rowSelected, 1, "back restores the retained selection after the callback");

	CTR_TEST_SECTION("clearing taps preserves held buttons");
	s_pads.gamepad[0].buttonsTapped = BTN_CROSS_one;
	s_pads.gamepad[0].buttonsHeldCurrFrame = BTN_CROSS_one;
	RECTMENU_ClearInputAndTaps();
	CTR_TEST_CHECK_EQ(s_pads.gamepad[0].buttonsTapped, 0, "consumed gamepad taps are cleared");
	CTR_TEST_CHECK_EQ(s_pads.gamepad[0].buttonsHeldCurrFrame, BTN_CROSS_one, "held state is retained to avoid generating another tap");

	CTR_TEST_SECTION("a frame opens the sides that hold a label");
	enum { BORDER_ONLY = 0x8 | 0x4 };
	RECT frame = {10, 20, 220, 61};
	s_boxCount = 0;
	RECTMENU_DrawInnerRectWithGaps(&frame, BORDER_ONLY, NULL, 0, 100, 44);
	CTR_TEST_CHECK_EQ(s_boxCount, 7, "every side but the left one is drawn in two parts");
	CTR_TEST_CHECK_EQ(s_boxes[1].x - s_boxes[0].x - s_boxes[0].w, 0, "the top side stays closed");
	CTR_TEST_CHECK_EQ(s_boxes[3].x - s_boxes[2].x - s_boxes[2].w, 100, "the bottom side opens by its gap");
	CTR_TEST_CHECK_EQ(s_boxes[4].h, 57, "the left side is whole");
	CTR_TEST_CHECK_EQ(s_boxes[6].y - s_boxes[5].y - s_boxes[5].h, 44, "the right side opens by its gap");
	CTR_TEST_CHECK_EQ(s_boxes[6].y + s_boxes[6].h, frame.y + frame.h - 2, "the right side ends above the bottom one");
	CTR_TEST_SECTION("menu tick and repeated drawing");
	CheckMenuTick(rows);
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
