#include <shared/ctr_test.h>
#include <common.h>

#include <platform/native_libgpu.c>
#include <game/PushBuffer.c>
#include <game/DecalMP.c>

DRAWENV activeDrawEnv;
DISPENV activeDispEnv;
int g_GPUDisabledState;
struct sData sdata_static;
NativeConfig g_config;
u8 *gCTRNativeScratchpadBase;
static const void *s_linkedPacket;

// The suite exercises environment emission, not the other PushBuffer geometry paths.
void CTC2(u32 value, int reg) { (void)value; (void)reg; CtrTest_Bail("unexpected GTE write"); }
void MTC2(u32 value, int reg) { (void)value; (void)reg; CtrTest_Bail("unexpected GTE write"); }
void MTC2_S(int value, int reg) { (void)value; (void)reg; CtrTest_Bail("unexpected GTE write"); }
u32 MFC2(int reg) { (void)reg; CtrTest_Bail("unexpected GTE read"); return 0; }
int MFC2_S(int reg) { (void)reg; CtrTest_Bail("unexpected GTE read"); return 0; }
int doCOP2(int op) { (void)op; CtrTest_Bail("unexpected GTE operation"); return 0; }
int SquareRoot0_stub(int value) { (void)value; CtrTest_Bail("unexpected frustum calculation"); return 0; }
int Widescreen_GetFactor(void) { CtrTest_Bail("unexpected projection calculation"); return 1000; }
void CameraView_Rotation(MATRIX *matrix, const SVec3 *rot)
{
	ConvertRotToMatrix(matrix, rot);
}

void ConvertRotToMatrix(MATRIX *matrix, const SVec3 *rot)
{
	(void)matrix; (void)rot; CtrTest_Bail("unexpected matrix calculation");
}
void NativeProjection_LoadTransform(const void *key, const s16 *rotation, const s32 *translation, int bank)
{
	(void)key; (void)rotation; (void)translation; (void)bank; CtrTest_Bail("unexpected PGXP transform");
}
int NativePgxp_GetPosition(const void *key, const s16 *vector, float *out)
{
	(void)key; (void)vector; (void)out; CtrTest_Bail("unexpected PGXP position"); return 0;
}
void NativeProjection_CameraRotation(const float *angles, double *rotation)
{
	(void)angles; (void)rotation; CtrTest_Bail("unexpected PGXP rotation");
}
void NativePgxp_SetTransform(const void *key, const s16 *rotation, const s32 *translation, const double *preciseRotation,
                             const double *preciseTranslation)
{
	(void)key; (void)rotation; (void)translation; (void)preciseRotation; (void)preciseTranslation;
	CtrTest_Bail("unexpected PGXP transform");
}

// Packet construction must stay deferred: no renderer, window or VRAM I/O.
void NativeRenderer_Clear(int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
	(void)x; (void)y; (void)w; (void)h; (void)r; (void)g; (void)b;
	CtrTest_Bail("draw environment construction must not clear immediately");
}
void NativeRenderer_ClearVRAM(int x, int y, int w, int h, u8 r, u8 g, u8 b)
{
	NativeRenderer_Clear(x, y, w, h, r, g, b);
}
void NativeRenderer_CopyVRAM(u16 *src, int x, int y, int w, int h, int dstX, int dstY)
{
	(void)src; (void)x; (void)y; (void)w; (void)h; (void)dstX; (void)dstY;
	CtrTest_Bail("packet construction must not copy VRAM");
}
void NativeRenderer_ReadVRAM(u16 *dst, int x, int y, int w, int h)
{
	(void)dst; (void)x; (void)y; (void)w; (void)h;
	CtrTest_Bail("packet construction must not read VRAM");
}
void NativeRenderer_UpdateVRAM(void) { CtrTest_Bail("packet construction must not upload VRAM"); }
int NativeGpu_HasPendingSplits(void) { return 0; }
void DrawAllSplits(void) { CtrTest_Bail("packet construction must not draw"); }
void ClearSplits(void) { CtrTest_Bail("packet construction must not reset splits"); }
int Platform_BeginScene(void) { CtrTest_Bail("packet construction must not open a scene"); return 0; }
void Platform_EndScene(void) { CtrTest_Bail("packet construction must not close a scene"); }
int GetVideoMode(void) { return MODE_NTSC; }
void ParsePrimitivesLinkedList(u32 *p, int single)
{
	(void)p; (void)single;
	CtrTest_Bail("packet construction must not submit primitives");
}
void NativeGpu_DecodeScene(void) { CtrTest_Bail("packet construction must not submit a scene"); }
void NativeProjection_Reset(void) { CtrTest_Bail("packet construction must not reset projection"); }
void NativePgxp_EndFrame(void) { CtrTest_Bail("packet construction must not end a frame"); }
void NativeTextVertices_EndFrame(void) { CtrTest_Bail("packet construction must not end a text frame"); }
uint32_t NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)file; (void)line; (void)function;
	s_linkedPacket = pointer;
	return 1;
}

