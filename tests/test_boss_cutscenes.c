#include <shared/ctr_test.h>
#include <common.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;
static struct GameTracker s_tracker;
static struct GamepadSystem s_pads;
static int s_stops;
static int s_resumes;
static int s_loads;
static int s_prompts;
static struct BossCutsceneData s_loaded;
static int s_levelRequests;
static s16 s_requestedLevel;
static s16 s_promptX;
static s16 s_promptY;

const char *LANG_GetString(s32 index)
{
	(void)index;
	return "PRESS START TO SKIP";
}

// Use the real scene catalogue.
#include <game/233/R233.c>
#include <game/233/CS_ScriptCmd.c>
#include <game/233/CS_Camera.c>

char *CS_OVR233_TranslateRetailOpcodePointer(char *ptr)
{
	return ptr;
}

void CDSYS_XAPauseForce(void)
{
	s_stops++;
}

static struct AdventureAward s_award;

const struct AdventureAward *AdventureSession_Award(void)
{
	return &s_award;
}

bool AdventureSession_FinaleOffered(void)
{
	return s_tracker.currAdvProfile.numRelics >= ADV_OXIDE_FINAL_RELIC_COUNT;
}

bool AdventureSession_PodiumBringsFinale(void)
{
	return AdventureSession_FinaleOffered();
}

static bool s_custom;

bool AdventureSession_IsCustom(void)
{
	return s_custom;
}

// Whether the boss of the hub under test has just become available.
static bool s_opensBoss;

bool AdventureSession_PodiumOpensBoss(int hubLevel)
{
	(void)hubLevel;
	return s_opensBoss;
}

static struct AdventureRules s_rules;

const struct AdventureRules *AdventureSession_Rules(void)
{
	return &s_rules;
}

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void)
{
	return NULL;
}

const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID)
{
	(void)registry;
	(void)levelID;
	return NULL;
}

int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{
	(void)track;
	(void)mode;
	return 0;
}

#include <game/adventure-rules/AdventureRules.c>

// Whether the podium under test rewards a first boss win.
static bool s_beatBoss;

bool AdventureSession_PodiumBeatBoss(void)
{
	return s_beatBoss;
}

// A fresh adventure has not beaten Oxide twice.
bool AdventureSession_FinaleWon(void)
{
	return false;
}

void CS_Podium_ClearTires(void)
{
}

void CS_DestroyPodium_StartDriving(void)
{
	s_resumes++;
}

void CS_LoadBoss(const struct BossCutsceneData *scene)
{
	s_loaded = *scene;
	s_loads++;
}

void MEMPACK_SwapPacks(int index)
{
	(void)index;
}

struct Thread *CS_Thread_Init(s32 model, const char *name, struct CsThreadInitData *init, s16 yaw, struct Thread *parent)
{
	(void)model;
	(void)name;
	(void)init;
	(void)yaw;
	(void)parent;
	return NULL;
}
void DecalFont_DrawLine(char *text, s16 x, s16 y, s16 font, s16 flags)
{
	(void)text;
	(void)font;
	(void)flags;
	s_prompts++;
	s_promptX = x;
	s_promptY = y;
}

void VehStuckProc_RIP_Init(struct Thread *thread, struct Driver *driver)
{
	(void)thread;
	(void)driver;
}

void TakeCupProgress_Activate(s16 stringIndex)
{
	(void)stringIndex;
}

int CAM_Path_GetNumPoints(void)
{
	return 0;
}

u8 CAM_Path_Move(int frame, s16 *pos, s16 *rot, s16 *flags)
{
	(void)frame;
	(void)pos;
	(void)rot;
	(void)flags;
	return 0;
}
void MainRaceTrack_RequestLoad(s16 level)
{
	s_levelRequests++;
	s_requestedLevel = level;
}

static bool s_goodGuy = true;
static int s_voice;

b32 VehPickupItem_MaskBoolGoodGuy(struct Driver *driver)
{
	(void)driver;
	return s_goodGuy;
}

int CDSYS_XAPlay(int category, int index)
{
	s_voice = category == 1 ? index : -1;
	return 0;
}

