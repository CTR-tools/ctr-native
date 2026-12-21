#include <shared/ctr_test.h>
#include <game/RenderWeather/RedBeaker_RenderRain.c>
#include <game/DrawSky.c>

struct sData sdata_static;
static u32 scratch[CTR_SCRATCHPAD_SIZE / sizeof(u32)];
u8 *gCTRNativeScratchpadBase = (u8 *)scratch;
static struct GameTracker game;
static struct DB db;
static u32 ot[4][1024];

void CTC2(u32 value, int reg) { (void)value; (void)reg; }
void MTC2(u32 value, int reg) { (void)value; (void)reg; }
u32 MFC2(int reg) { (void)reg; return 0; }
unsigned int CFC2(int reg) { (void)reg; return 0; }
int doCOP2(int op) { (void)op; return 0; }
void NativePgxp_BindWrittenXY(const void *dst, u32 value) { (void)dst; (void)value; }
NativeConfig g_config;
NativeProjectionVertex NativeProjection_Read(int slot)
{
	return (NativeProjectionVertex){0.25f, slot + 0.5f, 1, 0};
}
const struct CameraProjection *CameraView_Projection(const struct PushBuffer *pb) { (void)pb; return NULL; }
void NativeProjection_LoadBank(int bank, const double *rotation, const double *translation)
{
	(void)bank;
	(void)rotation;
	(void)translation;
}

uint32_t NativeGpuLinks_FromHostPointerAt(const void *pointer, const char *file, int line, const char *function)
{
	(void)pointer;
	(void)file;
	(void)line;
	(void)function;
	return 1;
}

static void TestSkyVisibility(void)
{
	struct PushBuffer pb = {.ptrOT = ot[0], .distanceToScreen_PREV = 100, .rect = {0, 0, 200, 200}};
	for (int i = 0; i < 3; i++)
	{
		pb.matrix_ViewProj.m[i][i] = FP_ONE;
	}
	struct ShortVertex vertices[] = {
	    {.Position = {-20, 10, 101, 0}},
	    {.Position = {20, 10, 101, 0}},
	    {.Position = {0, -20, -99, 0}, .Color = {200, 100, 50, 0}},
	};
	struct SkyboxFace face = {.B = sizeof(*vertices), .C = 2 * sizeof(*vertices)};
	struct Skybox sky = {.ptrVertex = vertices, .numFaces = {[5] = 1}, .ptrFaces = {[5] = &face}};
	struct NativeSkyFace packet = {0};
	u8 *triangleEnd = (u8 *)&packet + (NATIVE_SKY_TRI_WORDS + 1) * sizeof(u32);
	struct PrimMem mem = {.cursor = (void *)&packet, .guardEnd = (void *)(&packet + 1)};
	DrawSky_Full(&sky, &pb, &mem);
	CTR_TEST_CHECK((void *)mem.cursor == (void *)(&packet + 1) && (packet.code & NATIVE_SKY_QUAD),
	               "a visible face outside the yaw window clips to a quad");
	CTR_TEST_CHECK(packet.rgb[0] == 100 && packet.rgb[1] == 50 && packet.rgb[2] == 25,
	               "the clipped edge preserves the color gradient");
	mem.cursor = (void *)&packet;
	vertices[0].Position.vz = -10;
	DrawSky_Full(&sky, &pb, &mem);
	CTR_TEST_CHECK((u8 *)mem.cursor == triangleEnd,
	               "a single front corner keeps the visible triangle");
	mem.cursor = (void *)&packet;
	vertices[1].Position.vz = -10;
	DrawSky_Full(&sky, &pb, &mem);
	CTR_TEST_CHECK((void *)mem.cursor == (void *)&packet, "a sky face behind the view emits nothing");

	vertices[0].Position.vz = 1;
	vertices[1].Position.vz = 101;
	DrawSky_Full(&sky, &pb, &mem);
	CTR_TEST_CHECK((u8 *)mem.cursor == triangleEnd,
	               "a corner on the clipping plane is emitted only once");
	mem.cursor = (void *)&packet;
	vertices[0].Position.vz = 101;
	mem.guardEnd = (void *)triangleEnd;
	DrawSky_Full(&sky, &pb, &mem);
	CTR_TEST_CHECK((void *)mem.cursor == (void *)&packet, "a clipped quad cannot overrun a triangle-sized buffer");
}

