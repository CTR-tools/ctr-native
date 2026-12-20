#include <shared/ctr_test.h>
#include <game/MAIN/MainFrame_EndTick.c>
#include <string.h>

struct sData sdata_static;
NativeConfig g_config;
static struct GameTracker game;
static struct GamepadSystem pads;
static struct Level level;
static struct CheckpointNode node;
static struct Driver drivers[2];
static bool postLevel;
static bool timeStopped;
static bool changeLevel;
static char events[512];

static void Record(const char *event)
{
	if (strlen(events) + strlen(event) >= sizeof(events))
	{
		CtrTest_Bail("too many tick events");
	}
	strcat(events, event);
}

void Platform_BeginFrame(void)
{
	CTR_TEST_CHECK_EQ(game.vSync_between_drawSync, 0, "the VBlank counter is reset before frame setup");
	Record("begin ");
}
void MM_TrackPreviewCapture_Draw(void) { Record("preview "); }
bool MainFrame_BuildScene(struct GameTracker *tracker, struct GamepadSystem *input, struct Level *current)
{
	CTR_TEST_CHECK(current == &level && input == &pads, "the scene receives the current level and input");
	Record("scene ");
	if (changeLevel)
	{
		tracker->level1 = NULL;
	}
	return postLevel;
}
bool Chaos_IsTimeStopped(void) { return timeStopped; }
void PickupBots_Update(void) { Record("bots "); }
void MainGameStart_FinishIntro(struct GameTracker *tracker) { (void)tracker; Record("intro "); }
void PlayLevel_EndRace(struct GameTracker *tracker, bool battle)
{
	tracker->gameMode1 |= END_OF_RACE;
	Record(battle ? "battle " : "end ");
}
void UI_Crystal_FinishChallenge(const struct GameTracker *tracker) { (void)tracker; Record("crystal "); }
void UI_Crystal_WinChallenge(const struct GameTracker *tracker) { (void)tracker; Record("win "); }
void MainGameEnd_CollectAllCTRLetters(struct GameTracker *tracker, struct Driver *driver)
{
	(void)tracker;
	(void)driver;
	Record("letters ");
}
b32 MainGameEnd_IsCoopRace(struct GameTracker *tracker) { (void)tracker; return false; }
void PlayLevel_FinishRaceNow(struct Driver *driver, bool coop)
{
	(void)coop;
	driver->actionsFlagSet |= ACTION_RACE_FINISHED;
	Record(driver == &drivers[0] ? "p1 " : "p2 ");
}
void PlayLevel_UpdateLapStats(void) { Record("laps "); }
void NativePgxp_TrackWorldPhase(int active)
{
	CTR_TEST_CHECK(!active, "world projection ends before the final UI pass");
	Record("ui ");
}
void RefreshCard_Entry(void) { Record("card "); }
void MainFrame_FinishScene(struct GameTracker *tracker, struct Level *current)
{
	(void)tracker;
	CTR_TEST_CHECK(current == &level, "the clear pass keeps the original scene level");
	Record("finish ");
}
void RenderVSYNC(struct GameTracker *tracker) { (void)tracker; Record("wait "); }
void RenderSubmit(struct GameTracker *tracker) { (void)tracker; Record("submit "); }
void Platform_EndFrame(void) { Record("present "); }
void AH_MaskHint_Update(void) { Record("hint "); }

static void CheckTick(int mode, const char *expected)
{
	events[0] = 0;
	game.gameMode1 = mode;
	game.level1 = &level;
	game.vSync_between_drawSync = 2;
	MainFrame_EndTick(&game, &pads);
	if (strcmp(events, expected))
	{
		printf("expected %s, got %s\n", expected, events);
	}
	CTR_TEST_CHECK(!strcmp(events, expected), "tick events run once in the original order");
}

#define START "begin preview scene "
#define FINISH "finish wait submit present "

int main(void)
{
	sdata->gGT = &game;
	sdata->Loading.stage = LOAD_IDLE;
	level.ptr_restart_points = &node;
	level.cnt_restart_points = 1;
	postLevel = true;

	CTR_TEST_SECTION("Native ends the scene without changing PGXP state");
	g_config.renderer = RENDERER_NATIVE;
	CheckTick(0, START "bots laps " FINISH);
	g_config.renderer = RENDERER_PGXP_GEOMETRY;
	CTR_TEST_SECTION("the original level pass gates race progress");
	CheckTick(0, START "bots laps ui " FINISH);
	postLevel = false;
	CheckTick(0, START "ui " FINISH);
	postLevel = true;
	sdata->Loading.stage = LOAD_REQUESTED;
	CheckTick(BATTLE_MODE, START "ui " FINISH);
	sdata->Loading.stage = LOAD_IDLE;
	timeStopped = true;
	CheckTick(0, START "laps ui " FINISH);
	timeStopped = false;
	changeLevel = true;
	CheckTick(BATTLE_MODE, START "bots ui " FINISH);
	changeLevel = false;

	CTR_TEST_SECTION("end commands precede ranks and card refresh");
	g_config.endRaceWithL3 = true;
	pads.anyoneTapped = BTN_L3;
	CheckTick(PAUSE_ALL, START "laps ui " FINISH);
	game.boolDemoMode = 1;
	CheckTick(0, START "bots laps ui " FINISH);
	game.boolDemoMode = 0;
	CheckTick(0, START "bots intro end laps ui card " FINISH);
	level.cnt_restart_points = 0;
	CheckTick(CRYSTAL_CHALLENGE, START "bots intro crystal ui " FINISH);
	level.ptr_restart_points = NULL;
	CheckTick(BATTLE_MODE, START "bots intro battle laps ui card " FINISH);
	sdata->boolDraw3D_AdvMask = 1;
	CheckTick(ADVENTURE_ARENA, START "bots ui card " FINISH "hint ");
	sdata->boolDraw3D_AdvMask = 0;

	CTR_TEST_SECTION("the winning player is processed first");
	pads.anyoneTapped = BTN_R3;
	pads.gamepad[1].buttonsTapped = BTN_R3;
	g_config.winRaceWithR3 = true;
	game.numPlyrCurrGame = len(drivers);
	game.drivers[0] = &drivers[0];
	game.drivers[1] = &drivers[1];
	CheckTick(BATTLE_MODE, START "bots laps ui " FINISH);
	CheckTick(CRYSTAL_CHALLENGE, START "bots intro win ui " FINISH);
	CheckTick(ARCADE_MODE, START "bots intro letters p2 p1 ui " FINISH);
	CheckTick(ARCADE_MODE, START "bots ui " FINISH);
	return CtrTest_Summary();
}
