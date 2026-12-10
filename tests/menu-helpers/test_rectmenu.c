#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static struct DB s_buffer;
static struct GamepadSystem s_pads;
static int s_drawCount;
static const char *s_drawn[8];
static int s_callbackRow;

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
	(void)x; (void)y; (void)font; (void)flags;
	if (s_drawCount < (int)len(s_drawn)) { s_drawn[s_drawCount++] = text; }
}
void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *memory, u32 *ot,
                          Color a, Color b, Color c, Color d, u8 transparency, s16 scale)
{
	(void)icon; (void)x; (void)y; (void)memory; (void)ot;
	(void)a; (void)b; (void)c; (void)d; (void)transparency; (void)scale;
}
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *memory)
{
	(void)rect; (void)color; (void)transparency; (void)ot; (void)memory;
}
void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *memory)
{
	(void)rect; (void)color; (void)ot; (void)memory;
}
int Widescreen_ScaleWidth(int width) { return width; }
s32 RngDeadCoed(struct RngDeadCoedState *state) { (void)state; return 0; }
int OtherFX_Play(u32 sound, int flags) { (void)sound; (void)flags; return 0; }
s32 RaceFlag_GetCanDraw(void) { return 1; }
void RaceFlag_SetCanDraw(s16 enabled) { (void)enabled; }
void NativePgxp_BindWrittenXY(const void *destination, u32 value) { (void)destination; (void)value; }
void AddPrim(void *ot, void *primitive) { (void)ot; (void)primitive; }
uint32_t NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)pointer; (void)file; (void)line; (void)function; return 1;
}

static void RecordSelection(struct RectMenu *menu) { s_callbackRow = menu->rowSelected; }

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
	return CtrTest_Summary();
}
