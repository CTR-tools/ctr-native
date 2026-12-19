#include <shared/ctr_test.h>
#include <game/ElimBG.c>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;

enum
{
	STRIPS = ELIM_BG_SCREEN_H / ELIM_BG_STRIP_H,
	TILE_ROWS = (ELIM_BG_SCREEN_H + ELIM_BG_TILE_H - 1) / ELIM_BG_TILE_H,
	TILES = ELIM_BG_SCREEN_W / ELIM_BG_TILE_W * TILE_ROWS,
};

static struct GameTracker game;
static struct Level level;
static struct InstDef definitions[2];
static struct Instance instances[2];
static u32 arena[2][ELIM_BG_PRIMMEM_PAUSE_BYTES / sizeof(u32)];
static int stores, loads, syncs, links;
static u32 *target;

void *LIST_GetFirstItem(struct LinkedList *list) { return list->first; }
void *LIST_GetNextItem(struct Item *item) { return item->next; }
int DrawSync(int mode) { (void)mode; syncs++; return 0; }

int StoreImage(RECT16 *rect, u32 *dst)
{
	stores++;
	const int fill = rect->x == 0 ? 0xff : rect->x / ELIM_BG_TEXTURE_BACKUP_W;
	memset(dst, fill, rect->w * rect->h * sizeof(u16));
	return 0;
}

int LoadImage(RECT16 *rect, void *src)
{
	loads++;
	if (rect->w == ELIM_BG_TEXTURE_BACKUP_W)
	{
		CTR_TEST_CHECK_EQ(*(u8 *)src, rect->x / ELIM_BG_TEXTURE_BACKUP_W, "restore uses the matching page backup");
	}
	else if (rect->w == ELIM_BG_CAPTURE_VRAM_W)
	{
		CTR_TEST_CHECK_EQ(*(u16 *)src, 0xffff, "four bright pixels produce a packed white word");
	}
	return 0;
}

void AddPrim(void *ot, void *packet)
{
	(void)packet;
	if (ot != target)
	{
		CtrTest_Bail("unexpected pause ordering table");
	}
	links++;
}

static void CheckDraw(void)
{
	POLY_FT4 packets[2][TILES] = {0};
	u32 tables[2][ELIM_BG_BACKGROUND_OT + 1] = {0};
	for (int i = 0; i < 2; i++)
	{
		struct PrimMem mem = {.cursor = packets[i]};
		target = &tables[i][ELIM_BG_BACKGROUND_OT];
		ElimBG_DrawScreenshot(&mem, tables[i]);
		CTR_TEST_CHECK(mem.cursor == packets[i] + TILES, "draw fills the selected packet buffer");
	}
	CTR_TEST_CHECK_EQ(links, TILES * 2, "each draw submits a complete grid");
	CTR_TEST_CHECK(memcmp(packets[0], packets[1], sizeof(packets[0])) == 0, "redraw produces identical packets");
	CTR_TEST_CHECK_EQ(packets[0][0].u1, 128, "first tile samples half a texture page");
	CTR_TEST_CHECK_EQ(packets[0][TILE_ROWS].u1, 255, "second tile stops before wrapping");
	CTR_TEST_CHECK_EQ(packets[0][2 * TILE_ROWS].tpage, packets[0][0].tpage + 1, "third column changes texture page");
	CTR_TEST_CHECK_EQ(packets[0][TILES - 1].y3, TILE_ROWS * ELIM_BG_TILE_H, "last tile covers the partial row");
	CTR_TEST_CHECK_EQ(packets[0][TILES - 1].x3, ELIM_BG_SCREEN_W, "last column covers the right edge");
	struct NativeScreenFlat tiles[TILES];
	struct PrimMem mem = {.cursor = tiles};
	g_config.renderer = RENDERER_NATIVE;
	ElimBG_DrawScreenshot(&mem, tables[1]);
	CTR_TEST_CHECK(mem.cursor == tiles + TILES && tiles[TILE_ROWS].image.uv[1][0] == 255 &&
	               tiles[2 * TILE_ROWS].image.page == tiles[0].image.page + 1 &&
	               tiles[TILES - 1].image.points[3].x == ELIM_BG_SCREEN_W && tiles[0].image.clut == ELIM_BG_TILE_CLUT,
	               "native screenshot tiles preserve UV limits, palette, page transitions and viewport coverage");
	g_config.renderer = RENDERER_CLASSIC;
}

int main(void)
{
	game.level1 = &level;
	level.ptrInstDefs = definitions;
	level.numInstances = len(definitions);
	for (int i = 0; i < 2; i++)
	{
		definitions[i].ptrInstance = &instances[i];
		game.db[i].primMem.end = arena[i] + len(arena[i]);
	}
	instances[1].flags = HIDE_MODEL;
	game.renderFlags = RENDER_FLAG_DRAW_LEVEL;
	game.hudFlags = HUD_FLAG_RACE_HUD;
	ElimBG_Activate(&game);
	ElimBG_Deactivate(&game);
	CTR_TEST_CHECK(!ElimBG_Advance(&game) && !stores && !loads && !syncs, "cancel before capture performs no transfers");
	CTR_TEST_CHECK(game.db[0].primMem.end == arena[0] + len(arena[0]), "cancel releases no memory");

	ElimBG_Activate(&game);
	CTR_TEST_CHECK(ElimBG_Advance(&game), "capture makes the screenshot drawable immediately");
	CTR_TEST_CHECK(game.db[0].primMem.end == arena[0] && game.db[1].primMem.end == arena[1], "capture reserves both buffers");
	CTR_TEST_CHECK(instances[0].flags & HIDE_MODEL, "capture hides the level");
	CheckDraw();
	CTR_TEST_CHECK(ElimBG_Advance(&game), "next tick reuses the screenshot");
	CTR_TEST_CHECK(stores == STRIPS + 2 && loads == STRIPS + 1 && syncs == STRIPS, "one capture across draws and ticks");

	game.renderFlags |= RENDER_FLAG_CHECKERED_FLAG;
	g_config.livePauseBackground = true;
	CTR_TEST_CHECK(!ElimBG_Advance(&game) && !ElimBG_Advance(&game), "live pause stops screenshot draws");
	CTR_TEST_CHECK(loads == STRIPS + 3 && syncs == STRIPS + 1, "live switch restores both pages once");
	CTR_TEST_CHECK(!(instances[0].flags & HIDE_MODEL) && (instances[1].flags & HIDE_MODEL), "restore respects preexisting visibility");
	CTR_TEST_CHECK_EQ(game.renderFlags, RENDER_FLAG_DRAW_LEVEL | RENDER_FLAG_CHECKERED_FLAG, "restore retains current flag transition");
	CTR_TEST_CHECK_EQ(game.hudFlags, HUD_FLAG_RACE_HUD, "live mode restores the HUD");

	g_config.livePauseBackground = false;
	CTR_TEST_CHECK(ElimBG_Advance(&game), "returning to static pause recaptures");
	ElimBG_Deactivate(&game);
	CTR_TEST_CHECK(!ElimBG_Advance(&game) && !ElimBG_Advance(&game), "resume ends screenshot drawing");
	CTR_TEST_CHECK_EQ(loads, 2 * (STRIPS + 3), "resume restores once");
	for (int i = 0; i < 2; i++)
	{
		CTR_TEST_CHECK(game.db[i].primMem.end == arena[i] + len(arena[i]), "resume returns the exact reservation");
	}
	return CtrTest_Summary();
}