int main(void)
{
	static u32 storage[(sizeof(struct Instance) + sizeof(struct InstDrawPerPlayer) * 4) / sizeof(u32)];
	struct RainLocal missing = {0};
	struct RainLocal rain = {0};
	struct BeakerRainFrame frame;
	game.backBuffer = &db;
	game.numPlyrCurrGame = 2;
	game.JitPools.rain.taken.first = (struct Item *)&missing;
	missing.next = &rain;
	rain.cloudInst = (struct Instance *)storage;
	rain.scroll.z = 32767;
	rain.vel.z = 1;
	rain.vel.x = 2;
	rain.vel.y = 3;
	RedBeaker_AdvanceRain(&game, &frame);
	CTR_TEST_CHECK(frame.count == 0 && rain.scroll.x == 0, "disabled effect skips the pool");
	game.renderFlags = RENDER_FLAG_BEAKER_RAIN;
	RedBeaker_AdvanceRain(&game, &frame);
	CTR_TEST_CHECK_EQ(frame.count, 1, "skip missing cloud instances");
	CTR_TEST_CHECK_EQ(frame.clouds[0].start[0].z, 32767, "first viewport starts before the update");
	CTR_TEST_CHECK_EQ(frame.clouds[0].start[1].z, -32768, "Z narrows between viewports");
	CTR_TEST_CHECK_EQ(frame.clouds[0].start[1].y, 2, "packed velocity masks odd Y");
	CTR_TEST_CHECK(rain.scroll.z == -32767 && rain.scroll.x == 4, "two views advance twice");

	game.numPlyrCurrGame = 4;
	RedBeaker_AdvanceRain(&game, &frame);
	CTR_TEST_CHECK(frame.count == 0 && rain.scroll.x == 4, "reduced detail skips four views");
	sdata->highDetailSplitScreenLevel = 1;
	game.gameMode1 = PAUSE_ALL;
	RedBeaker_AdvanceRain(&game, &frame);
	CTR_TEST_CHECK(frame.count == 1 && frame.clouds[0].start[3].x == 4 && rain.scroll.x == 4, "paused views share one origin");

	for (int i = 0; i < 4; i++)
	{
		game.pushBuffer[i].ptrOT = ot[i];
		game.pushBuffer[i].rect.w = 256;
		game.pushBuffer[i].rect.h = 108;
	}
	INST_GETIDPP(rain.cloudInst)[1].mvp.t[2] = -1;
	game.gameMode1 = 0;
	rain.frameCount = 1;
	rain.vel.z = 0;
	rain.vel.y = 0;
	RedBeaker_AdvanceRain(&game, &frame);
	CTR_TEST_CHECK_EQ(rain.scroll.x, 12, "culled clouds still advance");
	u32 packets[2][128] = {0};
	for (int i = 0; i < 2; i++)
	{
		memset(ot, 0, sizeof(ot));
		db.primMem.cursor = packets[i];
		db.primMem.guardEnd = packets[i] + len(packets[i]);
		RedBeaker_DrawRain(&game, &frame);
		CTR_TEST_CHECK(ot[0][0] && !ot[1][0] && ot[2][0] && ot[3][0], "only visible clouds emit packets");
		CTR_TEST_CHECK_EQ(rain.scroll.x, 12, "redrawing does not advance the pool");
	}
	CTR_TEST_CHECK(memcmp(packets[0], packets[1], sizeof(packets[0])) == 0, "same frame emits identical packets");
	g_config.renderer = RENDERER_NATIVE;
	TestSkyVisibility();
	struct NativeEffectLine line;
	u32 *cursor = packets[0];
	const struct NativeEffectPoint points[] = {{0.25f, 0.5f}, {0.25f, 1.5f}, {0.25f, 2.5f}};
	ProjectedEffects_Rain(&cursor, ot[0], 0x52000000, 0x112233, 0, 0, points);
	memcpy(&line, packets[0], sizeof(line));
	CTR_TEST_CHECK(line.points[0].x == 0.25f && line.points[1].y == 1.5f && line.endColor == 0x112233, "native rain preserves subpixel endpoints");
	db.primMem.cursor = packets[0];
	db.primMem.guardEnd = packets[0] + 1;
	RedBeaker_DrawRain(&game, &frame);
	CTR_TEST_CHECK(db.primMem.cursor == packets[0], "no room for rain mode");
	u32 depthSlots[1024] = {0};
	CTR_TEST_CHECK(ProjectedEffects_FadeLine(&line, depthSlots, 0x1200, points) == &line, "far webs are culled");
	CTR_TEST_CHECK(ProjectedEffects_FadeLine(&line, depthSlots, 0xe00, points) == &line + 1 &&
	               line.rgb[0] == 31 && line.points[1].y == 1.5f && depthSlots[0xe00 >> 6], "web depth fade and subpixel projection");
	struct NativeSkyFace face;
	const u32 xy[] = {0, 0, 0}, colors[] = {11, 22, 33};
	u8 *stop = (u8 *)&face + NATIVE_SKY_TRI_WORDS * sizeof(u32);
	CTR_TEST_CHECK(ProjectedEffects_Sky(&face, stop, depthSlots, xy, colors, NATIVE_SKY_GRADIENT, points) == &face &&
	               !depthSlots[0], "no partial sky command");
	CTR_TEST_CHECK(ProjectedEffects_Sky(&face, stop + sizeof(u32), depthSlots, xy, colors, NATIVE_SKY_GRADIENT, points) == stop + sizeof(u32) &&
	               face.points[2].y == 2.5f && face.colors[1] == 33, "exact sky buffer fit");
	return CtrTest_Summary();
}

#include <platform/native_prim.c>
