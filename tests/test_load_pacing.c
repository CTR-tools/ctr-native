// The game build defines it; the replay check depends on it.
#define CTR_INTERNAL

#include <shared/ctr_test.h>
#include <common.h>
#include <platform/native_replay_scheduler.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;

enum
{
	TEST_STAGE_COUNT = 10,
};

static int s_stageCalls;
static int s_queueCalls;
static int s_vramReleases;
static int s_capturing;
static bool s_stall;

int LOAD_TenStages(struct GameTracker *gGT, int loadingStage, struct BigHeader *bigfile)
{
	(void)gGT;
	(void)bigfile;
	s_stageCalls++;
	if (s_stall)
	{
		return loadingStage;
	}
	return loadingStage + 1 < TEST_STAGE_COUNT ? loadingStage + 1 : LOAD_FINISHED;
}

void LOAD_NextQueuedFile(void) { s_queueCalls++; }
void LOAD_FinishVramUploadNow(void) { s_vramReleases++; }
int NativeReplayScheduler_IsCapturing(void) { return s_capturing; }

#include <game/LOAD/LOAD_Pacing.c>

static struct GameTracker s_tracker;

static void Run(int loadingScreen, int levelID, int xaState)
{
	s_stageCalls = 0;
	s_queueCalls = 0;
	s_vramReleases = 0;
	g_config.loadingScreen = loadingScreen;
	s_tracker.levelID = levelID;
	sdata->XA_State = xaState;
	sdata->Loading.stage = LOAD_TEN_STAGES_0;
	LOAD_AdvanceStages(&s_tracker, NULL);
}

int main(void)
{
	CTR_TEST_SECTION("the first presented frames keep one stage each");
	for (int frame = 0; frame < LOAD_DRIVER_WARMUP_FRAMES; frame++)
	{
		Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
		CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the driver warms up behind the black screen");
	}

	CTR_TEST_SECTION("a fade then runs every stage in one frame");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, TEST_STAGE_COUNT, "all stages run");
	CTR_TEST_CHECK_EQ(sdata->Loading.stage, LOAD_FINISHED, "the load finishes");
	CTR_TEST_CHECK_EQ(s_queueCalls, TEST_STAGE_COUNT - 1, "queued files advance between stages");
	CTR_TEST_CHECK_EQ(s_vramReleases, s_queueCalls, "texture uploads do not wait for vblanks");

	CTR_TEST_SECTION("everything else keeps one stage a frame");
	Run(LOADING_SCREEN_VANILLA, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the flag keeps its pace");
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the flag keeps waving without text");
	Run(LOADING_SCREEN_FADE, NAUGHTY_DOG_CRATE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the intro keeps its timing");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_STARTING);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "XA advances with real frames");
	s_capturing = 1;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "replays keep their loading frames");
	CTR_TEST_CHECK_EQ(s_queueCalls + s_vramReleases, 0, "a paced frame leaves the queue to the main loop");
	s_capturing = 0;

	CTR_TEST_SECTION("a stalled step still returns to the main loop");
	s_stall = true;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, LOAD_MAX_STEPS_PER_FRAME, "the frame is bounded");
	return CtrTest_Summary();
}