static void CheckBackground(int x, int y, int width, int height, int offsetX, int offsetY)
{
	struct DB db = {0};
	union
	{
		DR_ENV packet;
		u8 allocation[0x40];
	} primitiveMemory = {0};
	u32 ot = 0;
	RECT viewport = {x, y, width, height};
	SetDefDrawEnv(&db.drawEnv, 0, 0, 512, 216);
	CTR_TEST_CHECK_EQ(db.drawEnv.dfe, 1, "the real main framebuffer starts with on-screen rendering enabled");
	db.primMem.cursor = &primitiveMemory;
	db.primMem.guardEnd = (u8 *)&primitiveMemory + sizeof(primitiveMemory);
	db.otMem.start = &ot;
	db.otMem.cursor = &ot + 1;
	s_linkedPacket = NULL;
	PushBuffer_SetDrawEnv_DecalMP(&ot, &db, &viewport, offsetX, offsetY, 0, 0, 0, 0, 1);
	const DR_ENV *packet = &primitiveMemory.packet;
	CTR_TEST_CHECK(s_linkedPacket == packet && ot == 1, "the actual offscreen environment is linked to its ordering table");
	// Inheriting dfe=1 sends this VRAM-only viewport to the main target and
	// clips away both the clear and the model. This must test the real producer.
	CTR_TEST_CHECK_EQ(packet->code[3] & 0x400, 0, "Wumpa and kart environments select the offscreen render target");
	CTR_TEST_CHECK_EQ(db.drawEnv.dfe, 1, "emitting an offscreen environment does not change the main target");
	CTR_TEST_CHECK_EQ(packet->tag >> 24, 9, "background environments contain the clear TILE");
	CTR_TEST_CHECK_EQ(packet->code[5], 0xe6000000u, "mask state is reset before the background clear");
	CTR_TEST_CHECK_EQ(packet->code[6], 0x60000000u, "black backgrounds use an opaque untextured TILE");
	CTR_TEST_CHECK_EQ((s16)packet->code[7] + offsetX, x, "clear left edge includes the drawing offset");
	CTR_TEST_CHECK_EQ((s16)(packet->code[7] >> 16) + offsetY, y, "clear top edge includes the drawing offset");
	CTR_TEST_CHECK_EQ((int)(packet->code[8] & 0xffff), width, "clear width matches the viewport");
	CTR_TEST_CHECK_EQ((int)(packet->code[8] >> 16), height, "clear height matches the viewport");

	db.primMem.cursor = &primitiveMemory;
	SceneOrder_Begin(&ot, 1);
	g_config.renderer = RENDERER_NATIVE;
	PushBuffer_SetDrawEnv_DecalMP(&ot, &db, &viewport, offsetX, offsetY, 1, 2, 3, 0, 1);
	const struct NativeViewCommand *view = (const void *)&primitiveMemory;
	CTR_TEST_CHECK(SceneOrder_Command(&ot) == (const void *)view, "native view recorded without a packed link");
	SceneOrder_Shutdown();
	CTR_TEST_CHECK(view->code == NATIVE_VIEW && CTR_GPU_ReadTagWord(view) == NativeCommand_Header(NATIVE_VIEW_WORDS) && !view->display && view->clear,
	               "native view selects offscreen target with clear");
	CTR_TEST_CHECK(view->clip.x == x && view->clip.y == y && view->clip.w == width && view->clip.h == height &&
	               view->offset[0] == offsetX && view->offset[1] == offsetY && view->rgb[2] == 3,
	               "native view keeps clip, draw offset and background color");
	g_config.renderer = RENDERER_CLASSIC;
}

