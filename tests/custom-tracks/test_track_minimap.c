#include <shared/ctr_test_scratch.h>
#include <stdlib.h>
#include <string.h>
#include <common.h>
#include <platform/custom-tracks/native_track_validate.c>
#include <platform/custom-tracks/native_track_map.c>
#include <platform/custom-tracks/native_track_minimap.c>
#include <game/UI/UI_MapProjection.c>

static char s_trackFolder[700];

static int s_shownChoice = -1;
int NativeTrackLibrary_SetMinimap(const struct NativeTrackMetadata *track, int choice)
{
	(void)track;
	s_shownChoice = choice;
	return 1;
}
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
int NativeTrackLibrary_TrackPath(const struct NativeTrackMetadata *track, const char *name, char *out, size_t size)
{
	(void)track;
	return snprintf(out, size, "%s%s", s_trackFolder, name) < (int)size;
}
enum
{
	LEV_MESH = 0x200,
	LEV_NODES = 0x240,
	LEV_QUADS = 0x300,
	LEV_VERTICES = 0x800,
	LEV_PAYLOAD = 0xc00,
	SLOW = 2,
	NODES = 4,
};

static unsigned char s_lev[4 + LEV_PAYLOAD + 4];

static void Write32(unsigned char *p, uint32_t value)
{
	for (int i = 0; i < 4; i++)
	{
		p[i] = (unsigned char)(value >> (i * 8));
	}
}

static bool IsSlow(unsigned int terrain)
{
	return terrain == SLOW;
}

/* An axis-aligned ground rectangle with its own four vertices. */
static void AddQuad(int *count, int left, int top, int right, int bottom, int terrain)
{
	unsigned char *base = s_lev + 4;
	const int corners[4][2] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
	struct QuadBlock quad = {.quadFlags = QUADBLOCK_FLAG_GROUND, .terrain_type = (u8)terrain};
	for (int i = 0; i < 4; i++)
	{
		quad.index[i] = (u16)(*count * 4 + i);
		struct LevVertex vertex = {.pos = {.x = (s16)corners[i][0], .z = (s16)corners[i][1]}};
		memcpy(base + LEV_VERTICES + quad.index[i] * sizeof(vertex), &vertex, sizeof(vertex));
	}
	memcpy(base + LEV_QUADS + *count * sizeof(quad), &quad, sizeof(quad));
	(*count)++;
}

/* A rectangular loop twice as long along X as along Z. */
static void BuildLevel(int extraSlow, int extraFar)
{
	static const int route[NODES][2] = {{-8000, -4000}, {8000, -4000}, {8000, 4000}, {-8000, 4000}};
	unsigned char *base = s_lev + 4;
	memset(s_lev, 0, sizeof(s_lev));
	Write32(s_lev, LEV_PAYLOAD);
	Write32(base + offsetof(struct Level, ptr_mesh_info), LEV_MESH);
	Write32(base + offsetof(struct Level, cnt_restart_points), NODES);
	Write32(base + offsetof(struct Level, ptr_restart_points), LEV_NODES);
	for (int i = 0; i < NODES; i++)
	{
		struct CheckpointNode node = {.pos = {.x = (s16)route[i][0], .z = (s16)route[i][1]},
		                              .nextIndex_forward = (u8)((i + 1) % NODES),
		                              .nextIndex_left = 0xff,
		                              .nextIndex_backward = 0xff,
		                              .nextIndex_right = 0xff};
		memcpy(base + LEV_NODES + i * sizeof(node), &node, sizeof(node));
	}
	int quads = 0;
	AddQuad(&quads, -8500, -4500, 8500, -3500, 0);
	if (extraSlow)
	{
		AddQuad(&quads, -1000, -1000, 1000, 1000, SLOW);
	}
	if (extraFar)
	{
		AddQuad(&quads, 20000, 20000, 24000, 24000, 0);
	}
	struct mesh_info mesh = {.numQuadBlock = quads,
	                         .numVertex = quads * 4,
	                         .ptrQuadBlockArray = (struct QuadBlock *)(uintptr_t)LEV_QUADS,
	                         .ptrVertexArray = (struct LevVertex *)(uintptr_t)LEV_VERTICES};
	memcpy(base + LEV_MESH, &mesh, sizeof(mesh));
}

