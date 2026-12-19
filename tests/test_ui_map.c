#include <shared/ctr_test.h>
#include <common.h>

NativeConfig g_config;
struct sData sdata_static;
struct Data data;
static struct GameTracker s_tracker;
static struct DB s_buffer;
static struct UIMapSpawnMetadata s_metadata;
static Color s_color;
static int s_draws;
static uint64_t s_iconScope;
static char *s_arrowColors;

#include <game/UI/UI_MapProjection.c>
#include <game/UI/UI_Map.c>

struct UIMapSpawnMetadata *UI_Map_Metadata(void) { return &s_metadata; }
void AddPrim(void *ot, void *primitive) { (void)ot; (void)primitive; }
int Widescreen_ScaleXFromAnchor(int x, int anchor) { return anchor + (x - anchor) / 2; }
int Widescreen_CenteredEdgeShift(int width) { return width / 4; }
void AH_Map_HubArrow(s32 x, s32 y, const SVec2 *vertices, char *colors, s16 scale, s32 angle)
{
	(void)x; (void)y; (void)vertices; (void)scale; (void)angle;
	s_arrowColors = colors;
}
void DecalHUD_DrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *memory, u32 *ot,
                          Color a, Color b, Color c, Color d, u8 transparency, s16 scale)
{
	(void)icon; (void)x; (void)y; (void)memory; (void)ot;
	(void)b; (void)c; (void)d; (void)transparency; (void)scale;
	s_iconScope = screenElements.scope;
	s_color = a;
	s_draws++;
}