static void CheckFades(void)
{
	static struct GameTracker game;
	static struct DB db;
	struct WindowFadePacket packets[3] = {0};
	u32 ot[3] = {0};
	game.backBuffer = &db;
	game.numPlyrCurrGame = 2;
	struct PushBuffer *first = &game.pushBuffer[0];
	struct PushBuffer *second = &game.pushBuffer[1];
	struct PushBuffer *ui = &game.pushBuffer_UI;
	first->ptrOT = ot;
	second->ptrOT = ot + 1;
	ui->ptrOT = ot + 2;
	first->fadeFromBlack_desiredResult = FP_ONE;
	first->fade_step = FP_ONE / 2;
	second->fadeFromBlack_currentValue = 2 * FP_ONE - 1;
	second->fadeFromBlack_desiredResult = FP_ONE;
	second->fade_step = -2 * FP_ONE;
	ui->fadeFromBlack_currentValue = FP_ONE;
	ui->fade_step = -256;
	db.primMem.cursor = packets;
	const struct WindowFadeFrame frame = PushBuffer_AdvanceFades(&game);
	CTR_TEST_CHECK(db.primMem.cursor == packets, "updating fades emits no packets");
	CTR_TEST_CHECK_EQ(second->fadeFromBlack_currentValue, FP_ONE, "white fade clamps at neutral");
	for (int i = 0; i < 2; i++)
	{
		db.primMem.cursor = packets;
		memset(ot, 0, sizeof(ot));
		PushBuffer_DrawFades(&game, &frame);
		CTR_TEST_CHECK(db.primMem.cursor == packets + 2 && ot[0] && ot[1] && !ot[2], "neutral UI emits no packet");
		CTR_TEST_CHECK_EQ(packets[0].f4.r0, 255, "black starts opaque");
		CTR_TEST_CHECK_EQ(packets[1].tpage, 0xe1000e20u, "white uses additive blending");
	}
	struct NativeScreenBox fades[2] = {0};
	db.primMem.cursor = fades;
	g_config.renderer = RENDERER_NATIVE;
	memset(ot, 0, sizeof(ot));
	PushBuffer_DrawFades(&game, &frame);
	CTR_TEST_CHECK(db.primMem.cursor == fades + 2 && fades[0].code == NATIVE_SCREEN_CLEAR &&
	               fades[0].blend == 2 && fades[0].rgb[0] == 255 && fades[1].blend == 1 && !ot[2],
	               "native view fades retain subtractive black and additive white");
	g_config.renderer = RENDERER_CLASSIC;
	db.primMem.cursor = packets;
	CTR_TEST_CHECK_EQ(first->fadeFromBlack_currentValue, FP_ONE / 2, "drawing never advances the fade");
	const struct WindowFadeFrame next = PushBuffer_AdvanceFades(&game);
	memset(ot, 0, sizeof(ot));
	PushBuffer_DrawFades(&game, &next);
	CTR_TEST_CHECK_EQ(packets[0].f4.r0, 127, "second tick draws the previously committed fade");
	CTR_TEST_CHECK(ot[0] && !ot[1] && ot[2], "UI begins fading while the second player reaches neutral");
	game.gameMode1 = PAUSE_ALL;
	first->fadeFromBlack_currentValue = FP_ONE / 2;
	first->fade_step = 0;
	PushBuffer_AdvanceFades(&game);
	CTR_TEST_CHECK_EQ(first->fadeFromBlack_currentValue, FP_ONE, "zero step still clamps upward during pause");
}

void NativePgxp_BindWrittenXY(const void *dst, u32 value)
{
	(void)dst;
	(void)value;
	CtrTest_Bail("unexpected PGXP binding");
}

static void CheckKartDecal(void)
{
	static struct GameTracker game;
	static struct DB db;
	static struct
	{
		struct Instance inst;
		struct InstDrawPerPlayer draws[2];
	} kart;
	POLY_FT4 packet = {0};
	u32 ot = 0;
	game.numPlyrCurrGame = 2;
	game.backBuffer = &db;
	game.pushBuffer[1].ptrOT = &ot;
	struct DecalMPEntry *entry = &game.DecalMP[0];
	entry->inst = &kart.inst;
	entry->pb.cameraID = 1;
	entry->renderW = entry->pb.renderBucketScreenSize.size.w = 32;
	entry->renderH = entry->pb.renderBucketScreenSize.size.h = 24;
	kart.draws[1].instFlags = 0x140;

	db.primMem.cursor = &packet;
	g_config.renderer = RENDERER_NATIVE;
	SceneOrder_Begin(&ot, 1);
	DecalMP_03(&game);
	CTR_TEST_CHECK(SceneOrder_Command(&ot) == (const void *)&packet &&
	               CTR_GPU_ReadTagWord(&packet) == NativeCommand_Header(NATIVE_SCREEN_FLAT_WORDS),
	               "cached kart decal retains its native command header");
	SceneOrder_Shutdown();

	ot = 0;
	db.primMem.cursor = &packet;
	g_config.renderer = RENDERER_CLASSIC;
	DecalMP_03(&game);
	CTR_TEST_CHECK(getlen(&packet) == 9 && packet.code == 0x2d, "classic kart decal retains its FT4 packet");
}