static int Pixel(const struct NativeTrackMinimap *map, int x, int y)
{
	return map->map.pixels[y * NATIVE_TRACK_MAP_TEXTURE_SIZE + x] != 0;
}

/* The image pixel under a world position, as the HUD maps dots in mode 1. */
static int PixelAt(const struct NativeTrackMinimap *map, int x, int z)
{
	int px = (map->worldEndY - z) * map->map.width / (map->worldEndY - map->worldStartY);
	int py = (x - map->worldStartX) * map->map.height / (map->worldEndX - map->worldStartX);
	return Pixel(map, px, py);
}

static int Lit(const struct NativeTrackMinimap *map)
{
	int lit = 0;
	for (int y = 0; y < map->map.height; y++)
	{
		for (int x = 0; x < map->map.width; x++)
		{
			lit += Pixel(map, x, y);
		}
	}
	return lit;
}

/* The image pixel under a world position, as the race HUD places a dot there. */
static void HudPixel(const struct NativeTrackMinimap *map, int x, int z, int *px, int *py)
{
	struct UIMapSpawnMetadata metadata;
	UI_CustomMap_Project(map, &metadata);
	int addX, addY;
	UI_Map_WorldOffset(&metadata.map, x, z, &addX, &addY);
	*px = metadata.map.iconStartX + addX - UI_CUSTOM_MAP_ORIGIN_X - (UI_MAP_RIGHT_EDGE - map->map.width);
	*py = metadata.map.iconStartY + addY - UI_CUSTOM_MAP_ORIGIN_Y - (UI_CUSTOM_MAP_BOTTOM - map->map.height);
}

static void TestProjection(const struct NativeTrackMinimap *generated)
{
	CTR_TEST_SECTION("race HUD projection of a generated minimap");
	for (int mode = 0; mode < UI_MAP_MODES; mode++)
	{
		const struct NativeTrackMinimap map = {.map = {.width = 60, .height = 80, .topHeight = 40}, .mode = mode,
		                                       .worldStartX = -3000, .worldStartY = 1000, .worldEndX = 5000, .worldEndY = 7000};
		int ax, ay, bx, by;
		HudPixel(&map, map.worldStartX, map.worldStartY, &ax, &ay);
		HudPixel(&map, map.worldEndX, map.worldEndY, &bx, &by);
		/* The game's integer division may drop a pixel at one end. */
		CTR_TEST_CHECK((ax < bx ? ax : bx) == 0 && abs(abs(bx - ax) - map.map.width) <= 1 && (ay < by ? ay : by) == 0 &&
		               abs(abs(by - ay) - map.map.height) <= 1,
		               "the world rectangle covers the image in every quarter turn");
	}
	int px, py;
	HudPixel(generated, 0, -4000, &px, &py);
	CTR_TEST_CHECK(Pixel(generated, px, py), "a kart on the route is shown on the drawn route");
}