void RaceFlag_SetDrawOrder(b32 after)
{
	(void)after;
}

static void Reset(int mode, int index, CutscenePhase phase)
{
	memset(&sdata_static, 0, sizeof(sdata_static));
	memset(&s_tracker, 0, sizeof(s_tracker));
	memset(&s_pads, 0, sizeof(s_pads));
	memset(&g_config, 0, sizeof(g_config));
	CS_OVR233_ResetData();
	sdata->gGT = &s_tracker;
	sdata->gGamepads = &s_pads;
	g_config.bossCutscenes = mode;
	CS_BOSS_INDEX = index;
	CS_PHASE = phase;
	s_tracker.gameMode2 = VEH_FREEZE_PODIUM;
	s_tracker.podiumRewardID = STATIC_KEY;
	s_beatBoss = true;
	s_custom = s_opensBoss = false;
	s_stops = s_resumes = s_loads = s_prompts = 0;
	s_levelRequests = 0;
	s_tracker.levelID = N_SANITY_BEACH;
	for (int hub = 0; hub < LOAD_ADV_HUB_COUNT; hub++)
	{
		s_rules.bosses[hub] = (struct AdventureBoss){.character = (u8)AdventureRules_BossCharacter(hub), .weapons = (u8)hub};
	}
}

static void TestPodiumExitRequestsLoadOnce(void)
{
	CTR_TEST_SECTION("podium exit requests the menu once");
	for (int skip = 0; skip <= 1; skip++)
	{
		struct CsPodiumCameraThreadObj podium = {0};
		struct Thread camera = {0};
		struct Driver driver = {0};
		Reset(BOSS_CUTSCENES_UNSKIPPABLE, ROO_START, CS_WAIT_INPUT);
		g_config.skipPodiumCeremonies = skip;
		g_config.loadingScreen = LOADING_SCREEN_FADE;
		s_tracker.drivers[0] = &driver;
		camera.object = &podium;
		if (!skip)
		{
			s_pads.gamepad[0].buttonsTapped = BTN_CROSS_one;
		}

		CS_Camera_ThTick_Podium(&camera);
		CTR_TEST_CHECK(s_levelRequests == 1 && s_requestedLevel == MAIN_MENU_LEVEL, "podium exit requests the main menu");
		CTR_TEST_CHECK((camera.flags & THREAD_FLAG_DEAD) != 0, "the camera retires so it cannot restart the loading fade each frame");
	}
}

static void TestModesAndPrompt(void)
{
	CTR_TEST_SECTION("default playback and Start-to-skip");
	struct Thread camera = {0};
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, ROO_START, CS_WAIT_END);
	s_pads.gamepad[0].buttonsTapped = BTN_START;
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_stops == 0 && s_resumes == 0 && camera.flags == 0, "Start cannot skip vanilla scenes");
	CTR_TEST_CHECK(s_prompts == 0, "vanilla scenes have no skip prompt");

	Reset(BOSS_CUTSCENES_SKIPPABLE, ROO_START, CS_WAIT_END);
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_prompts == 1 && s_promptX == 256 && s_promptY < 166, "skip prompt is centered above the subtitle box");
	CTR_TEST_CHECK(s_resumes == 0, "skippable scenes wait for input");
	s_pads.gamepad[0].buttonsTapped = BTN_START | BTN_CROSS_one;
	sdata->AnyPlayerTap = BTN_START | BTN_CROSS_one;
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_stops == 1 && s_resumes == 1, "Start stops dialogue and resumes driving");
	CTR_TEST_CHECK(s_pads.gamepad[0].buttonsTapped == BTN_CROSS_one, "skip consumes Start before the per-player pause check without clearing other buttons");
	CTR_TEST_CHECK(sdata->AnyPlayerTap == BTN_CROSS_one, "skip also consumes the aggregate Start tap");
	CTR_TEST_CHECK((camera.flags & THREAD_FLAG_DEAD) != 0 && CS_FINISHED == 1, "skipped scene and camera finish together");
	CTR_TEST_CHECK(s_tracker.podiumRewardID == NOFUNC && (s_tracker.gameMode2 & VEH_FREEZE_PODIUM) == 0, "skip clears the reward handoff and freeze");
	CTR_TEST_CHECK(s_tracker.overlayTransition == 3 && s_tracker.pushBuffer_UI.fadeFromBlack_desiredResult == FP_ONE, "skip schedules overlay restoration and clears a pending fade");
}