int main(void)
{
	CTR_TEST_SECTION("split screen kart decals");
	CheckKartDecal();
	CTR_TEST_SECTION("host texture command headers");
	DR_PSYX_TEX bind = {0};
	g_config.renderer = RENDERER_NATIVE;
	SetPsyXTexture(&bind, 42, 64, 32);
	CTR_TEST_CHECK(CTR_GPU_ReadTagWord(&bind) == NativeCommand_Header(NATIVE_SCREEN_TEXTURE_WORDS), "bind replaces stale link bytes");
	SetPsyXTexture(&bind, 0, 0, 0);
	CTR_TEST_CHECK(NativeCommand_IsHeader(CTR_GPU_ReadTagWord(&bind)), "reset has a native header");
	g_config.renderer = RENDERER_CLASSIC;
	SetPsyXTexture(&bind, 42, 64, 32);
	CTR_TEST_CHECK(getlen(&bind) == 2, "classic retains the linked texture command");
	CTR_TEST_SECTION("window fades");
	CheckFades();
	CTR_TEST_SECTION("multiplayer Wumpa and kart offscreen backgrounds");
	CheckBackground(0x3e0, 0x180, 32, 24, 0x3e0 + 16 - 256, 0x180 + 12 - 108);
	CheckBackground(0x320, 0x100, 32, 24, 0x320 + 16 - 256, 0x100 + 12 - 108);
	CheckBackground(0x200, 0x180, 96, 64, 0x200 - 80, 0x180 - 40);

	CTR_TEST_SECTION("general draw environment packet contract");
	DRAWENV env = {0};
	DR_ENV packet = {0};
	env.clip = (RECT){0, 0, 512, 216};
	env.dtd = 1;
	env.dfe = 1;
	env.tpage = 0x123;
	SetDrawEnv(&packet, &env);
	CTR_TEST_CHECK(sizeof(packet) >= sizeof(u32) * 10, "the extended packet fits the draw environment allocation");
	CTR_TEST_CHECK_EQ(packet.tag >> 24, 6, "environments without a background do not emit a TILE");
	CTR_TEST_CHECK_EQ(packet.code[3], 0xe1000723u, "drawing mode precedes texture-window and mask state");
	CTR_TEST_CHECK_EQ(packet.code[4] >> 24, 0xe2, "texture window retains its GPU command");
	CTR_TEST_CHECK_EQ(packet.code[5], 0xe6000000u, "environments without a background also reset mask state");
	env.isbg = 1;
	env.r0 = 12;
	env.g0 = 34;
	env.b0 = 56;
	SetDrawEnv(&packet, &env);
	CTR_TEST_CHECK_EQ(packet.code[6], 0x6038220cu, "background TILE preserves all RGB components");
	env.clip.w = -1;
	env.clip.h = -1;
	SetDrawEnv(&packet, &env);
	CTR_TEST_CHECK_EQ(packet.code[8], 0, "negative background dimensions are clamped to zero");
	env.clip.w = VRAM_WIDTH;
	env.clip.h = VRAM_HEIGHT;
	SetDrawEnv(&packet, &env);
	CTR_TEST_CHECK_EQ(packet.code[8], (VRAM_WIDTH - 1) | ((VRAM_HEIGHT - 1) << 16),
	                  "background dimensions stay within GPU limits");
	CTR_TEST_SECTION("VRAM moves preserve signed coordinate halfwords");
	DR_MOVE move = {0};
	RECT16 source = {-12, -34, 56, 78};
	SetDrawMove(&move, &source, -90, -123);
	CTR_TEST_CHECK_EQ(move.code[2], CTR_PackS16Pair(-12, -34), "source coordinates retain both signed halfwords");
	CTR_TEST_CHECK_EQ(move.code[3], CTR_PackS16Pair(-90, -123), "negative destinations pack without signed shifts");
	CTR_TEST_CHECK_EQ(move.code[4], CTR_PackS16Pair(56, 78), "move dimensions retain both halfwords");
	CTR_TEST_CHECK_EQ(move.tag >> 24, 5u, "nonempty moves emit five command words");
	source.w = 0;
	SetDrawMove(&move, &source, 0, 0);
	CTR_TEST_CHECK_EQ(move.tag >> 24, 0u, "zero-width moves are empty packets");
	return CtrTest_Summary();
}
