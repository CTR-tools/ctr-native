#include <shared/ctr_test.h>
#include <game/RaceFlag.c>

struct sData sdata_static;
static u32 scratch[CTR_SCRATCHPAD_SIZE / sizeof(u32)];
u8 *gCTRNativeScratchpadBase = (u8 *)scratch;
static struct GameTracker game;
static struct DB db;
struct Data data;
NativeConfig g_config;
static u32 front[1024], back[1024];
static POLY_G4 packets[2048];
static char *strings[LNG_LOADING + 1];
static int glyphs;

int Widescreen_GetFactor(void) { return 1000; }
int MATH_Sin(u32 angle) { (void)angle; return 0; }
int MFC2_S(int reg) { (void)reg; return 0; }
void MTC2_S(int value, int reg) { (void)value; (void)reg; }
s32 DecalFont_GetLineWidth(char *str, s16 font) { (void)str; (void)font; return 16; }
s32 DecalFont_GetLineWidthStrlen(char *str, s16 bytes, s16 font)
{
	(void)str;
	(void)bytes;
	(void)font;
	return 8;
}

void DecalFont_DrawLineStrlen(char *str, s16 bytes, s16 x, s16 y, s16 font, s16 flags)
{
	(void)str;
	(void)x;
	(void)y;
	(void)font;
	(void)flags;
	CTR_TEST_CHECK_EQ(bytes, glyphs % 2 ? 1 : 2, "localized glyph length");
	glyphs++;
}

void NativePgxp_StoreGteSXY(const void *dst, int reg, u32 value) { (void)dst; (void)reg; (void)value; }
void AddPrim(void *ot, void *p) { (void)p; *(u32 *)ot = 1; }
void CTC2(u32 value, int reg) { (void)value; (void)reg; }
void MTC2(u32 value, int reg) { (void)value; (void)reg; }
u32 MFC2(int reg) { (void)reg; return 0; }
unsigned int CFC2(int reg) { (void)reg; return 0; }
int doCOP2(int op) { (void)op; return 0; }
void NativePgxp_BindWrittenXY(const void *dst, u32 value) { (void)dst; (void)value; }
void NativeProjection_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank)
{
	(void)key;
	(void)rotation;
	(void)translation;
	(void)bank;
}

uint32_t NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)pointer;
	(void)file;
	(void)line;
	(void)function;
	return 1;
}