static void TestAllAutomaticSkips(void)
{
	CTR_TEST_SECTION("every real boss script can be bypassed before model loading");
	for (int index = 0; index < BOSS_CUTSCENE_COUNT; index++)
	{
		struct Thread camera = {0};
		struct Thread actor = {0};
		Reset(BOSS_CUTSCENES_SKIP, index, CS_WAIT_INPUT);
		s_tracker.levelID = index == PINSTRIPE_BEAT ? GEM_STONE_VALLEY : N_SANITY_BEACH;
		s_tracker.threadBuckets[OTHER].thread = &actor;
		CS_Camera_ThTick_Boss(&camera);
		CTR_TEST_CHECK(s_loads == 0 && s_prompts == 0, "automatic skip needs neither boss assets nor a prompt");
		CTR_TEST_CHECK((actor.flags & THREAD_FLAG_DEAD) != 0, "skip retires remaining ceremony actors");
		if (index == PINSTRIPE_BEAT)
		{
			CTR_TEST_CHECK(CS_BOSS_INDEX == OXIDE_TROPHIES && s_resumes == 0, "Pinstripe hands off to Oxide without restoring gameplay early");
			CS_Camera_ThTick_Boss(&camera);
		}
		CTR_TEST_CHECK(CS_FINISHED == 1 && s_resumes == 1 && (camera.flags & THREAD_FLAG_DEAD) != 0, "automatic skip returns to gameplay");
	}

	struct Thread camera = {0};
	Reset(BOSS_CUTSCENES_SKIPPABLE, PINSTRIPE_BEAT, CS_WAIT_END);
	s_tracker.levelID = GEM_STONE_VALLEY;
	s_tracker.currAdvProfile.numRelics = ADV_OXIDE_FINAL_RELIC_COUNT;
	s_pads.gamepad[0].buttonsTapped = BTN_START;
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(CS_BOSS_INDEX == OXIDE_RELICS_GEMSTONE && CS_PHASE == CS_WAIT_INPUT, "Pinstripe uses the relic challenge when all relics are owned");
	CTR_TEST_CHECK(s_resumes == 0 && camera.flags == 0, "a manual skip leaves the chained scene available to watch");
	CTR_TEST_CHECK((s_pads.gamepad[0].buttonsTapped & BTN_START) == 0, "a chained scene skip also consumes the pause input");
}

static void TestBossDefeatFollowsTheBoss(void)
{
	CTR_TEST_SECTION("the boss defeat scene follows the boss, not the key");
	struct Driver driver = {0};
	struct Instance inst = {0};
	struct Level level = {0};
	struct SpawnPosRot podium = {0};
	struct SpawnType2 spawns[2] = {0};
	spawns[1].coords.posRot = &podium;
	level.ptrSpawnType2_PosRot = spawns;
	driver.instSelf = &inst;

	// The player stands on the podium, so only the reward can send them to a boss scene.
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, ROO_START, CS_WAIT_INPUT);
	s_tracker.drivers[0] = &driver;
	s_tracker.level1 = &level;
	CTR_TEST_CHECK(CS_Camera_BoolGotoBoss(), "a first boss win plays its scene");
	s_tracker.podiumRewardID = STATIC_TROPHY;
	CTR_TEST_CHECK(CS_Camera_BoolGotoBoss(), "whatever the boss gave");
	s_tracker.podiumRewardID = STATIC_KEY;
	s_beatBoss = false;
	CTR_TEST_CHECK(!CS_Camera_BoolGotoBoss(), "a key won elsewhere plays none");
}

