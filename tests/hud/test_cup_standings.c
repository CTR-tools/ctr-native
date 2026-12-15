#include <shared/ctr_test.h>
#include <game/UI/UI_CupStandings.c>

struct Data data;
struct sData sdata_static;
NativeConfig g_config;
static struct GameTracker game;
static struct DB db;
static struct Driver drivers[2];
static char *strings[1024];
static int clears, loads, transitions, portraits, prompts, titleX, panelY, firstIconX;
static bool flagReady, coop, custom;

b32 MainGameEnd_IsCoopRace(struct GameTracker *tracker) { (void)tracker; return coop; }
b32 RaceFlag_IsFullyOffScreen(void) { return !flagReady; }
b32 RaceFlag_IsFullyOnScreen(void) { return flagReady; }
void RaceFlag_BeginTransition(s32 direction) { (void)direction; transitions++; }
void RaceFlag_SetCanDraw(s16 enabled) { (void)enabled; }
void RaceFlag_SetDrawOrder(b32 after) { (void)after; }
void RECTMENU_ClearInput(void) { clears++; sdata->AnyPlayerTap = 0; }
void RECTMENU_DrawInnerRect(RECT *rect, int style, u32 *ot) { (void)style; (void)ot; panelY = rect->y; }
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text); }
void DecalFont_DrawLine(char *text, s16 x, s16 y, s16 font, s16 flags)
{
	(void)y; (void)font; (void)flags;
	if (text == strings[LNG_STANDINGS])
	{
		titleX = x;
	}
	if (text == strings[LNG_PRESS_TO_CONTINUE])
	{
		prompts++;
	}
}
const char *LevelInfo_DisplayTitle(int level, char *const *language, char *buffer, size_t capacity)
{
	(void)level; (void)language; (void)buffer; (void)capacity;
	return "Track";
}
struct CharacterReference Character_FromDriver(int driver) { return (struct CharacterReference){.baseID = driver}; }
struct Icon *LOAD_GetCharacterIcon(struct CharacterReference character) { (void)character; return NULL; }
void UI_DrawDriverIcon(struct Icon *icon, s16 x, s16 y, struct PrimMem *memory, u32 *ot, char transparency, s16 scale, u32 color)
{
	(void)icon; (void)y; (void)memory; (void)ot; (void)transparency; (void)scale; (void)color;
	if (portraits++ == 0)
	{
		firstIconX = x;
	}
}
bool CustomCupRace_IsCustomCup(const struct CustomCupRaceState *state, const struct GameTracker *tracker)
{
	(void)state; (void)tracker; return custom;
}
enum CustomCupAdvanceResult CustomCupRace_Advance(struct CustomCupRaceState *state)
{
	(void)state; return CUSTOM_CUP_ADVANCE_NEXT;
}
bool CustomCupRace_Current(const struct CustomCupRaceState *state, int *level, int *laps)
{
	(void)state; *level = 7; *laps = 5; return true;
}
void MainRaceTrack_RequestLoad(s16 level) { (void)level; loads++; }
int AdventureSession_CupTrack(int cup, int race) { (void)cup; return race; }
int AdventureSession_CupHub(void) { return 0; }
int AdventureSession_PadOfLevel(int level) { return level; }
bool AdventureSession_GrantPad(int kind, int pad, int position) { (void)kind; (void)pad; (void)position; return false; }
int AdventureSession_ShowPrize(void) { return 0; }
b32 MainGameEnd_AdventureRaceWon(struct GameTracker *tracker) { (void)tracker; return false; }
void Podium_InitModels(struct GameTracker *tracker) { (void)tracker; }

