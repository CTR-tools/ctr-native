#include <shared/ctr_test.h>
#include "retail_fixture.h"

struct sData sdata_static;
struct Data data;
struct OverlayDATA_232 D232;
struct OverlayRDATA_232 R232;
NativeConfig g_config;

#include <game/adventure-rules/AdventureRules.c>
#include <game/adventure-rules/AdventureProgress.c>
#include <game/adventure-rules/AdventureValidation.c>
#include <game/adventure-rules/AdventureRetailBits.c>
#include <game/adventure-rules/AdventureSave.c>
#include <game/adventure-rules/AdventureSession.c>
#include <game/232/AH_Requirements.c>
#include <game/232/AH_Door.c>

static int s_hint;

void MainFrame_RequestMaskHint(s16 hint, s16 interrupt)
{
	(void)interrupt;
	if (!g_config.skipHints)
	{
		s_hint = hint;
		AH_HINT_STATE = 1;
	}
}

void CAM_SetDesiredPosRot(struct CameraDC *camera, const SVec3 *pos, const SVec3 *rot)
{
	(void)pos;
	(void)rot;
	camera->flags |= CAMERA_FLAG_TRANSITION_AWAY;
}

// The door advances without graphics, sound or a controller.
int MATH_Cos(u32 angle) { (void)angle; return FP_ONE; }
int MATH_Sin(u32 angle) { (void)angle; return 0; }
void ConvertRotToMatrix(MATRIX *m, const SVec3 *rot) { (void)m; (void)rot; }
void Vector_SpecLightSpin3D(struct Instance *inst, const SVec3 *rot, const SVec3 *light) { (void)inst; (void)rot; (void)light; }
u32 UI_AdventurePrizeColor(int reward) { (void)reward; return 0; }
int OtherFX_Play(u32 id, int flags) { (void)id; (void)flags; return 0; }
int OtherFX_Play_LowLevel(u32 id, u8 spam, u32 flags) { (void)id; (void)spam; (void)flags; return 0; }
void GAMEPAD_JogCon2(struct Driver *d, u8 val, s16 time) { (void)d; (void)val; (void)time; }
void INSTANCE_Death(struct Instance *inst) { (void)inst; }
struct Thread *PROC_BirthWithObject(ThreadFlags flags, void *tick, const char *name, struct Thread *parent)
{
	(void)flags; (void)tick; (void)name; (void)parent;
	return NULL;
}
struct Instance *INSTANCE_Birth3D(struct Model *model, const char *name, struct Thread *t)
{
	(void)model; (void)name; (void)t;
	return NULL;
}
void VehPhysProc_Driving_Init(struct Thread *t, struct Driver *d) { (void)t; (void)d; }
void VehPhysProc_FreezeEndEvent_Init(struct Thread *t, struct Driver *d) { (void)t; (void)d; }

static void TestDoor(AdventureHubDoorID id, bool skip, bool seen)
{
	static struct GameTracker tracker;
	memset(&tracker, 0, sizeof(tracker));
	sdata->gGT = &tracker;
	tracker.levelID = N_SANITY_BEACH;
	tracker.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA;
	tracker.gameMode2 = VEH_FREEZE_DOOR;
	struct Instance kart = {0};
	kart.matrix.t[0] = AH_DOOR_PAIR_OFFSET / 2;
	struct Driver driver = {.instSelf = &kart};
	tracker.drivers[0] = &driver;
	struct InstDef def = {0};
	struct Instance left = {.instDef = &def}, right = {0};
	struct WoodDoor door = {.doorID = id, .otherDoor = &right};
	struct Thread thread = {.inst = &left, .object = &door};
	struct CameraDC *camera = tracker.cameraDC;
	g_config.skipHints = skip;
	s_hint = -1;
	AH_HINT_STATE = 0;
	memset(&GAME_ADV_PROGRESS, 0, sizeof(GAME_ADV_PROGRESS));
	UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_BOSS_KEY);
	if (id == AH_DOOR_BEACH_TO_GLACIER_PARK)
	{
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_BOSS_KEY + 1);
	}
	if (seen)
	{
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_HINT_NEW_WORLD_GREETING);
	}

	const int frames = AH_DOOR_KEY_SPIN_FRAMES + AH_DOOR_OPEN_ROTATION / AH_DOOR_OPEN_ROTATION_STEP + 1;
	for (int i = 0; i < frames; i++)
	{
		AH_Door_ThTick(&thread);
	}
	CTR_TEST_CHECK(AdventureSession_DoorOpen(AdventureSession_FindDoor(tracker.levelID, id)), "the keys open the selected gate");
	CTR_TEST_CHECK(camera->flags & CAMERA_FLAG_TRANSITION_BACK, "opening the gate sends the camera back");
	AH_Door_ThTick(&thread);
	CTR_TEST_CHECK((tracker.gameMode2 & VEH_FREEZE_DOOR) && s_hint == -1, "the kart waits for the camera");
	camera->flags = 0;
	if (skip || seen)
	{
		kart.matrix.t[0] += AH_DOOR_PAIR_OFFSET;
		AH_Door_ThTick(&thread);
		CTR_TEST_CHECK(tracker.gameMode2 & VEH_FREEZE_DOOR, "a distant open gate cannot release another gate's freeze");
		kart.matrix.t[0] -= AH_DOOR_PAIR_OFFSET;
		AH_Door_ThTick(&thread);
		CTR_TEST_CHECK(s_hint == -1 && !(tracker.gameMode2 & VEH_FREEZE_DOOR) && driver.funcPtrs[DRIVER_FUNC_INIT] == VehPhysProc_Driving_Init,
		               "driving resumes when no greeting will play");
	}
	else
	{
		AH_Door_ThTick(&thread);
		CTR_TEST_CHECK_EQ(s_hint, ADV_MASK_HINT_ID_NEW_WORLD_GREETING, "the new area greeting follows the camera");
		UNLOCK_ADV_BIT(GAME_ADV_PROGRESS.rewards, s_hint + ADV_REWARD_FIRST_HINT);
		AH_Door_ThTick(&thread);
		CTR_TEST_CHECK(tracker.gameMode2 & VEH_FREEZE_DOOR, "an active greeting keeps the kart frozen");
	}
}

int main(void)
{
	(void)AH_Requirements_SelectDigits; // Only warp pads use this part of the shared overlay.
	struct RetailFixture retail;
	RetailFixture_Init(&retail);
	memcpy(D232.keysNeededByHub, retail.keysNeeded, sizeof(retail.keysNeeded));
	CTR_TEST_SECTION("First boss key with hints skipped, enabled or already seen");
	TestDoor(AH_DOOR_BEACH_TO_GEMSTONE_VALLEY, true, false);
	TestDoor(AH_DOOR_BEACH_TO_GEMSTONE_VALLEY, false, false);
	TestDoor(AH_DOOR_BEACH_TO_GEMSTONE_VALLEY, false, true);
	CTR_TEST_SECTION("The same freeze at the two-key gate");
	TestDoor(AH_DOOR_BEACH_TO_GLACIER_PARK, true, false);
	return CtrTest_Summary();
}