// What the boss camera loads for the scene it would play on its own.
static const struct BossCutsceneData *LoadScene(int level, bool beaten)
{
	struct Thread camera = {0};
	s_tracker.levelID = level;
	s_beatBoss = beaten;
	CS_BOSS_INDEX = -1;
	CS_PHASE = CS_FADE_OUT;
	CS_Camera_ThTick_Boss(&camera);
	return &s_loaded;
}

static bool ActsAs(const struct BossCutsceneData *scene, int actor, int place)
{
	const struct BossCutsceneData *own = &D233.bossCS[actor];
	return memcmp(scene->fileIDs, own->fileIDs, sizeof(own->fileIDs)) == 0 && scene->opcode == own->opcode &&
	       memcmp(&scene->bossPos, &D233.bossCS[place].bossPos, sizeof(own->bossPos)) == 0;
}

static void TestBossesInOtherGarages(void)
{
	CTR_TEST_SECTION("scenes show the boss of the garage");
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, ROO_START, CS_FADE_OUT);
	for (int index = 0; index < BOSS_CUTSCENE_COUNT; index++)
	{
		const struct BossCutsceneData scene = CS_Camera_CastBossScene(index);
		CTR_TEST_CHECK(memcmp(&scene, &D233.bossCS[index], sizeof(scene)) == 0, "the original bosses keep their scenes");
	}
	s_rules.bosses[ADV_HUB_N_SANITY_BEACH].character = PINSTRIPE;
	s_rules.bosses[ADV_HUB_CITADEL_CITY].character = NITROS_OXIDE;
	s_rules.bosses[ADV_HUB_GEM_STONE_VALLEY].character = RIPPER_ROO;
	CTR_TEST_CHECK(ActsAs(LoadScene(N_SANITY_BEACH, false), PINSTRIPE_START, ROO_START), "an introduction");
	CTR_TEST_CHECK(ActsAs(LoadScene(N_SANITY_BEACH, true), PINSTRIPE_BEAT, ROO_BEAT), "a defeat");
	CTR_TEST_CHECK(!CS_Camera_NextBossScene(), "which no other scene follows there");
	CTR_TEST_CHECK(ActsAs(LoadScene(GEM_STONE_VALLEY, true), ROO_START, OXIDE_TROPHIES),
	               "Oxide has nothing to say when beaten, so the next boss speaks at once");
	CTR_TEST_CHECK(CS_Camera_BoolGotoBoss(), "from Gem Stone Valley's podium");
	s_rules.bosses[ADV_HUB_CITADEL_CITY].character = PAPU_PAPU;
	CTR_TEST_CHECK(ActsAs(LoadScene(GEM_STONE_VALLEY, true), PAPU_BEAT, PINSTRIPE_BEAT), "Citadel City's boss is beaten in Gem Stone Valley");
	CTR_TEST_CHECK(CS_Camera_NextBossScene() && CS_BOSS_INDEX == OXIDE_TROPHIES, "whose own boss follows");
	s_custom = true;
	LoadScene(GEM_STONE_VALLEY, true);
	CTR_TEST_CHECK(!CS_Camera_NextBossScene() && CS_Camera_BoolGotoBoss(), "but not in a custom adventure that keeps them closed");
	s_rules.bosses[ADV_HUB_CITADEL_CITY].character = NITROS_OXIDE;
	CTR_TEST_CHECK(!CS_Camera_BoolGotoBoss(), "where the podium has no scene when Oxide was the one beaten");
	s_opensBoss = true;
	CTR_TEST_CHECK(CS_Camera_BoolGotoBoss(), "unless that win opened their garage");
	s_rules.bosses[ADV_HUB_CITADEL_CITY].character = PAPU_PAPU;
	LoadScene(GEM_STONE_VALLEY, true);
	CTR_TEST_CHECK(CS_Camera_NextBossScene() && CS_BOSS_INDEX == OXIDE_TROPHIES, "which then follows the defeat");
	CTR_TEST_CHECK(ActsAs(LoadScene(CITADEL_CITY, false), PAPU_START, PINSTRIPE_START), "Citadel City's boss is introduced at its garage");
	CTR_TEST_CHECK(ActsAs(LoadScene(CITADEL_CITY, true), PAPU_BEAT, PINSTRIPE_START), "where a defeat shown in that hub stands too");
	CTR_TEST_CHECK(!CS_Camera_NextBossScene() && CS_Camera_BoolGotoBoss(), "and no other scene follows");
	s_custom = false;
	s_rules.bosses[ADV_HUB_N_SANITY_BEACH].character = NITROS_OXIDE;
	s_tracker.levelID = N_SANITY_BEACH;
	CTR_TEST_CHECK(!CS_Camera_BoolGotoBoss(), "Oxide beaten in another hub leaves the podium without a scene");
}