int main(void)
{
	sdata->gGT = &game;
	sdata->lngStrings = strings;
	strings[LNG_TRACK] = "Track";
	strings[LNG_STANDINGS] = "Standings";
	strings[LNG_PRESS_TO_CONTINUE] = "Continue";
	strcpy(sdata->s_int, "%d");
	strcpy(sdata->s_longInt, "%ld");
	game.backBuffer = &db;
	game.pushBuffer_UI.rect.w = 512;
	game.numPlyrCurrGame = 2;
	game.gameMode2 = CUP_ANY_KIND;
	for (int i = 0; i < 2; i++)
	{
		drivers[i].driverID = i;
		game.drivers[i] = &drivers[i];
		game.driversInRaceOrder[i] = &drivers[1 - i];
	}
	struct CupStandingsFrame frame;
	sdata->numIconsEOR = 1;
	CTR_TEST_CHECK(!UI_CupStandings_Prepare(&frame) && transitions == 1, "multiplayer waits for the flag");
	CTR_TEST_CHECK_EQ(sdata->framesSinceRaceEnded, 0, "waiting does not advance standings");
	coop = true;
	CTR_TEST_CHECK(UI_CupStandings_Prepare(&frame), "adventure co-op bypasses the flag");
	UI_CupStandings_Draw(&frame, 0);
	const int x = titleX, y = panelY, iconX = firstIconX;
	portraits = 0;
	UI_CupStandings_Draw(&frame, FP_ONE / 2);
	CTR_TEST_CHECK(titleX > x && panelY > y && firstIconX < iconX, "fractional motion advances title, panel and portrait");
	game.gameMode1 = PAUSE_ALL;
	UI_CupStandings_Draw(&frame, FP_ONE);
	CTR_TEST_CHECK(titleX == x && panelY == y, "pause draws the tick position");
	game.gameMode1 = 0;
	coop = false;
	flagReady = true;
	sdata->framesSinceRaceEnded = 9;
	UI_CupStandings_Prepare(&frame);
	CTR_TEST_CHECK_EQ(frame.visibleIcons, 2, "second portrait appears at tick ten");
	sdata->AnyPlayerTap = BTN_CIRCLE;
	UI_CupStandings_Prepare(&frame);
	UI_CupStandings_Draw(&frame, 0);
	UI_CupStandings_Finish(&frame);
	CTR_TEST_CHECK(clears == 1 && prompts == 1 && !sdata->menuReadyToPass, "skip does not also confirm");
	sdata->AnyPlayerTap = BTN_CROSS_one;
	UI_CupStandings_Prepare(&frame);
	UI_CupStandings_Draw(&frame, 0);
	UI_CupStandings_Draw(&frame, FP_ONE / 2);
	CTR_TEST_CHECK(clears == 1 && prompts == 3 && !sdata->menuReadyToPass, "redraw leaves confirmation pending");
	UI_CupStandings_Finish(&frame);
	CTR_TEST_CHECK(clears == 2 && sdata->framesSinceRaceEnded == UI_CUP_STANDINGS_PAGE_TRANSITION_FRAME, "finish consumes confirmation once");
	sdata->framesSinceRaceEnded = UI_CUP_STANDINGS_DONE_FRAME - 1;
	UI_CupStandings_Prepare(&frame);
	UI_CupStandings_Draw(&frame, 0);
	UI_CupStandings_Draw(&frame, 0);
	CTR_TEST_CHECK_EQ(game.cup.points[1], 0, "draw never awards points");
	UI_CupStandings_Finish(&frame);
	CTR_TEST_CHECK(game.cup.points[1] == 1 && data.cupPositionPerPlayer[0] == 1, "finish awards points and sorts totals");
	custom = true;
	sdata->customCupRace.trackCount = 3;
	strcpy(sdata->customCupRace.name, "Test Cup");
	sdata->framesSinceRaceEnded = UI_CUP_STANDINGS_DONE_FRAME - 1;
	sdata->menuReadyToPass |= UI_CUP_STANDINGS_PAGE_OVERALL_POINTS;
	UI_CupStandings_Prepare(&frame);
	UI_CupStandings_Draw(&frame, 0);
	UI_CupStandings_Draw(&frame, FP_ONE);
	CTR_TEST_CHECK(frame.totals && frame.trackCount == 3 && !loads, "drawing totals does not load a track");
	UI_CupStandings_Finish(&frame);
	CTR_TEST_CHECK(loads == 1 && game.cup.trackIndex == 1 && game.numLaps == 5, "advance the custom cup once");
	return CtrTest_Summary();
}