int main(void)
{
	static struct NativeTrackMinimap maps[NATIVE_TRACK_MINIMAP_STYLES], plain[NATIVE_TRACK_MINIMAP_STYLES], read;
	char root[700], saved[800], broken[800];
	CtrTestScratch_Open(root, sizeof(root), "test-track-minimap", NULL);
	snprintf(saved, sizeof(saved), "%sfile.bin", root);
	snprintf(broken, sizeof(broken), "%sdamaged.bin", root);
	CTR_TEST_SECTION("generated custom minimap");
	BuildLevel(0, 0);
	CTR_TEST_CHECK(NativeTrackMinimap_Generate(plain, s_lev, sizeof(s_lev), IsSlow), "a level with a route yields both styles");
	const struct NativeTrackMinimap *simple = &plain[NATIVE_TRACK_MINIMAP_SIMPLE];
	CTR_TEST_CHECK(simple->mode == 1 && simple->map.height == 94 && simple->map.width <= 95 && simple->map.height % 2 == 0 &&
	               simple->map.topHeight == simple->map.height / 2,
	               "a wide track is turned to fill the box, in two halves");
	CTR_TEST_CHECK(PixelAt(simple, 0, -4000) && PixelAt(simple, -8000, 0) && !PixelAt(simple, 0, 0),
	               "the route is drawn where the HUD projects it");
	CTR_TEST_CHECK(Lit(&plain[NATIVE_TRACK_MINIMAP_DETAILED]) > Lit(simple) / 2 &&
	               PixelAt(&plain[NATIVE_TRACK_MINIMAP_DETAILED], 0, -4300),
	               "the detailed style has the road surface");

	BuildLevel(1, 1);
	CTR_TEST_CHECK(NativeTrackMinimap_Generate(maps, s_lev, sizeof(s_lev), IsSlow) &&
	               memcmp(maps, plain, sizeof(maps)) == 0,
	               "slow terrain and surfaces away from the route are left out");
	CTR_TEST_CHECK(!NativeTrackMinimap_Generate(maps, s_lev, 64, IsSlow), "a truncated level is rejected");
	TestProjection(&plain[NATIVE_TRACK_MINIMAP_SIMPLE]);
	Write32(s_lev + 4 + offsetof(struct Level, cnt_restart_points), 0);
	CTR_TEST_CHECK(!NativeTrackMinimap_Generate(maps, s_lev, sizeof(s_lev), IsSlow), "a level without a route is rejected");

	CTR_TEST_CHECK(NativeTrackMinimap_Save(saved, plain), "the maps are saved");
	for (int style = 0; style < NATIVE_TRACK_MINIMAP_STYLES; style++)
	{
		CTR_TEST_CHECK(NativeTrackMinimap_Read(saved, style, &read) && memcmp(&read, &plain[style], sizeof(read)) == 0,
		               "each style is read back with its projection");
	}
	CTR_TEST_CHECK(SDL_SaveFile(broken, "CTRM", 4) && !NativeTrackMinimap_Read(broken, 0, &read) &&
	               !NativeTrackMinimap_Read(root, 0, &read),
	               "broken and missing files are rejected");
	SDL_RemovePath(saved);

	BuildLevel(0, 0);
	char levPath[800], generated[800];
	snprintf(s_trackFolder, sizeof(s_trackFolder), "%s", root);
	snprintf(levPath, sizeof(levPath), "%strack.lev", root);
	snprintf(generated, sizeof(generated), "%sminimap.bin", root);
	SDL_SaveFile(levPath, s_lev, sizeof(s_lev));
	const struct NativeTrackMetadata track = {.levPath = levPath, .vrmPath = levPath};
	static struct NativeTrackMap image;
	CTR_TEST_CHECK(!NativeTrackMinimap_Load(&track, NATIVE_TRACK_MAP_DETAILED, &image) &&
	               !NativeTrackMinimap_Load(&track, NATIVE_TRACK_MAP_ORIGINAL, &image),
	               "a track without its own map has none until asked");
	CTR_TEST_CHECK(NativeTrackMinimap_GenerateTrack(&track, IsSlow) &&
	               NativeTrackMinimap_Load(&track, NATIVE_TRACK_MAP_SIMPLE, &image) &&
	               memcmp(&image, &plain[NATIVE_TRACK_MINIMAP_SIMPLE].map, sizeof(image)) == 0,
	               "generation saves the styles in the track folder");
	SDL_RemovePath(generated);
	CTR_TEST_CHECK(NativeTrackMinimap_Prepare(&track, IsSlow) && s_shownChoice == NATIVE_TRACK_MAP_DETAILED &&
	               NativeTrackMinimap_LoadChosen(&track, &image) == false,
	               "an imported track without a map gets one to show");
	CTR_TEST_CHECK(!NativeTrackMinimap_Prepare(&track, IsSlow), "existing images are kept");
	CTR_TEST_CHECK(SDL_SaveFile(generated, "CTRM", 4) && NativeTrackMinimap_Prepare(&track, IsSlow),
	               "unreadable images are generated again");
	const struct NativeTrackMetadata chosen = {.levPath = levPath, .vrmPath = levPath, .minimap = NATIVE_TRACK_MAP_SIMPLE};
	CTR_TEST_CHECK(NativeTrackMinimap_LoadChosen(&chosen, &image) &&
	               memcmp(&image, &plain[NATIVE_TRACK_MINIMAP_SIMPLE].map, sizeof(image)) == 0,
	               "the chosen style is the one shown");
	SDL_RemovePath(generated);
	SDL_RemovePath(levPath);
	SDL_RemovePath(broken);
	CtrTestScratch_Remove("test-track-minimap", NULL);
	return CtrTest_Summary();
}