int main(void)
{
	sdata->gGT = &s_tracker;
	s_tracker.backBuffer = &s_buffer;
	s_tracker.numPlyrCurrGame = 1;
	struct UIMap map = {.worldEndX = 100, .worldEndY = 100, .iconSizeX = 40, .iconSizeY = 20,
	                    .iconStartX = 460, .iconStartY = 180};
	s32 x = 50, y = 50;
	UI_Map_GetIconPos(&map, &x, &y);
	CTR_TEST_CHECK(x == 490 && y == 184, "icons retain the shared projection and widescreen anchor");
	s_tracker.numPlyrCurrGame = 3;
	x = 50; y = 50;
	UI_Map_GetIconPos(&map, &x, &y);
	CTR_TEST_CHECK(x == 430 && y == 194, "three-player projection offsets both icons and their anchor");

	CTR_TEST_SECTION("map packets preserve custom metadata, widescreen geometry and allocation guards");
	POLY_FT4 packets[2] = {0};
	u32 ot = 0;
	struct PrimMem memory = {0};
	memory.cursor = packets;
	memory.guardEnd = &packets[1];
	struct Icon icon = {0};
	icon.texLayout.u1 = 40;
	icon.texLayout.v2 = 20;
	s_metadata.topHalfMode = 0;
	UI_Map_DrawMap(&icon, &icon, 500, 200, &memory, &ot, UI_MAP_COLOR_MODE_BLUE);
	CTR_TEST_CHECK(memory.cursor == packets + 2, "custom metadata emits both texture halves without a loaded level");
	CTR_TEST_CHECK(packets[0].x0 == 480 && packets[1].x0 == 480, "both halves compress around the supplied right edge");
	CTR_TEST_CHECK(packets[0].y0 == 160 && packets[1].y0 == 180 && packets[1].y2 == 200,
	               "the two halves join at the bottom texture's upper edge");
	CTR_TEST_CHECK_EQ(CTR_ReadU32LE(&packets[0].r0) & 0xffffff, UI_MAP_BLUE_OUTLINE_COLOR, "menu outlines retain the blue tint");
	struct NativeScreenFlat halves[2] = {0};
	g_config.renderer = RENDERER_NATIVE;
	memory.cursor = halves;
	memory.guardEnd = halves + 1;
	UI_Map_DrawMap(&icon, &icon, 500, 200, &memory, &ot, UI_MAP_COLOR_MODE_BLUE);
	CTR_TEST_CHECK(memory.cursor == halves + 2 && halves[0].image.code == NATIVE_SCREEN_FLAT &&
	               halves[0].image.points[2].y == halves[1].image.points[0].y && halves[1].image.points[3].x == 500 &&
	               halves[1].color == UI_MAP_BLUE_OUTLINE_COLOR && halves[1].image.blend,
	               "native map preserves the seam, anchor and translucent outline");
	g_config.renderer = RENDERER_CLASSIC;
	memory.cursor = packets + 1;
	memory.guardEnd = packets;
	UI_Map_DrawMap(&icon, &icon, 500, 200, &memory, &ot, 0);
	CTR_TEST_CHECK(memory.cursor == packets + 1, "an exhausted primitive arena is not advanced");
	s_metadata.topHalfMode = 1;
	memory.cursor = packets;
	UI_Map_DrawMap(&icon, &icon, 500, 200, &memory, &ot, 0);
	CTR_TEST_CHECK(memory.cursor == packets + 1, "single-half metadata emits only the lower texture");

	CTR_TEST_SECTION("custom player colors keep white blink frames and multiplayer visibility");
	struct { struct IconGroup group; struct Icon *icons[0x33]; } group = {0};
	s_tracker.iconGroup[UI_MAP_ICON_GROUP] = &group.group;
	u32 palette[4] = {0x112233, 0x112233, 0x112233, 0x112233};
	for (int i = 0; i < (int)len(data.ptrColor); i++) { data.ptrColor[i] = palette; }
	struct Driver driver = {.driverID = 0};
	struct Instance instance = {0};
	struct Thread thread = {.object = &driver, .inst = &instance};
	strcpy(sdata->customCharacters[0].identity, "map-test");
	sdata->customCharacters[0].hasMapColor = true;
	sdata->customCharacters[0].mapColor = 0xaabbcc;
	s16 counter = 0;
	s_tracker.timer = 2;
	UI_Map_DrawDrivers(&map, &thread, &counter);
	CTR_TEST_CHECK(s_color.r == 0xaa && s_color.g == 0xbb && s_color.b == 0xcc, "custom map RGB reaches the icon renderer");
	s_tracker.timer = 0;
	UI_Map_DrawDrivers(&map, &thread, &counter);
	CTR_TEST_CHECK(s_color.r == 0x33 && s_color.g == 0x22 && s_color.b == 0x11, "human blink frames still use the white palette entry");
	int draws = s_draws;
	s_tracker.numPlyrCurrGame = 2;
	UI_Map_DrawDrivers(&map, &thread, &counter);
	CTR_TEST_CHECK_EQ(s_draws, draws, "two-player mode suppresses driver map icons");
	CTR_TEST_CHECK_EQ(counter, 3, "all visited drivers advance the caller's icon counter");

	s32 position[3] = {0};
	UI_Map_DrawAdvPlayer(&map, position, 0, 0, 0, 0x800);
	CTR_TEST_CHECK(s_arrowColors == (char *)data.playerIconAdvMap.colors[0], "the first arrow blink frame uses the first color triplet");
	s_tracker.timer = 2;
	UI_Map_DrawAdvPlayer(&map, position, 0, 0, 0, 0x800);
	CTR_TEST_CHECK(s_arrowColors == (char *)data.playerIconAdvMap.colors[1], "the alternate arrow frame uses the second color triplet");
	thread.object = NULL;
	UI_Map_DrawGhosts(&map, &thread);
	CTR_TEST_CHECK_EQ(s_draws, draws, "unallocated ghosts emit no map icon");
	struct HubItem bosses[2] = {0};
	UI_Map_DrawRawIcon(&map, position, 0, WHITE, &bosses[0], FP_ONE);
	uint64_t first = s_iconScope;
	UI_Map_DrawRawIcon(&map, position, 0, WHITE, &bosses[1], FP_ONE);
	CTR_TEST_CHECK(s_iconScope != first, "boss stars can share a temporary position without sharing motion");
	s32 anotherPosition[3] = {50, 0, 10};
	UI_Map_DrawRawIcon(&map, anotherPosition, 0, WHITE, &bosses[0], FP_ONE);
	CTR_TEST_CHECK(s_iconScope == first && !screenElements.scope, "marker identity survives a different coordinate buffer");
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
