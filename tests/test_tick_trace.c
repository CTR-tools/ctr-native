#define CTR_INTERNAL

#include <shared/ctr_test_scratch.h>
#include <platform/native_tick_trace.c>

struct sData sdata_static;
static struct GameTracker game;
static int vblank;

int Platform_GetVBlankCount(void) { return vblank; }
void Platform_Log(const char *fmt, ...) { (void)fmt; }
void GhostReplay_ThTick(struct Thread *thread) { (void)thread; }
void RB_Warpball_ThTick(struct Thread *thread) { (void)thread; }

static void TraceFrame(struct NativeReplaySchedulerFrameInfo *frame, bool logic)
{
	struct GamepadSystem pads = {0};
	pads.gamepad[0].buttonsTapped = 13;
	vblank = 41;
	NativeTickTrace_Begin(&pads);
	pads.gamepad[0].buttonsTapped = 0;
	vblank += 2;
	NativeTickTrace_End(frame, &game, logic);
}

int main(void)
{
	const char *suite = "test_tick_trace";
	const char *name = "sample.trace";
	char dir[1024];
	char path[sizeof(dir) + 32];
	CtrTestScratch_Open(dir, sizeof(dir), suite, name);
	snprintf(path, sizeof(path), "%s%s", dir, name);
	char *args[] = {"test", "--tick-trace", path};
	if (!NativeTickTrace_Open(3, args))
	{
		CtrTest_Bail("cannot open trace");
	}

	struct NativeReplaySchedulerFrameInfo frame = {.loadingStage = LOAD_IDLE};
	struct GhostTape tape = {.packetID = 29};
	struct Driver driver = {.ghostTape = &tape, .driverID = 2};
	struct Thread ghost = {.object = &driver, .funcThTick = GhostReplay_ThTick};
	struct MineWeapon mine = {.cooldown = 17};
	struct Thread mineThread = {.object = &mine};
	struct TrackerWeapon tracker = {.driversHit = 34};
	struct Thread trackerThread = {.object = &tracker, .funcThTick = RB_Warpball_ThTick};
	game.threadBuckets[GHOST].thread = &ghost;
	game.threadBuckets[MINE].thread = &mineThread;
	game.threadBuckets[TRACKING].thread = &trackerThread;
	game.lapTime[1] = 1234;
	sdata->advProgress.timesLostBossRace[1] = 5;
	TraceFrame(&frame, true);

	ghost.funcThTick = NULL;
	mineThread.flags = THREAD_FLAG_DEAD;
	trackerThread.funcThTick = NULL;
	TraceFrame(&frame, true);

	frame.loadingStage = LOAD_TEN_STAGES_0;
	TraceFrame(&frame, false);
	NativeTickTrace_Close();
	CTR_TEST_CHECK(!NativeTickTrace_Open(3, args), "existing baseline cannot be overwritten");

	char *trace = SDL_LoadFile(path, NULL);
	if (!trace)
	{
		CtrTest_Bail("cannot read trace");
	}
	char *second = strchr(trace, '\n');
	char *third = second ? strchr(second + 1, '\n') : NULL;
	if (!third || !strchr(third + 1, '\n'))
	{
		CtrTest_Bail("expected three complete frames");
	}
	*second++ = 0;
	*third++ = 0;
	CTR_TEST_CHECK(strstr(trace, "startVBlank=41 endVBlank=43"), "VBlank interval spans the frame");
	CTR_TEST_CHECK(strstr(trace, "buttonsTapped=13 "), "input is captured before VBlank polling");
	CTR_TEST_CHECK(strstr(trace, "lapTime[1]=1234 "), "completed lap times are preserved");
	CTR_TEST_CHECK(strstr(trace, "timesLostBossRace[1]=5 "), "adventure losses are recorded");
	CTR_TEST_CHECK(strstr(trace, "ghostTape->packetID=29 "), "ghost packet position is visible");
	CTR_TEST_CHECK(strstr(trace, "cooldown=17 "), "active mine timer is visible");
	CTR_TEST_CHECK(strstr(trace, "driversHit=34 "), "warp ball hits are visible");
	CTR_TEST_CHECK(!strstr(second, "ghostTape"), "a cutscene thread in the ghost bucket is skipped");
	CTR_TEST_CHECK(!strstr(second, "cooldown="), "dead objects have no payload");
	CTR_TEST_CHECK(!strstr(second, "driversHit="), "ordinary trackers omit warp ball fields");
	CTR_TEST_CHECK(strstr(third, "ranGameLogic=0 ") && !strstr(third, "objectBucket="), "loading skips thread traversal");
	SDL_free(trace);
	CtrTestScratch_Remove(suite, name);
	return CtrTest_Summary();
}
