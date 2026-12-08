#include "VehCommon.h"

char s_oxide[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "oxide";
char s_fake[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "fake";
char s_pen[0x14] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "pen";
char s_ntropy[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "ntropy";
char s_joe[0x14] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "joe";
char s_roo[0x14] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "roo";
char s_papu[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "papu";
char s_pinstripe[0x1c] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "pinstripe";
char s_pura[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "pura";
char s_polar[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "polar";
char s_dingo[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "dingo";
char s_ngin[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "ngin";
char s_coco[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "coco";
char s_tiny[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "tiny";
char s_cortex[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "cortex";
char s_crash[0x18] CTR_PSX_MATCH_SECTION(".rdata.character_names") = "crash";
// NOTE(aalhendi): The first-key exit compares this exact, zero-padded door name.
char s_door5[0x18] CTR_PSX_MATCH_SECTION(".rdata.s_door5") = "door#5";

struct MetaDataCHAR MetaDataCharacters[0x10] CTR_PSX_MATCH_SECTION(".data.MetaDataCharacters") = {[CRASH_BANDICOOT] =
                                                                                                      {
                                                                                                          .name_Debug = s_crash,
                                                                                                          .name_LNG_long = 44,
                                                                                                          .name_LNG_short = 60,
                                                                                                          .iconID = 32,
                                                                                                          .engineID = BALANCED,
                                                                                                      },
                                                                                                  [NEO_CORTEX] =
                                                                                                      {
                                                                                                          .name_Debug = s_cortex,
                                                                                                          .name_LNG_long = 45,
                                                                                                          .name_LNG_short = 61,
                                                                                                          .iconID = 33,
                                                                                                          .engineID = BALANCED,
                                                                                                      },
                                                                                                  [TINY_TIGER] =
                                                                                                      {
                                                                                                          .name_Debug = s_tiny,
                                                                                                          .name_LNG_long = 46,
                                                                                                          .name_LNG_short = 62,
                                                                                                          .iconID = 34,
                                                                                                          .engineID = SPEED,
                                                                                                      },
                                                                                                  [COCO_BANDICOOT] =
                                                                                                      {
                                                                                                          .name_Debug = s_coco,
                                                                                                          .name_LNG_long = 47,
                                                                                                          .name_LNG_short = 63,
                                                                                                          .iconID = 35,
                                                                                                          .engineID = ACCEL,
                                                                                                      },
                                                                                                  [N_GIN] =
                                                                                                      {
                                                                                                          .name_Debug = s_ngin,
                                                                                                          .name_LNG_long = 48,
                                                                                                          .name_LNG_short = 64,
                                                                                                          .iconID = 36,
                                                                                                          .engineID = ACCEL,
                                                                                                      },
                                                                                                  [DINGODILE] =
                                                                                                      {
                                                                                                          .name_Debug = s_dingo,
                                                                                                          .name_LNG_long = 49,
                                                                                                          .name_LNG_short = 65,
                                                                                                          .iconID = 37,
                                                                                                          .engineID = SPEED,
                                                                                                      },
                                                                                                  [POLAR] =
                                                                                                      {
                                                                                                          .name_Debug = s_polar,
                                                                                                          .name_LNG_long = 50,
                                                                                                          .name_LNG_short = 66,
                                                                                                          .iconID = 38,
                                                                                                          .engineID = TURN,
                                                                                                      },
                                                                                                  [PURA] =
                                                                                                      {
                                                                                                          .name_Debug = s_pura,
                                                                                                          .name_LNG_long = 51,
                                                                                                          .name_LNG_short = 67,
                                                                                                          .iconID = 39,
                                                                                                          .engineID = TURN,
                                                                                                      },
                                                                                                  [PINSTRIPE] =
                                                                                                      {
                                                                                                          .name_Debug = s_pinstripe,
                                                                                                          .name_LNG_long = 52,
                                                                                                          .name_LNG_short = 68,
                                                                                                          .iconID = 43,
                                                                                                          .engineID = ACCEL,
                                                                                                      },
                                                                                                  [PAPU_PAPU] =
                                                                                                      {
                                                                                                          .name_Debug = s_papu,
                                                                                                          .name_LNG_long = 53,
                                                                                                          .name_LNG_short = 69,
                                                                                                          .iconID = 41,
                                                                                                          .engineID = SPEED,
                                                                                                      },
                                                                                                  [RIPPER_ROO] =
                                                                                                      {
                                                                                                          .name_Debug = s_roo,
                                                                                                          .name_LNG_long = 54,
                                                                                                          .name_LNG_short = 70,
                                                                                                          .iconID = 40,
                                                                                                          .engineID = TURN,
                                                                                                      },
                                                                                                  [KOMODO_JOE] =
                                                                                                      {
                                                                                                          .name_Debug = s_joe,
                                                                                                          .name_LNG_long = 55,
                                                                                                          .name_LNG_short = 71,
                                                                                                          .iconID = 42,
                                                                                                          .engineID = BALANCED,
                                                                                                      },
                                                                                                  [N_TROPY] =
                                                                                                      {
                                                                                                          .name_Debug = s_ntropy,
                                                                                                          .name_LNG_long = 56,
                                                                                                          .name_LNG_short = 72,
                                                                                                          .iconID = 44,
                                                                                                          .engineID = SPEED,
                                                                                                      },
                                                                                                  [PENTA_PENGUIN] =
                                                                                                      {
                                                                                                          .name_Debug = s_pen,
                                                                                                          .name_LNG_long = 58,
                                                                                                          .name_LNG_short = 74,
                                                                                                          .iconID = 53,
                                                                                                          .engineID = TURN,
                                                                                                      },
                                                                                                  [FAKE_CRASH] =
                                                                                                      {
                                                                                                          .name_Debug = s_fake,
                                                                                                          .name_LNG_long = 59,
                                                                                                          .name_LNG_short = 75,
                                                                                                          .iconID = 54,
                                                                                                          .engineID = BALANCED,
                                                                                                      },
                                                                                                  [NITROS_OXIDE] = {
                                                                                                      .name_Debug = s_oxide,
                                                                                                      .name_LNG_long = 57,
                                                                                                      .name_LNG_short = 73,
                                                                                                      .iconID = 55,
                                                                                                      .engineID = BALANCED,
                                                                                                  }};
s16 g_characterIDs[8] CTR_PSX_MATCH_SECTION(".data.g_characterIDs") = {0, 1, 2, 3, 4, 5, 6, 7};

#define PHYSWRAP(b, c, d, e, f, g) .unusedDebugStr = 0, .offset = b, .size = c, .value = {d, e, f, g}
struct MetaPhys g_metaPhys[65] CTR_PSX_MATCH_SECTION(".data.g_metaPhys") = {
    {PHYSWRAP(GRAVITY_OFFSET, 2, 900, 900, 900, 900)},
    {PHYSWRAP(JUMP_OFFSET, 2, 4596, 4596, 4596, 4596)},
    {PHYSWRAP(PEDAL_FRICTION_PERPENDICULAR_OFFSET, 2, 350, 350, 350, 350)},
    {PHYSWRAP(PEDAL_FRICTION_FORWARD_OFFSET, 2, 120, 120, 120, 120)},
    {PHYSWRAP(NO_PEDAL_FRICTION_PERPENDICULAR_OFFSET, 2, 425, 425, 425, 425)},
    {PHYSWRAP(NO_PEDAL_FRICTION_FORWARD_OFFSET, 2, 120, 120, 120, 120)},
    {PHYSWRAP(BRAKE_FRICTION_OFFSET, 2, 260, 260, 260, 260)},
    {PHYSWRAP(DRIFT_CURVE_OFFSET, 2, 120, 120, 120, 120)},
    {PHYSWRAP(DRIFT_FRICTION_OFFSET, 2, 120, 120, 120, 120)},
    {PHYSWRAP(ACCEL_CLASS_STAT_OFFSET, 2, 480, 544, 448, 512)},
    {PHYSWRAP(ACCEL_RESERVES_OFFSET, 2, 1152, 1152, 1152, 1152)},
    {PHYSWRAP(SPEED_CLASS_STAT_OFFSET, 2, 13140, 13520, 13900, 12950)},
    {PHYSWRAP(ACCEL_SPEED_CLASS_STAT_OFFSET, 2, 14640, 15020, 15400, 14450)},
    {PHYSWRAP(SINGLE_TURBO_SPEED_OFFSET, 2, 2048, 2048, 2048, 2048)},
    {PHYSWRAP(SACRED_FIRE_SPEED_OFFSET, 2, 4096, 4096, 4096, 4096)},
    {PHYSWRAP(BACKWARD_SPEED_OFFSET, 2, 5120, 5120, 5120, 5120)},
    {PHYSWRAP(MASK_SPEED_OFFSET, 2, 3900, 3900, 3900, 3900)},
    {PHYSWRAP(DAMAGED_SPEED_OFFSET, 2, 4096, 4096, 4096, 4096)},
    {PHYSWRAP(TURN_RATE_OFFSET, 1, 28, 26, 24, 30)},
    {PHYSWRAP(BACKWARD_TURN_RATE_OFFSET, 1, 48, 48, 48, 48)},
    {PHYSWRAP(TURN_DECREASE_RATE_OFFSET, 2, 4080, 9080, 5666, 7252)},
    {PHYSWRAP(TURN_INPUT_DELAY_OFFSET, 2, 5000, 4500, 4000, 5500)},
    {PHYSWRAP(PRE_TURBO_OFFSET, 2, 1000, 750, 500, 1250)},
    {PHYSWRAP(TERMINAL_VELOCITY_OFFSET, 2, 20480, 20480, 20480, 20480)},
    {PHYSWRAP(TERRAIN_FRICTION_BOOST_OFFSET, 2, 256, 256, 256, 256)},
    {PHYSWRAP(STEER_ACCEL_STAGE4_FIRST_FRAME_OFFSET, 1, 64, 64, 64, 64)},
    {PHYSWRAP(STEER_ACCEL_STAGE2_FIRST_FRAME_OFFSET, 1, 4, 4, 4, 4)},
    {PHYSWRAP(STEER_ACCEL_STAGE2_FRAME_LENGTH_OFFSET, 1, 8, 8, 8, 8)},
    {PHYSWRAP(STEER_ACCEL_STAGE1_MAX_STEER_OFFSET, 2, 3072, 3072, 3072, 3072)},
    {PHYSWRAP(STEER_ACCEL_STAGE1_MIN_STEER_OFFSET, 2, 0, 0, 0, 0)},
    {PHYSWRAP(STEER_ACCEL_TURN_VEL_SCALE_OFFSET, 2, 128, 128, 128, 128)},
    {PHYSWRAP(STEER_ACCEL_TURN_VEL_LIMIT_OFFSET, 2, 0, 0, 0, 0)},
    {PHYSWRAP(MODEL_ROT_VEL_MAX_OFFSET, 2, 350, 350, 350, 350)},
    {PHYSWRAP(MODEL_ROT_VEL_MIN_OFFSET, 2, 450, 450, 450, 450)},
    {PHYSWRAP(MODEL_TURN_COUNTER_STEER_STRENGTH_OFFSET, 1, 30, 30, 30, 30)},
    {PHYSWRAP(MODEL_TURN_RETURN_STRENGTH_OFFSET, 1, 20, 20, 20, 20)},
    {PHYSWRAP(MODEL_TURN_NEGATIVE_RETURN_STRENGTH_OFFSET, 1, 60, 60, 60, 60)},
    {PHYSWRAP(MODEL_TURN_VELOCITY_LERP_OFFSET, 1, 10, 10, 10, 10)},
    {PHYSWRAP(TURN_RESIST_MIN_OFFSET, 1, 32, 32, 32, 32)},
    {PHYSWRAP(TURN_RESIST_MAX_OFFSET, 1, 224, 224, 224, 224)},
    {PHYSWRAP(STEER_VEL_DRIFT_SWITCH_WAY_OFFSET, 1, -10, -10, -10, -10)},
    {PHYSWRAP(STEER_VEL_DRIFT_STANDARD_OFFSET, 1, 22, 22, 22, 22)},
    {PHYSWRAP(DRIFT_TURN_BASE_OFFSET, 1, 14, 10, 5, 18)},
    {PHYSWRAP(DRIFT_TURN_STARTUP_SCALE_OFFSET, 1, 100, 100, 100, 100)},
    {PHYSWRAP(DRIFT_TURN_RAMP_FRAMES_OFFSET, 1, 60, 60, 60, 60)},
    {PHYSWRAP(DRIFT_FRAMES_TILL_SPINOUT_OFFSET, 1, 60, 60, 60, 60)},
    {PHYSWRAP(DRIFT_SPIN_RATE_ACCEL_OFFSET, 2, 3000, 3000, 3000, 3000)},
    {PHYSWRAP(DRIFT_SPIN_RATE_DECEL_OFFSET, 2, 500, 500, 500, 500)},
    {PHYSWRAP(DRIFT_CAMERA_SPIN_RATE_OFFSET, 2, 384, 384, 384, 384)},
    {PHYSWRAP(DRIFT_CAMERA_LERP_STEP_OFFSET, 1, 16, 16, 16, 16)},
    {PHYSWRAP(DRIFT_RELEASE_TURN_ASSIST_FRAMES_OFFSET, 1, 15, 15, 15, 15)},
    {PHYSWRAP(METAPHYS_33_OFFSET, 2, 8192, 8192, 8192, 8192)},
    {PHYSWRAP(METAPHYS_34_OFFSET, 2, 8192, 8192, 8192, 8192)},
    {PHYSWRAP(DRIFT_TURN_SAME_DIRECTION_ANGLE_OFFSET, 2, 300, 300, 300, 300)},
    {PHYSWRAP(DRIFT_TURN_OPPOSITE_DIRECTION_ANGLE_OFFSET, 2, -128, -128, -128, -128)},
    {PHYSWRAP(DRIFT_TURN_ANGLE_SCALE_OFFSET, 2, 768, 768, 768, 768)},
    {PHYSWRAP(TURBO_MAX_ROOM_OFFSET, 1, 30, 30, 30, 30)},
    {PHYSWRAP(TURBO_LOW_ROOM_WARNING_OFFSET, 1, 15, 15, 15, 15)},
    {PHYSWRAP(TURBO_FULL_BAR_RESERVE_GAIN_OFFSET, 1, 60, 60, 60, 60)},
    {PHYSWRAP(DRIFT_BOOST_DURATION_FRAMES_OFFSET, 1, 15, 15, 15, 15)},
    {PHYSWRAP(DRIFT_BOOST_AXIS_KICK_RATE_OFFSET, 1, 36, 36, 36, 36)},
    {PHYSWRAP(COLLISION_WEIGHT_OFFSET, 2, 256, 256, 300, 200)},
    {PHYSWRAP(SLOPE_FORWARD_SPEED_BONUS_OFFSET, 2, 5120, 5120, 5120, 5120)},
    {PHYSWRAP(SIDE_SPEED_CLAMP_OFFSET, 2, 2560, 2560, 2560, 2560)},
    {PHYSWRAP(PROTOTYPE_KEY_OFFSET, 4, 15, 15, 15, 15)},
};
#undef PHYSWRAP


enum
{
	VEH_BIRTH_ADV_RETURN_LEVEL_COUNT = 0x14,
	VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET = 0x80,
	VEH_BIRTH_COLL_PROBE_TOP_Y_OFFSET = 0x100,
	VEH_BIRTH_DOOR_FORWARD_OFFSET = 800,
	VEH_BIRTH_DOOR_SIDE_OFFSET = 0x200,
	VEH_BIRTH_DOOR_Y_OFFSET = 0x17a,
	VEH_BIRTH_DOOR_EXIT_SPEED = 0xa00,
	VEH_BIRTH_DRIVER_INSTANCE_SCALE = 0xccc,
	VEH_BIRTH_CHEAT_WUMPA_COUNT = 99,
	VEH_BIRTH_CHEAT_ITEM_TURBO = HELD_ITEM_TURBO,
	VEH_BIRTH_CHEAT_ITEM_BOMB = HELD_ITEM_BOMB_1X,
	VEH_BIRTH_CHEAT_ITEM_MASK = HELD_ITEM_MASK,
	VEH_BIRTH_CHEAT_ITEM_COUNT = 9,
	VEH_BIRTH_CHEAT_DURATION = 0x2d00,
	VEH_BIRTH_META_PHYS_COUNT = len(g_metaPhys),
	VEH_BIRTH_WHEEL_SIZE = 0xccc,
	VEH_BIRTH_RESERVED_0x412_INITIAL = 0x600,
	VEH_BIRTH_STEERING_FRAMES_RESET = 10000,
	VEH_BIRTH_QUIP_NONE = -1,
	VEH_BIRTH_PLAYER_THREAD_FLAGS = SIZE_RELATIVE_POOL_BUCKET(DRIVER_NTSC_RETAIL_SIZE, NONE, LARGE, PLAYER),
};

typedef u32 VehBirthInstDefNameWord CTR_MAY_ALIAS;

void VehBirth_TeleportSelf(struct Driver *d, u32 spawnFlag, int spawnPosY)
{
	SVec3 posTop;
	SVec3 posBottom;
	SVec3 warppadPos;
	struct Driver *driver = d;
	s16 *warppadRot = NULL;
	int spawnOutsideBoss = 0;
	struct InstDef *doorInst;
	struct ScratchpadStruct *sps;
	register struct GameTracker *initialTracker CTR_PSX_REGISTER("$4");

	initialTracker = GAME_TRACKER;
	doorInst = NULL;
	if (initialTracker->level1 == NULL)
	{
		return;
	}

	if (initialTracker->level1->ptr_mesh_info == NULL)
	{
		return;
	}

	sps = CTR_SCRATCHPAD_PTR(struct ScratchpadStruct, 0x108);
	sps->Union.QuadBlockColl.quadFlagsWanted = QUADBLOCK_FLAG_GROUND | QUADBLOCK_FLAG_COLLISION_SURFACE;
	sps->Union.QuadBlockColl.quadFlagsIgnored = 0;
	sps->Union.QuadBlockColl.searchFlags = 0;
	if (initialTracker->numPlyrCurrGame < 3)
	{
		sps->Union.QuadBlockColl.searchFlags = COLL_SEARCH_HIGH_LOD;
	}
	sps->ptr_mesh_info = initialTracker->level1->ptr_mesh_info;

	initialTracker->gameMode2 &= ~VEH_FREEZE_DOOR;

	if ((spawnFlag & VEH_BIRTH_SPAWN_USE_LEVEL_POSITION) != 0)
	{
		if ((GAME_TRACKER->podiumRewardID == STATIC_KEY) && (GAME_TRACKER->currAdvProfile.numKeys == 1))
		{
			register int numInstances CTR_PSX_REGISTER("$3");
			register int instIndex CTR_PSX_REGISTER("$6");
			register int loopLimit CTR_PSX_REGISTER("$7");
			register u8 *nameCursor CTR_PSX_REGISTER("$4");
			register u8 *doorName CTR_PSX_REGISTER("$5");
			register u32 firstNameWord CTR_PSX_REGISTER("$8");
			register int doorModelID CTR_PSX_REGISTER("$9");

			// NOTE(aalhendi): Retail compares the fixed-width door name as four
			// words; the may-alias type keeps those loads valid in native C.
			numInstances = (int)GAME_TRACKER->level1->numInstances;
			doorInst = GAME_TRACKER->level1->ptrInstDefs;
			if (numInstances > 0)
			{
				instIndex = 0;
				doorModelID = STATIC_DOOR;
				doorName = (u8 *)s_door5;
				firstNameWord = ((VehBirthInstDefNameWord *)s_door5)[0];
				loopLimit = numInstances;
				nameCursor = (u8 *)doorInst + 0xc;
			VehBirth_DoorLoop:
				if ((*(s16 *)(nameCursor + 0x30) == doorModelID) && (((VehBirthInstDefNameWord *)doorInst->name)[0] == firstNameWord) &&
				    (*(VehBirthInstDefNameWord *)(nameCursor - 8) == ((VehBirthInstDefNameWord *)doorName)[1]) &&
				    (*(VehBirthInstDefNameWord *)(nameCursor - 4) == ((VehBirthInstDefNameWord *)doorName)[2]) &&
				    (*(VehBirthInstDefNameWord *)nameCursor == ((VehBirthInstDefNameWord *)doorName)[3]))
				{
					goto VehBirth_DoorLoopDone;
				}

				nameCursor += sizeof(*doorInst);
				instIndex++;
				doorInst++;
				if (instIndex < loopLimit)
				{
					goto VehBirth_DoorLoop;
				}

			VehBirth_DoorLoopDone:
			{
				register int foundDoor CTR_PSX_REGISTER("$2") = instIndex < (int)GAME_TRACKER->level1->numInstances;

				if (foundDoor)
				{
					goto VehBirth_DoorFound;
				}
			}

				doorInst = NULL;
			}
			else
			{
				doorInst = NULL;
			}
		VehBirth_DoorFound:;
		}
		else if (GAME_TRACKER->podiumRewardID == STATIC_TROPHY)
		{
			register int rewardIndex CTR_PSX_REGISTER("$6");
			u32 *rewards;
			s16 *trackIDs;
			int trackOffset;

			spawnOutsideBoss = 1;
			rewardIndex = 0;
			rewards = GAME_ADV_PROGRESS.rewards;
			trackIDs = advHubTrackIDs;
			trackOffset = (GAME_TRACKER->levelID - N_SANITY_BEACH) * 8;
			do
			{
				int reward = *(s16 *)((size_t)trackOffset + (size_t)trackIDs) + ADV_REWARD_FIRST_TROPHY;

				if (!CHECK_ADV_BIT(rewards, reward))
				{
					spawnOutsideBoss = 0;
					break;
				}

				rewardIndex++;
				trackOffset += sizeof(s16);
			} while (rewardIndex < 4);

			{
				register int hasAllTrophies CTR_PSX_REGISTER("$2") = spawnOutsideBoss;

				if (hasAllTrophies && CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, GAME_TRACKER->levelID - N_SANITY_BEACH + ADV_REWARD_FIRST_BOSS_KEY))
				{
					spawnOutsideBoss = 0;
				}
			}
		}

		if ((GAME_TRACKER->gameMode2 & SPAWN_AT_BOSS) != 0)
		{
			spawnOutsideBoss = 1;
		}

		if (doorInst != NULL)
		{
			int trig;

			GAME_TRACKER->gameMode2 |= VEH_FREEZE_DOOR;
			trig = MATH_Cos(doorInst->rot.y);
			posBottom.x = doorInst->pos.x + (trig * VEH_BIRTH_DOOR_FORWARD_OFFSET >> FRACTIONAL_BITS) +
			              (MATH_Cos(doorInst->rot.y + ANG_HALF_PI) * VEH_BIRTH_DOOR_SIDE_OFFSET >> FRACTIONAL_BITS);
			posBottom.y = doorInst->pos.y + VEH_BIRTH_DOOR_Y_OFFSET;
			trig = MATH_Sin(doorInst->rot.y);
			posBottom.z = doorInst->pos.z + (trig * VEH_BIRTH_DOOR_FORWARD_OFFSET >> FRACTIONAL_BITS) +
			              (MATH_Sin(doorInst->rot.y + ANG_HALF_PI) * VEH_BIRTH_DOOR_SIDE_OFFSET >> FRACTIONAL_BITS);
		}
		else
		{
			register int shouldSpawnOutside CTR_PSX_REGISTER("$2") = spawnOutsideBoss;

			if (shouldSpawnOutside)
			{
				posBottom.x = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[1].pos.x;
				posBottom.y = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[1].pos.y + VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET;
				posBottom.z = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[1].pos.z;
				goto VehBirth_PositionReady;
			}

			if ((GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) != 0)
			{
				if (GAME_TRACKER->podiumRewardID != NOFUNC)
				{
					posBottom.x = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[0].pos.x;
					posBottom.y = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[0].pos.y + VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET;
					posBottom.z = GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[0].pos.z;
					goto VehBirth_PositionReady;
				}

				{
					int prevLEV = GAME_TRACKER->prevLEV;

					// NOTE(aalhendi): Keep these as separate tests. GCC 2.8 emits the
					// same branch ladder and delay-slot constants as retail.
					if (prevLEV == MAIN_MENU_LEVEL)
					{
						goto VehBirth_StartlinePosition;
					}
					if (prevLEV == ADVENTURE_GARAGE)
					{
						goto VehBirth_StartlinePosition;
					}
					if (prevLEV == -1)
					{
						goto VehBirth_StartlinePosition;
					}
					if (prevLEV == SCRAPBOOK)
					{
						goto VehBirth_StartlinePosition;
					}
					if ((u32)(prevLEV - CREDITS_CRASH) < VEH_BIRTH_ADV_RETURN_LEVEL_COUNT)
					{
						goto VehBirth_StartlinePosition;
					}

					warppadRot = AH_WarpPad_GetSpawnPosRot(CTR_VECTOR_DATA(&(warppadPos)));
					posBottom.x = warppadPos.x;
					posBottom.y = warppadPos.y + VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET;
					posBottom.z = warppadPos.z;
					goto VehBirth_PositionReady;
				}
			}

		VehBirth_StartlinePosition:
		{
			register u8 *spawnOrder CTR_PSX_REGISTER("$3");
			register u32 driverID CTR_PSX_REGISTER("$2");
			register struct GameTracker *tracker CTR_PSX_REGISTER("$4");
			register u32 spawnIndex CTR_PSX_REGISTER("$5");

			spawnOrder = (u8 *)kartSpawnOrderArray;
			driverID = driver->driverID;
			tracker = GAME_TRACKER;
			spawnIndex = spawnOrder[driverID];
			CTR_PSX_KEEP_VALUE(spawnIndex);

			driver->actionsFlagSet |= ACTION_BEHIND_START_LINE;
#ifdef CTR_NATIVE
			if (tracker->level1->ptr_restart_points == NULL)
			{
				// NOTE(aalhendi): Retail does an unguarded low-address read here;
				// native cannot dereference PS1 null-space for levels without a restart table.
				driver->distanceToFinish_checkpoint = CTR_LOW_MEMORY_DIST_TO_FINISH << 3;
			}
			else
#endif
			{
				driver->distanceToFinish_checkpoint = tracker->level1->ptr_restart_points[0].distToFinish << 3;
			}
			posBottom.x = tracker->level1->DriverSpawn[spawnIndex].pos.x;
			posBottom.y = tracker->level1->DriverSpawn[spawnIndex].pos.y + VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET;
			posBottom.z = tracker->level1->DriverSpawn[spawnIndex].pos.z;
		}
		}
	}
	else
	{
		posBottom.x = (s16)CTR_MipsSra(driver->posCurr.x, FRACTIONAL_BITS_8);
		posBottom.y = (s16)CTR_MipsAddLo(CTR_MipsSra(driver->posCurr.y, FRACTIONAL_BITS_8), VEH_BIRTH_DRIVER_BOTTOM_Y_OFFSET);
		posBottom.z = (s16)CTR_MipsSra(driver->posCurr.z, FRACTIONAL_BITS_8);
	}

VehBirth_PositionReady:
	posTop.x = posBottom.x;
	posTop.y = (s16)CTR_MipsSubLo((u16)posBottom.y, VEH_BIRTH_COLL_PROBE_TOP_Y_OFFSET);
	posTop.z = posBottom.z;

	COLL_SearchBSP_CallbackQUADBLK(&posTop, &posBottom, sps, 0);

	if (sps->boolDidTouchQuadblock != 0)
	{
		driver->AxisAngle3_normalVec.x = sps->hit.plane.normal.x;
		driver->AxisAngle3_normalVec.y = sps->hit.plane.normal.y;
		driver->AxisAngle3_normalVec.z = sps->hit.plane.normal.z;
		driver->lastValid = sps->hit.ptrQuadblock;
	}
	else
	{
		driver->AxisAngle3_normalVec.x = 0;
		driver->AxisAngle3_normalVec.y = FP_ONE;
		driver->AxisAngle3_normalVec.z = 0;
	}

	{
		register u32 normalX CTR_PSX_REGISTER("$2") = (u16)driver->AxisAngle3_normalVec.x;
		register u32 normalY CTR_PSX_REGISTER("$3") = (u16)driver->AxisAngle3_normalVec.y;
		register u32 normalZ CTR_PSX_REGISTER("$4") = (u16)driver->AxisAngle3_normalVec.z;

		driver->AxisAngle1_normalVec.x = normalX;
		driver->AxisAngle2_normalVec.x = normalX;
		driver->AxisAngle1_normalVec.y = normalY;
		driver->AxisAngle2_normalVec.y = normalY;
		driver->AxisAngle1_normalVec.z = normalZ;
		driver->AxisAngle2_normalVec.z = normalZ;
	}

	{
		register int normalIndex CTR_PSX_REGISTER("$6") = 0;
		register struct Driver *normalDriver CTR_PSX_REGISTER("$5") = driver;

		do
		{
			normalDriver->AxisAngle4_normalVec.x = driver->AxisAngle2_normalVec.x;
			normalDriver->AxisAngle4_normalVec.y = driver->AxisAngle2_normalVec.y;
			normalDriver->AxisAngle4_normalVec.z = driver->AxisAngle2_normalVec.z;
			normalIndex++;
			normalDriver = (struct Driver *)((u8 *)normalDriver + sizeof(SVec3Slot));
		} while (normalIndex < 1);
	}

	driver->posCurr.x = CTR_MipsSll(sps->Union.QuadBlockColl.hitPos.x, FRACTIONAL_BITS_8);
	driver->posCurr.y = CTR_MipsSll(CTR_MipsAddLo(sps->Union.QuadBlockColl.hitPos.y, spawnPosY), FRACTIONAL_BITS_8);
	driver->posCurr.z = CTR_MipsSll(sps->Union.QuadBlockColl.hitPos.z, FRACTIONAL_BITS_8);
	driver->posPrev.y = driver->posCurr.y;
	driver->posPrev.x = driver->posCurr.x;
	driver->posPrev.z = driver->posCurr.z;
	driver->quadBlockHeight = CTR_MipsSll(sps->Union.QuadBlockColl.hitPos.y, FRACTIONAL_BITS_8);

	if ((spawnFlag & VEH_BIRTH_SPAWN_USE_LEVEL_POSITION) != 0)
	{
		if (doorInst != NULL)
		{
			driver->rotCurr.y = ANG_MODULO_TWO_PI(doorInst->rot.y + ANG_PI);
			GAME_TRACKER->gameMode2 &= ~GAME_MODE2_SPAWN_CLEAR_MASK;
		}
		else
		{
			register int shouldSpawnOutside CTR_PSX_REGISTER("$2") = spawnOutsideBoss;

			if (shouldSpawnOutside)
			{
				register struct GameTracker *bossTracker CTR_PSX_REGISTER("$4");
				register u32 rotY CTR_PSX_REGISTER("$5");
				register u32 updatedRotY CTR_PSX_REGISTER("$2");

				bossTracker = GAME_TRACKER;
				updatedRotY = (u16)bossTracker->level1->ptrSpawnType2_PosRot[1].coords.posRot[1].rot.y;
				updatedRotY += ANG_HALF_PI;
				rotY = ANG_MODULO_TWO_PI(updatedRotY);

				driver->rotCurr.y = rotY;
				if ((bossTracker->gameMode2 & SPAWN_AT_BOSS) != 0)
				{
					if (bossTracker->levelID == CITADEL_CITY)
					{
						updatedRotY = rotY + ANG_HALF_PI;
						goto VehBirth_UpdateBossRotation;
					}

					if ((bossTracker->levelID == GEM_STONE_VALLEY) && (bossTracker->prevLEV == HOT_AIR_SKYWAY))
					{
						// NOTE(aalhendi): Make the redundant retail store observable so
						// GCC can schedule it into the following jump's delay slot.
						CTR_PSX_FORGET_VALUE(rotY);
						driver->rotCurr.y = rotY;
						goto VehBirth_BossRotationReady;
					}

					CTR_PSX_RELOAD(driver->rotCurr.y);
					updatedRotY = (u16)driver->rotCurr.y + ANG_PI;

				VehBirth_UpdateBossRotation:
					driver->rotCurr.y = ANG_MODULO_TWO_PI(updatedRotY);
				}

			VehBirth_BossRotationReady:
				GAME_TRACKER->gameMode2 &= ~GAME_MODE2_SPAWN_CLEAR_MASK;
				goto VehBirth_RotationReady;
			}

			if ((GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) != 0)
			{
				if (GAME_TRACKER->podiumRewardID != NOFUNC)
				{
					driver->rotCurr.y = ANG_MODULO_TWO_PI(GAME_TRACKER->level1->ptrSpawnType2_PosRot[1].coords.posRot[0].rot.y);
					goto VehBirth_RotationReady;
				}

				if ((GAME_TRACKER->prevLEV != MAIN_MENU_LEVEL) && (GAME_TRACKER->prevLEV != -1) && (warppadRot != NULL))
				{
					driver->rotCurr.x = warppadRot[0];
					driver->rotCurr.y = warppadRot[1];
					driver->rotCurr.z = warppadRot[2];
					driver->rotCurr.y = ANG_MODULO_TWO_PI(driver->rotCurr.y + ANG_HALF_PI);
					goto VehBirth_RotationReady;
				}
			}

			{
				u8 spawnIndex = (u8)kartSpawnOrderArray[driver->driverID];

				driver->rotCurr.x = GAME_TRACKER->level1->DriverSpawn[spawnIndex].rot.x;
				driver->rotCurr.y = GAME_TRACKER->level1->DriverSpawn[spawnIndex].rot.y;
				driver->rotCurr.z = GAME_TRACKER->level1->DriverSpawn[spawnIndex].rot.z;
				driver->rotCurr.y = ANG_MODULO_TWO_PI(driver->rotCurr.y + ANG_HALF_PI);
			}
		}
	}

VehBirth_RotationReady:
	driver->speed = 0;
	driver->speedApprox = 0;
	driver->jumpHeightCurr = 0;
	driver->jumpHeightPrev = 0;
	driver->forwardAccelImpulse = 0;
	driver->angle = driver->rotCurr.y;
	driver->rotPrev.x = driver->rotCurr.x;
	driver->rotPrev.y = driver->rotCurr.y;
	driver->rotPrev.z = driver->rotCurr.z;

	if ((doorInst != NULL) && ((spawnFlag & VEH_BIRTH_SPAWN_USE_LEVEL_POSITION) != 0))
	{
		driver->speed = VEH_BIRTH_DOOR_EXIT_SPEED;
	}

	// set animation to zero
	driver->instSelf->animIndex = 0;

	driver->instSelf->animFrame = VehFrameInst_GetStartFrame(0, VehFrameInst_GetNumAnimFrames(driver->instSelf, 0));

	// Set Scale (x, y, z)
	driver->instSelf->scale.x = VEH_BIRTH_DRIVER_INSTANCE_SCALE;
	driver->instSelf->scale.y = VEH_BIRTH_DRIVER_INSTANCE_SCALE;
	driver->instSelf->scale.z = VEH_BIRTH_DRIVER_INSTANCE_SCALE;

	driver->matrixArray = BAKED_GTE_MATRIX_NONE;
	driver->matrixIndex = 0;
	driver->jump_LandingBoost = 0;
	driver->jumpMeter = 0;
	driver->jumpMeterTimer = 0;
	driver->turnAngleCurr = 0;
	driver->turnAngleLerpVel = 0;
	driver->turnAnglePrev = 0;
	driver->rotCurr.w = 0;
	driver->rotPrev.w = 0;
	driver->pendingDamageType = 0;
	driver->jumpSquishStretch = 0;
	driver->underDriver = 0;
	driver->distanceDrivenBackwards = 0;
	driver->clockReceive = 0;
	driver->revEngineState = 0;
	driver->actionsFlagSet &= ~(ACTION_AIRBORNE | ACTION_HIGH_JUMP);

	if ((spawnFlag & VEH_BIRTH_SPAWN_INIT_RACE_STATE) == 0)
	{
		return;
	}
	CTR_PSX_KEEP_VALUE(spawnFlag);

	if (driver->instSelf->thread->modelIndex == DYNAMIC_PLAYER)
	{
		register int funcIndex CTR_PSX_REGISTER("$6");
		register u8 *funcCursor CTR_PSX_REGISTER("$2");

		// NOTE(aalhendi): Retail carries a base at Driver+0x30 and clears
		// the function table through a +0x54 displacement.
		funcIndex = DRIVER_FUNC_COUNT - 1;
		funcCursor = (u8 *)driver + 0x30;
		do
		{
			*(DriverFunc *)(funcCursor + 0x54) = NULL;
			funcIndex--;
			funcCursor -= sizeof(DriverFunc);
		} while (funcIndex >= 0);

		CAM_StartOfRace(&GAME_TRACKER->cameraDC[driver->driverID]);

		driver->instSelf->thread->funcThTick = ((GAME_TRACKER->gameMode1 & (GAME_CUTSCENE | MAIN_MENU)) == 0) ? NULL : VehBirth_NullThread;

		// set OnInit function
		if ((GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			driver->funcPtrs[DRIVER_FUNC_INIT] = VehPhysProc_Driving_Init;
		}
		else
		{
			driver->funcPtrs[DRIVER_FUNC_INIT] = VehStuckProc_RevEngine_Init;
		}
	}

	driver->lapIndex = 0;
	driver->numWumpas = 0;
	driver->lapTime = 0;
	driver->distanceToFinish_curr = 0;

	driver->actionsFlagSet &= ~(ACTION_RACE_FINISHED | ACTION_BOT);

	if ((GAME_TRACKER->gameMode2 & CHEAT_WUMPA) != 0)
	{
		driver->numWumpas = VEH_BIRTH_CHEAT_WUMPA_COUNT;
	}

	driver->heldItemID = HELD_ITEM_NONE;
	driver->numHeldItems = 0;
	driver->PickupLetterHUD.numCollected = 0;

	if ((GAME_TRACKER->gameMode2 & CHEAT_MASK) != 0)
	{
		driver->heldItemID = VEH_BIRTH_CHEAT_ITEM_MASK;
		driver->numHeldItems = VEH_BIRTH_CHEAT_ITEM_COUNT;
	}
	else if ((GAME_TRACKER->gameMode2 & CHEAT_TURBO) != 0)
	{
		driver->heldItemID = VEH_BIRTH_CHEAT_ITEM_TURBO;
		driver->numHeldItems = VEH_BIRTH_CHEAT_ITEM_COUNT;
	}
	else if ((GAME_TRACKER->gameMode2 & CHEAT_BOMBS) != 0)
	{
		driver->heldItemID = VEH_BIRTH_CHEAT_ITEM_BOMB;
		driver->numHeldItems = VEH_BIRTH_CHEAT_ITEM_COUNT;
	}

	driver->BattleHUD.numLives = GAME_TRACKER->battleSetup.lifeLimit;

	if (
	    // If Permanent Invisibility Cheat is Enabled
	    ((GAME_TRACKER->gameMode2 & CHEAT_INVISIBLE) != 0) &&

	    // only make players invisible, not AIs
	    (driver->driverID < GAME_TRACKER->numPlyrCurrGame))
	{
		driver->instSelf->flags &= ~(DRAW_TRANSPARENT | GHOST_DRAW_TRANSPARENT);

		driver->instSelf->flags |= GHOST_DRAW_TRANSPARENT;

		driver->invisibleTimer = VEH_BIRTH_CHEAT_DURATION;
	}

	if ((GAME_TRACKER->gameMode2 & CHEAT_ENGINE) != 0)
	{
		driver->superEngineTimer = VEH_BIRTH_CHEAT_DURATION;
	}
}


void VehBirth_TeleportAll(struct GameTracker *gGT, u32 spawnFlags)
{
	struct Driver *d;
	s16 i;

	// NOTE(aalhendi): Retail ignores this parameter and reloads gGT from globals.
	(void)gGT;

	for (i = 0; i < (int)len(GAME_TRACKER->drivers); i++)
	{
		d = GAME_TRACKER->drivers[i];

		if (d == NULL)
		{
			continue;
		}

		if (d->instSelf->thread->modelIndex == DYNAMIC_ROBOT_CAR)
		{
			BOTS_GotoStartingLine(d);
		}

		else
		{
			VehBirth_TeleportSelf(d, spawnFlags | VEH_BIRTH_SPAWN_USE_LEVEL_POSITION, 0);
		}
	}
}

enum
{
	VEH_EXTRA_DRIVER_MODEL_COUNT = 3,
};

typedef u32 VehBirthModelNameWord CTR_MAY_ALIAS;
typedef u16 VehBirthHalfword CTR_MAY_ALIAS;
typedef u32 VehBirthWord CTR_MAY_ALIAS;

#define VEH_BIRTH_MODEL_NAME_EQUALS(model, search)                                                          \
	((((const VehBirthModelNameWord *)(model)->name)[0] == ((const VehBirthModelNameWord *)(search))[0]) && \
	 (((const VehBirthModelNameWord *)(model)->name)[1] == ((const VehBirthModelNameWord *)(search))[1]) && \
	 (((const VehBirthModelNameWord *)(model)->name)[2] == ((const VehBirthModelNameWord *)(search))[2]) && \
	 (((const VehBirthModelNameWord *)(model)->name)[3] == ((const VehBirthModelNameWord *)(search))[3]))

struct Model *VehBirth_GetModelByName(char *searchName)
{
	int i;
	register struct Model *m CTR_PSX_REGISTER("$6");
	register struct Model **loadedModels CTR_PSX_REGISTER("$2");
	struct Model *extraModel;
	struct Model **models;

	m = NULL;
	i = (s32)(size_t)m;
	// array to character models loaded,
	// maximum of 4, used in VS mode
	for (; i < VEH_EXTRA_DRIVER_MODEL_COUNT; i++)
	{
		extraModel = GAME_DRIVER_MODEL_EXTRAS[i].model;

		if ((extraModel != NULL) && VEH_BIRTH_MODEL_NAME_EQUALS(extraModel, searchName))
		{
			// character found, return pointer
			return extraModel;
		}
	}

	loadedModels = PLYROBJECTLIST;

	if (loadedModels != NULL)
	{
		models = loadedModels;
		m = models[0];
		if (m != NULL)
		{
			do
			{
				if (VEH_BIRTH_MODEL_NAME_EQUALS(m, searchName))
				{
					goto FoundModel;
				}

				models++;
				m = models[0];
			} while (m != NULL);
		}
	}

FoundModel:
	return m;
}

#undef VEH_BIRTH_MODEL_NAME_EQUALS

void VehBirth_SetConsts(struct Driver *driver)
{
	register struct MetaPhys *metaPhysBase CTR_PSX_REGISTER("$8");
	register struct MetaPhys *metaPhys CTR_PSX_REGISTER("$5");
	register u32 metaPhysPage CTR_PSX_REGISTER("$2");
	register u32 metaPhysByteOffset CTR_PSX_REGISTER("$6");
	register u32 i CTR_PSX_REGISTER("$7");
	struct MetaDataCHAR *characterMetadata;
	register s16 *characterIDs;

	i = 0;
	characterMetadata = GAME_CHARACTER_METADATA;
	characterIDs = GAME_CHARACTER_IDS;
	VEH_LOAD_META_PHYS_BASE(metaPhysBase, metaPhysPage);
	metaPhys = metaPhysBase;
	metaPhysByteOffset = i;
	for (; i < VEH_BIRTH_META_PHYS_COUNT; metaPhys++, i++, metaPhysByteOffset += sizeof(*metaPhys))
	{
		u32 engineValueOffset;
		int driverFieldOffset;
		u8 *metaPhysValue;
		u8 *driverField;

		switch ((u32)metaPhys->size)
		{
		case 1:
			driverFieldOffset = metaPhys->offset;
			engineValueOffset = characterMetadata[characterIDs[driver->driverID]].engineID * sizeof(s32);
			engineValueOffset += metaPhysByteOffset;
			metaPhysValue = (u8 *)((size_t)engineValueOffset + (size_t)metaPhysBase);
			driverField = (u8 *)driver + driverFieldOffset;
			driverField[0] = metaPhysValue[offsetof(struct MetaPhys, value)];
			break;

		case 2:
			driverFieldOffset = metaPhys->offset;
			engineValueOffset = characterMetadata[characterIDs[driver->driverID]].engineID * sizeof(s32);
			engineValueOffset += metaPhysByteOffset;
			metaPhysValue = (u8 *)((size_t)engineValueOffset + (size_t)metaPhysBase);
			driverField = (u8 *)driver + driverFieldOffset;
			*(VehBirthHalfword *)driverField = *(VehBirthHalfword *)(metaPhysValue + offsetof(struct MetaPhys, value));
			break;

		case 4:
			driverFieldOffset = metaPhys->offset;
			engineValueOffset = characterMetadata[characterIDs[driver->driverID]].engineID * sizeof(s32);
			engineValueOffset += metaPhysByteOffset;
			metaPhysValue = (u8 *)((size_t)engineValueOffset + (size_t)metaPhysBase);
			driverField = (u8 *)driver + driverFieldOffset;
			*(VehBirthWord *)driverField = *(VehBirthWord *)(metaPhysValue + offsetof(struct MetaPhys, value));
			break;
		}
	}
}

void VehBirth_EngineAudio_AllPlayers(void)
{
	struct GameTracker *gGT = GAME_TRACKER;
	struct Thread *th;
	struct Driver *d;
	register u32 driverID CTR_PSX_REGISTER("$3");
	register int engine CTR_PSX_REGISTER("$4");

	for (th = gGT->threadBuckets[PLAYER].thread; th != 0; th = th->siblingThread)
	{
		d = th->object;
		driverID = d->driverID;
		engine = GAME_CHARACTER_METADATA[GAME_CHARACTER_IDS[driverID]].engineID;
		CTR_PSX_MEMORY_BARRIER();
		engine = (engine * 4) + driverID;

		EngineAudio_InitOnce((u16)engine, HOWL_SFX_CENTER_NO_DISTORTION);
	}
}

void VehBirth_NullThread(struct Thread *t)
{
	(void)t;
}

void VehBirth_TireSprites(struct Thread *t)
{
	struct Driver *d = t->object;
	struct IconGroup *tireAnim = GAME_TRACKER->iconGroup[0];
	struct GameTracker *battleGameTracker;
	int battleTeamID;
	int battleLifeLimit;
	int driverID = d->driverID;

	struct Icon **tire = ICONGROUP_GETICONS(tireAnim);
	d->wheelSprites = tire;

	d->wheelSize = VEH_BIRTH_WHEEL_SIZE;

	if (
	    // if character ID is oxide
	    (GAME_CHARACTER_IDS[driverID] == NITROS_OXIDE) && (GAME_TRACKER->levelID != MAIN_MENU_LEVEL))
	{
		d->wheelSize = 0;
	}

	d->tireColor = DRIVER_TIRE_COLOR_DEFAULT;
	d->tireColorCycleTimer = DRIVER_TIRE_COLOR_TIMER_INITIAL;
	d->heldItemID = HELD_ITEM_NONE;

	d->engineSoundMode = ENGINE_SOUND_DYNAMIC;

	d->AxisAngle1_normalVec.y = FP_ONE;
	d->AxisAngle2_normalVec.y = FP_ONE;
	d->reserved_0x412 = VEH_BIRTH_RESERVED_0x412_INITIAL;
	d->numFramesSpentSteering = VEH_BIRTH_STEERING_FRAMES_RESET;

	d->terrainMeta1 = VehAfterColl_GetTerrain(TERRAIN_NONE);

	battleGameTracker = GAME_TRACKER;
	battleTeamID = d->driverID;
	battleLifeLimit = battleGameTracker->battleLifeLimit;
	d->BattleHUD.teamID = battleTeamID;
	d->quip1 = VEH_BIRTH_QUIP_NONE;
	d->quip3 = VEH_BIRTH_QUIP_NONE;
	d->BattleHUD.numLives = battleLifeLimit;
}

void VehBirth_NonGhost(struct Thread *t, int index)
{
	register int playerIndex CTR_PSX_REGISTER("$19") = index;
	struct Driver *d;
	struct MetaDataCHAR *characterMetadata;
	int collisionValue;
	int id;
	size_t characterMetadataAddress;
	struct Model *m;
	struct Instance *inst;
	struct Instance *wakeInst;

	// model index = DYNAMIC_PLAYER,
	// AI will override this right after
	// the end of the function
	collisionValue = DYNAMIC_PLAYER;
	CTR_PSX_KEEP_VALUE(playerIndex);
	CTR_PSX_KEEP_VALUE(collisionValue);
	t->modelIndex = (s16)collisionValue;

	collisionValue = THREAD_DRIVER_HIT_RADIUS;
	t->driverHitRadius = (s16)collisionValue;
	collisionValue = THREAD_DRIVER_HIT_RADIUS_SQUARED;
	t->driverHitRadiusSquared = collisionValue;
	collisionValue = THREAD_DRIVER_HIT_RADIUS;
	t->driverCollisionReserved_0x3e = (s16)collisionValue;
	t->driverCollisionReserved_0x3c = 0;
	t->driverCollisionReserved_0x40 = 0;

	d = t->object;
	characterMetadata = GAME_CHARACTER_METADATA;

	if ((GAME_TRACKER->gameMode1 & MAIN_MENU) != 0)
	{
		id = GAME_CHARACTER_IDS[0];
	}
	else
	{
		register s16 *characterIDs CTR_PSX_REGISTER("$2");
		register s16 *characterID CTR_PSX_REGISTER("$3");

		characterIDs = GAME_CHARACTER_IDS;
		characterID = &characterIDs[playerIndex];
		id = *characterID;
	}

	characterMetadataAddress = (size_t)characterMetadata + ((size_t)id * sizeof(*characterMetadata));
	m = VehBirth_GetModelByName(((struct MetaDataCHAR *)characterMetadataAddress)->name_Debug);

	inst = INSTANCE_Birth3D(m, m->name, t);

	t->inst = inst;

	// Wake
	m = GAME_TRACKER->modelPtr[STATIC_WAKE];
	if (m != 0)
	{
		wakeInst = INSTANCE_Birth3D(m, m->name, 0);
		d->wakeInst = wakeInst;

		if (wakeInst != 0)
		{
			wakeInst->flags |= HIDE_MODEL | ANIM_LOOP;
		}
	}

	inst = t->inst;
	if (playerIndex < GAME_TRACKER->numPlyrCurrGame)
	{
		inst->flags |= OWNER_PUSHBUFFER_GATE;
	}

	d->driverID = playerIndex;
	d->instSelf = inst;

	VehBirth_TireSprites(t);
#ifdef CTR_NATIVE
	// NOTE(aalhendi): Retail leaves terrainMeta2 unset until COLL_FIXED;
	// native cannot dereference the PS1 low-memory null-space before then.
	// Supply the words retail reads there instead: the BIOS leaves its exception
	// jump in low memory, so speedMultiplier is 0x03400008 until first ground
	// contact, which changes the launch.
	local_persist struct Terrain lowMemoryTerrain = {.flags = 0x275a0c80, .speedMultiplier = 0x03400008};
	d->terrainMeta2 = &lowMemoryTerrain;
#endif
	VehBirth_SetConsts(d);

	// if you are in cutscene or in main menu
	if ((GAME_TRACKER->gameMode1 & GAME_MODE_MENU_OR_CUTSCENE_MASK) != 0)
	{
		// dont update, make invisible
		t->funcThTick = VehBirth_NullThread;
		inst->flags |= HIDE_MODEL;
	}
}

struct Driver *VehBirth_Player(int index)
{
	register struct Thread *t CTR_PSX_REGISTER("$16");
	register struct Driver *d CTR_PSX_REGISTER("$17");
	int teamID;

	t = PROC_BirthWithObject(VEH_BIRTH_PLAYER_THREAD_FLAGS, 0, s_player, 0);
	d = t->object;
	memset(d, 0, DRIVER_NTSC_RETAIL_SIZE);

	VehBirth_NonGhost(t, index);

	teamID = (s8)GAME_TRACKER->battleSetup.teamOfEachPlayer[index];
	d->funcPtrs[DRIVER_FUNC_INIT] = VehPhysProc_Driving_Init;
	d->BattleHUD.teamID = teamID;

	return d;
}