int main(void)
{
	const u32 edges[] = {
		(100u << 16) | (u16)-1, (100u << 16) | 513u,
		((u32)(u16)-1 << 16) | 256u, (241u << 16) | 256u,
	};
	for (int i = 0; i < (int)len(edges); ++i)
	{
		const u32 column[] = {edges[i], edges[i]};
		CTR_TEST_CHECK(!RaceFlag_QuadVisible(column, column, 0), "retail clipping outside the flag");
		CTR_TEST_CHECK(RaceFlag_QuadVisible(column, column, RACE_FLAG_CLIP_MARGIN), "retain cells crossing each edge");
	}
	const u32 distant[] = {800, 801};
	CTR_TEST_CHECK(!RaceFlag_QuadVisible(distant, distant, RACE_FLAG_CLIP_MARGIN), "discard distant cells");

	sdata->gGT = &game;
	game.backBuffer = &db;
	game.elapsedTimeMS = 32;
	game.otSwapchainDB[0] = front;
	game.pushBuffer[0].ptrOT = back;
	game.pushBuffer_UI.ptrOT = back;
	sdata->lngStrings = strings;
	strings[LNG_LOADING] = "\001AB";
	RACE_FLAG_WAVE[3] = 180;
	RaceFlag_SetFullyOnScreen();
	RaceFlag_SetCanDraw(0);
	const struct RaceFlagFrame hidden = RaceFlag_PrepareFrame();
	CTR_TEST_CHECK(!RaceFlag_DrawFrame(&hidden) && !RACE_FLAG_WAVE[4], "hidden flag does not advance");

	RaceFlag_SetCanDraw(1);
	RaceFlag_SetDrawOrder(1);
	sdata->Loading.stage = RACE_FLAG_LOADING_REPEAT_STAGE_FIRST;
	sdata->RaceFlag_LoadingTextAnimFrame = 12;
	const struct RaceFlagFrame frame = RaceFlag_PrepareFrame();
	CTR_TEST_CHECK_EQ(frame.layer, RACE_FLAG_FOREGROUND, "flag above UI");
	CTR_TEST_CHECK_EQ(frame.textFrame, 12, "text samples the old frame");
	CTR_TEST_CHECK_EQ(frame.wave[4], 180 * 32, "wave advances once");
	db.primMem.cursor = packets + 1;
	db.primMem.guardEnd = packets;
	const bool exhausted = RaceFlag_DrawFrame(&frame);
	RaceFlag_FinishFrame(&frame, exhausted);
	CTR_TEST_CHECK(!exhausted && !sdata->RaceFlag_ElapsedTime, "packet exhaustion freezes the ripple clock");
	db.primMem.cursor = packets;
	db.primMem.guardEnd = packets + len(packets) - 1;
	const bool complete = RaceFlag_DrawFrame(&frame);
	CTR_TEST_CHECK(complete && front[0] && game.pushBuffer_UI.ptrOT == back, "redraw restores the UI table");
	CTR_TEST_CHECK_EQ(glyphs, 4, "two letters per draw");
	CTR_TEST_CHECK_EQ(sdata->RaceFlag_LoadingTextAnimFrame, 13, "redraw keeps the logical text timer");
	CTR_TEST_CHECK_EQ(RACE_FLAG_WAVE[4], frame.wave[4], "redraw keeps the wave");
	RaceFlag_FinishFrame(&frame, complete);
	CTR_TEST_CHECK_EQ(sdata->RaceFlag_ElapsedTime, 3200, "completed flag commits elapsed time");

	sdata->RaceFlag_LoadingTextAnimFrame = RACE_FLAG_LOADING_ANIM_RESET_FRAME + 2 * RACE_FLAG_LOADING_LETTER_FRAME_STEP;
	RaceFlag_PrepareFrame();
	CTR_TEST_CHECK_EQ(sdata->RaceFlag_LoadingTextAnimFrame, 0, "repeat after two localized glyphs");
	sdata->Loading.stage = LOAD_IDLE;
	sdata->RaceFlag_LoadingTextAnimFrame = RACE_FLAG_LOADING_ANIM_RESET_FRAME + 2 * RACE_FLAG_LOADING_LETTER_FRAME_STEP;
	RaceFlag_SetDrawOrder(0);
	const struct RaceFlagFrame slide = RaceFlag_PrepareFrame();
	CTR_TEST_CHECK_EQ(slide.textOffset, -RACE_FLAG_LOADING_IDLE_SLIDE_STEP, "idle text slides once");
	CTR_TEST_CHECK_EQ(sdata->RaceFlag_LoadingTextAnimFrame, -1, "idle text stops");
	CTR_TEST_CHECK_EQ(RaceFlag_PrepareFrame().layer, RACE_FLAG_BACKGROUND, "flag moves behind the UI");

	g_config.loadingScreen = LOADING_SCREEN_FADE;
	game.levelID = MAIN_MENU_LEVEL;
	RaceFlag_BeginMenuFade();
	const struct RaceFlagFrame menu = RaceFlag_PrepareFrame();
	CTR_TEST_CHECK(menu.fade && menu.layer == RACE_FLAG_BACKGROUND && menu.fadePosition == 1600, "menu fades over the flag");
	sdata->Loading.stage = LOAD_REQUESTED;
	game.gameMode1 = 0;
	const struct RaceFlagFrame fade = RaceFlag_PrepareFrame();
	CTR_TEST_CHECK(fade.fade && fade.layer == RACE_FLAG_HIDDEN, "loading fade alone");
	db.primMem.cursor = packets;
	CTR_TEST_CHECK(!RaceFlag_DrawFrame(&fade) && db.primMem.cursor != packets, "fade emits without flag geometry");
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