static void TestBossesWithoutScenes(void)
{
	CTR_TEST_SECTION("bosses without scenes leave the player at the garage");
	struct Thread camera = {0};
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, -1, CS_WAIT_INPUT);
	s_beatBoss = false;
	s_rules.bosses[ADV_HUB_N_SANITY_BEACH].character = PURA;
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_loads == 0 && s_resumes == 1 && CS_FINISHED == 1 && s_tracker.podiumRewardID == NOFUNC && (camera.flags & THREAD_FLAG_DEAD) != 0,
	               "an introduction ends at once");
	strcpy(s_rules.bosses[ADV_HUB_N_SANITY_BEACH].custom, "my.roo");
	s_rules.bosses[ADV_HUB_N_SANITY_BEACH].character = RIPPER_ROO;
	CTR_TEST_CHECK_EQ(CS_Camera_ActedScene(ROO_START), CS_NO_BOSS_SCENE, "a custom character does not borrow the scenes of the one it builds on");

	camera = (struct Thread){0};
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, -1, CS_WAIT_INPUT);
	s_tracker.levelID = GEM_STONE_VALLEY;
	s_rules.bosses[ADV_HUB_GEM_STONE_VALLEY].character = PURA;
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_resumes == 0 && s_loads == 0, "the defeat of one who has it still plays");
	CTR_TEST_CHECK(CS_Camera_NextBossScene(), "and what follows");
	CS_Camera_ThTick_Boss(&camera);
	CTR_TEST_CHECK(s_resumes == 1 && s_loads == 0, "is left out");
}

static void TestAwardVoice(void)
{
	CTR_TEST_SECTION("award layout and voice");
	for (int count = 1; count <= ADV_RULES_MAX_POSITIONS; count++)
	{
		for (int i = 0; i < count; i++)
		{
			const int x = AdventureAward_Offset(i, count);
			CTR_TEST_CHECK(x == -AdventureAward_Offset(count - i - 1, count), "the award row is centered");
			CTR_TEST_CHECK(!i || x > AdventureAward_Offset(i - 1, count), "each tier has a distinct place in order");
		}
	}
	Reset(BOSS_CUTSCENES_UNSKIPPABLE, ROO_START, CS_WAIT_INPUT);
	s_tracker.podiumRewardID = NOFUNC;
	s_award.count = 1;
	CS_Podium_PlayAwardVoice(STATIC_TOKEN);
	CTR_TEST_CHECK_EQ(s_voice, ADV_MASK_HINT_ID_CTR_TOKEN_AWARDED, "Aku Aku announces a token without a podium");
	s_goodGuy = false;
	CS_Podium_PlayAwardVoice(STATIC_KEY);
	CTR_TEST_CHECK_EQ(s_voice, ADV_MASK_HINT_ID_KEY_AWARDED + ADV_MASK_HINT_UKA_UKA_XA_OFFSET, "Uka Uka announces the actual custom prize");
	s_goodGuy = true;
	s_award.count = 2;
	s_voice = -1;
	const int stops = s_stops;
	CS_Podium_PlayAwardVoice(STATIC_KEY);
	CTR_TEST_CHECK(s_voice == -1 && s_stops == stops, "multiple prizes neither announce one prize nor interrupt XA");
}

int main(void)
{
	TestModesAndPrompt();
	TestAllAutomaticSkips();
	TestPodiumExitRequestsLoadOnce();
	TestBossDefeatFollowsTheBoss();
	TestBossesInOtherGarages();
	TestBossesWithoutScenes();
	TestAwardVoice();
	return CtrTest_Summary();
}
