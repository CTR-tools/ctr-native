#include <common.h>
#include <game/Podium.h>
#include <game/adventure-rules/AdventureSession.h>

enum CutsceneCameraConstants
{
	CS_CAMERA_FADE_FULL = FP_ONE,
	CS_CAMERA_FADE_STEP = 0x400,
	CS_BOSS_MODEL_SCALE = FP_ONE,
	CS_BOSS_CAMERA_ROT_X_OFFSET = ANG_PI,
	CS_BOSS_END_OVERLAY_TRANSITION_FRAMES = 3,
	CS_BOSS_SKIP_TEXT_X = 0x100,
	CS_BOSS_SKIP_TEXT_Y = 0x94,
	CS_PODIUM_PATH_FRAME_FRACTION_BITS = 5,
	CS_PODIUM_PATH_FRAME_UNIT = 1 << CS_PODIUM_PATH_FRAME_FRACTION_BITS,
	CS_PODIUM_PRIZE_DROP_LEAD_TIME = 0x12c0,
	CS_PODIUM_CONTINUE_TEXT_X = 0x100,
	CS_PODIUM_CONTINUE_TEXT_Y = 0xbe,
};

enum
{
	CS_BOSS_SCENE_ARRIVAL,
	CS_BOSS_SCENE_BEATEN,
	CS_BOSS_SCENE_FINALE,
	CS_BOSS_SCENE_COUNT,
	CS_NO_BOSS_SCENE = -1,
};

// Each original boss's scenes. Oxide has none for a defeat, and only Oxide has one for a
// rematch.
static const s8 s_bossScenes[LOAD_ADV_HUB_COUNT][CS_BOSS_SCENE_COUNT] = {
	[ADV_BOSS_NITROS_OXIDE] = {OXIDE_TROPHIES, CS_NO_BOSS_SCENE, OXIDE_RELICS_GEMSTONE},
	[ADV_BOSS_RIPPER_ROO] = {ROO_START, ROO_BEAT, ROO_START},
	[ADV_BOSS_PAPU_PAPU] = {PAPU_START, PAPU_BEAT, PAPU_START},
	[ADV_BOSS_KOMODO_JOE] = {KJOE_START, KJOE_BEAT, KJOE_START},
	[ADV_BOSS_PINSTRIPE] = {PINSTRIPE_START, PINSTRIPE_BEAT, PINSTRIPE_START},
};

static b32 CS_Camera_JustBeatBoss(void)
{
	return GAME_TRACKER->podiumRewardID != NOFUNC && AdventureSession_PodiumBeatBoss();
}

// The win over Citadel City's boss is celebrated in Gem Stone Valley, unless a custom adventure
// keeps its boss closed.
static int CS_Camera_BeatenHub(void)
{
	return GAME_TRACKER->levelID == GEM_STONE_VALLEY ? ADV_HUB_CITADEL_CITY : AdventureRules_HubOfLevel(GAME_TRACKER->levelID);
}

// The scene the boss of a hub's garage has for a moment. Only the original bosses have any.
static int CS_Camera_GarageScene(int hub, int moment)
{
	const int boss = AdventureRules_OriginalBoss(&AdventureSession_Rules()->bosses[hub]);
	return boss == ADV_BOSS_NONE ? CS_NO_BOSS_SCENE : s_bossScenes[boss][moment];
}

// A first win against a boss plays its defeat scene, whatever the boss gave. A key won
// anywhere else plays none.
static b32 CS_Camera_ShowsBossDefeat(void)
{
	return CS_Camera_JustBeatBoss() && CS_Camera_GarageScene(CS_Camera_BeatenHub(), CS_BOSS_SCENE_BEATEN) != CS_NO_BOSS_SCENE;
}

// The place in the scene catalogue of what plays now: the hub and moment fix where it stands.
static int CS_Camera_BossScene(void)
{
	if (CS_BOSS_INDEX >= 0)
	{
		return CS_BOSS_INDEX;
	}
	return CS_Camera_ShowsBossDefeat() ? s_bossScenes[CS_Camera_BeatenHub()][CS_BOSS_SCENE_BEATEN]
	                                   : s_bossScenes[AdventureRules_HubOfLevel(GAME_TRACKER->levelID)][CS_BOSS_SCENE_ARRIVAL];
}

// The boss a scene shows is the one of the garage it belongs to: the same moment of their own
// scenes, if they have it.
static int CS_Camera_ActedScene(int index)
{
	int hub = ADV_HUB_GEM_STONE_VALLEY;
	int moment = CS_BOSS_SCENE_FINALE;
	for (int i = 0; i < LOAD_ADV_HUB_COUNT; i++)
	{
		for (int j = CS_BOSS_SCENE_ARRIVAL; j <= CS_BOSS_SCENE_BEATEN; j++)
		{
			if (s_bossScenes[i][j] == index)
			{
				hub = i;
				moment = j;
			}
		}
	}
	return CS_Camera_GarageScene(hub, moment);
}

// They act it out in the place of the original one.
static struct BossCutsceneData CS_Camera_CastBossScene(int index)
{
	// A defeat shown in Citadel City stands where its boss's arrival does, as in the other hubs.
	const b32 inCitadel = index == PINSTRIPE_BEAT && GAME_TRACKER->levelID == CITADEL_CITY;
	struct BossCutsceneData scene = D233.bossCS[inCitadel ? PINSTRIPE_START : index];
	const int own = CS_Camera_ActedScene(index);
	if (own != CS_NO_BOSS_SCENE)
	{
		memcpy(scene.fileIDs, D233.bossCS[own].fileIDs, sizeof(scene.fileIDs));
		scene.opcode = D233.bossCS[own].opcode;
	}
	return scene;
}

// After Citadel City's boss is beaten, Gem Stone Valley's own speaks. In a custom adventure they
// wait until they can be raced.
static b32 CS_Camera_ValleyBossSpeaks(void)
{
	return GAME_TRACKER->levelID == GEM_STONE_VALLEY && (!AdventureSession_IsCustom() || AdventureSession_PodiumOpensBoss(GEM_STONE_VALLEY));
}

b32 CS_Camera_NextBossScene(void)
{
	if (CS_Camera_BossScene() != PINSTRIPE_BEAT || !CS_Camera_ValleyBossSpeaks())
	{
		return false;
	}
	CS_BOSS_INDEX = AdventureSession_FinaleOffered() ? OXIDE_RELICS_GEMSTONE : OXIDE_TROPHIES;
	CS_PHASE = CS_WAIT_INPUT;
	return true;
}

b32 CS_Camera_BoolGotoBoss(void)
{
	struct Instance *inst;
	const SVec3 *podiumPos;
	struct GameTracker *gGT = GAME_TRACKER;

	if (AdventureSession_PodiumBringsFinale())
	{
		return 1;
	}

	if (CS_Camera_JustBeatBoss())
	{
		// Gem Stone Valley's own boss speaks next even if the beaten one has nothing to say.
		return CS_Camera_ShowsBossDefeat() || CS_Camera_ValleyBossSpeaks();
	}

	inst = gGT->drivers[0]->instSelf;
	podiumPos = &gGT->level1->ptrSpawnType2_PosRot[1].coords.posRot->pos;

	// TRUE if TeleportSelf did NOT spawn on podium (goto boss door)
	if (inst->matrix.t[0] == podiumPos->x && inst->matrix.t[2] == podiumPos->z)
		return 0;
	return 1;
}

void CS_Camera_EndBoss(void)
{
	CS_FINISHED = 1;
	CS_DestroyPodium_StartDriving();
	CS_BOSS_INDEX = -1;
	GAME_TRACKER->overlayTransition = CS_BOSS_END_OVERLAY_TRANSITION_FRAMES;
	GAME_TRACKER->gameMode2 &= ~VEH_FREEZE_PODIUM;
}

static void CS_Camera_SkipBoss(struct Thread *camera)
{
	CDSYS_XAPauseForce();
	for (struct Thread *cur = GAME_TRACKER->threadBuckets[OTHER].thread; cur != NULL; cur = cur->siblingThread)
	{
		cur->flags |= THREAD_FLAG_DEAD;
	}

	// Skipping a scene must not skip the one that follows it.
	if (CS_Camera_NextBossScene())
	{
		return;
	}

	CS_Camera_EndBoss();
	GAME_TRACKER->podiumRewardID = NOFUNC;
	GAME_TRACKER->pushBuffer_UI.fadeFromBlack_desiredResult = CS_CAMERA_FADE_FULL;
	GAME_TRACKER->pushBuffer_UI.fade_step = CS_CAMERA_FADE_STEP;
	camera->flags |= THREAD_FLAG_DEAD;
}

void CS_Camera_ThTick_Boss(struct Thread *t)
{
	const struct BossCutsceneData scene = CS_Camera_CastBossScene(CS_Camera_BossScene());
	const struct BossCutsceneData *bcd = &scene;
	s32 i;
	struct CsThreadInitData initData;
	// NOTE(aalhendi): Retail reserves 32 unused bytes after the thread setup.
	u8 unusedWorkspace[32];
	(void)unusedWorkspace;
	// A boss without a scene leaves the player at the garage, as when one has just ended.
	if (g_config.bossCutscenes == BOSS_CUTSCENES_SKIP || CS_Camera_ActedScene(CS_Camera_BossScene()) == CS_NO_BOSS_SCENE)
	{
		CS_Camera_SkipBoss(t);
		return;
	}

	if (g_config.bossCutscenes == BOSS_CUTSCENES_SKIPPABLE && CS_FINISHED == 0 &&
	    (CS_PHASE == CS_FADE_IN || CS_PHASE == CS_WAIT_END))
	{
		if ((GAMEPADS->gamepad[0].buttonsTapped & BTN_START) != 0)
		{
			// Pause input is checked later in this frame, after driving resumes.
			GAMEPADS->gamepad[0].buttonsTapped &= ~BTN_START;
			sdata->AnyPlayerTap &= ~BTN_START;
			CS_Camera_SkipBoss(t);
			return;
		}

		// Boss subtitles start at y=170 (their box at y=166).
		DecalFont_DrawLine((char *)LANG_GetString(LNG_EXPANDED_PRESS_START_TO_SKIP), CS_BOSS_SKIP_TEXT_X, CS_BOSS_SKIP_TEXT_Y, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
	}

	switch (CS_PHASE)
	{
	case CS_CAMERA_PAN:
	case CS_WAIT_INPUT:
	{
		struct GameTracker *gt = GAME_TRACKER;
		gt->pushBuffer_UI.fadeFromBlack_desiredResult = 0;
		gt->pushBuffer_UI.fade_step = -CS_CAMERA_FADE_STEP;
		CS_PHASE = CS_FADE_OUT;
		break;
	}
	case CS_FADE_OUT:
	{
		struct Thread *cur;
		struct GameTracker *gt = GAME_TRACKER;
		if (gt->pushBuffer_UI.fadeFromBlack_currentValue != 0)
			break;
		CS_Podium_ClearTires();
		for (cur = gt->threadBuckets[OTHER].thread; cur != NULL; cur = cur->siblingThread)
			cur->flags |= THREAD_FLAG_DEAD;
		// Wait for the recycler before loading the next model pack.
		if (GAME_TRACKER->threadBuckets[OTHER].thread != NULL)
			break;
		CS_LoadBoss(bcd);
		CS_PHASE = CS_LOADING;
		break;
	}
	case CS_LOADING:
	{
		struct Thread *spawned;
		struct GameTracker *gt;
		struct PushBuffer *pb;
		if (CS_BOSS_HEAD_MODEL == NULL)
			break;
		// The loader publishes the head last; the body file also has a size word.
		i = 0;
		{
			struct GameTracker *modelTracker;
			modelTracker = GAME_TRACKER;
			for (; i < 2; i++)
			{
				if (CS_BOSS_MODELS[i] != NULL)
				{
					if (i != 0)
						CS_BOSS_MODELS[i] = (struct Model *)((u8 *)CS_BOSS_MODELS[i] + 4);
					modelTracker->modelPtr[CS_BOSS_MODELS[i]->id] = CS_BOSS_MODELS[i];
				}
			}
		}
		MEMPACK_SwapPacks(GAME_TRACKER->activeMempackIndex);
		spawned = NULL;
		initData.podiumPos.x = bcd->bossPos.x;
		initData.podiumPos.y = bcd->bossPos.y;
		initData.podiumPos.z = bcd->bossPos.z;
		initData.rot.x = bcd->bossRot.x;
		initData.rot.y = bcd->bossRot.y;
		initData.rot.z = bcd->bossRot.z;
		initData.characterPos.x = 0;
		initData.characterPos.y = 0;
		initData.characterPos.z = 0;
		for (i = 1; i >= 0; i--)
		{
			struct Instance *inst;
			struct CutsceneObj *cs;
			// Spawn the body first, then attach the scripted head to it.
			if (i > 0)
				spawned = NULL;
			if (CS_BOSS_MODELS[i] == NULL)
				continue;
			spawned = CS_Thread_Init(CS_BOSS_MODELS[i]->id, CS_BOSS_MODELS[i]->name, &initData, 0, spawned);
			if (spawned == NULL)
				continue;
			inst = spawned->inst;
			cs = spawned->object;
			if (i != 0)
			{
				inst->scale.x = CS_BOSS_MODEL_SCALE;
				inst->scale.y = CS_BOSS_MODEL_SCALE;
				inst->scale.z = CS_BOSS_MODEL_SCALE;
				cs->desiredScale = CS_BOSS_MODEL_SCALE;
			}
			else
			{
				CS_ScriptCmd_OpcodeAt(cs, bcd->opcode);
				cs->opcodeDuration = 0;
			}
		}
		gt = GAME_TRACKER;
		gt->pushBuffer[0].pos.x = bcd->camPos.x;
		pb = &gt->pushBuffer[0];
		pb->pos.y = bcd->camPos.y;
		pb->pos.z = bcd->camPos.z;
		pb->rot.x = bcd->camRot.x + CS_BOSS_CAMERA_ROT_X_OFFSET;
		pb->rot.y = bcd->camRot.y;
		pb->rot.z = bcd->camRot.z;
		gt->pushBuffer_UI.fadeFromBlack_desiredResult = CS_CAMERA_FADE_FULL;
		gt->pushBuffer_UI.fade_step = CS_CAMERA_FADE_STEP;
		CS_PHASE = CS_FADE_IN;
		break;
	}
	case CS_FADE_IN:
		if (GAME_TRACKER->pushBuffer_UI.fadeFromBlack_currentValue != CS_CAMERA_FADE_FULL)
			break;
		CS_PHASE = CS_WAIT_END;
		break;
	case CS_WAIT_END:
		if (CS_FINISHED != 1)
			break;
		GAME_TRACKER->podiumRewardID = NOFUNC;
		t->flags |= THREAD_FLAG_DEAD;
	}
}

void CS_Podium_PlayAwardVoice(int model)
{
	// Each mask line names a specific prize.
	if (AdventureSession_Award()->count > 1)
	{
		return;
	}
	s32 hintID;
	switch (model)
	{
	case STATIC_TROPHY:
		hintID = ADV_MASK_HINT_ID_TROPHY_AWARDED;
		break;
	case STATIC_KEY:
		hintID = ADV_MASK_HINT_ID_KEY_AWARDED;
		break;
	case STATIC_RELIC:
		hintID = ADV_MASK_HINT_ID_RELIC_AWARDED;
		break;
	case STATIC_TOKEN:
		hintID = ADV_MASK_HINT_ID_CTR_TOKEN_AWARDED;
		break;
	default:
		hintID = ADV_MASK_HINT_ID_GEM_AWARDED;
		break;
	}

	if (!(s16)VehPickupItem_MaskBoolGoodGuy(GAME_TRACKER->drivers[0]))
	{
		hintID += ADV_MASK_HINT_UKA_UKA_XA_OFFSET;
	}

	CDSYS_XAPauseForce();
	CDSYS_XAPlay(1, hintID);
}

void CS_Camera_ThTick_Podium(struct Thread *th)
{
	struct GameTracker *gGT;
	struct CsPodiumCameraThreadObj *podium = th->object;

	if (podium->pathFrame32 == 0)
	{
		GAME_TRACKER->drivers[0]->funcPtrs[DRIVER_FUNC_INIT] = VehStuckProc_RIP_Init;
	}

	if (g_config.skipPodiumCeremonies)
	{
		CS_PHASE = CS_WAIT_INPUT;
		CS_PRIZE_DROP_READY = 1;
	}

	if (GAME_TRACKER->cameraDC[0].cameraMode != CAMERA_MODE_FREECAM)
	{
		if (CS_PHASE < CS_WAIT_INPUT)
		{
			CS_PHASE = CS_WAIT_INPUT;
		}

		CS_PRIZE_DROP_READY = 1;
	}

	if (((CS_PHASE != CS_CAMERA_PAN || CS_CAN_SKIP != 0) && ((GAME_TRACKER->gameMode2 & CUP_NEW_WIN) != 0)) && sdata->ptrActiveMenu == NULL)
	{
		s16 stringIndex = LNG_SAVE_YOUR_CUP_PROGRESS;

		if ((GAME_TRACKER->gameMode2 & CUP_NEW_BATTLE) != 0)
		{
			stringIndex = LNG_SAVE_YOUR_CUP_PROGRESS_NEW_BATTLE_ARENA_OPENED;
		}

		TakeCupProgress_Activate(stringIndex);
		{
			// The save menu can replace the active tracker.
			struct GameTracker *cupTracker;
			cupTracker = GAME_TRACKER;
			cupTracker->gameMode2 &= ~CUP_NEW_WIN;
			cupTracker->gameMode2 &= ~CUP_NEW_BATTLE;
		}
	}

	if (CS_PHASE != CS_CAMERA_PAN && sdata->ptrActiveMenu == NULL)
	{
		if ((GAME_TRACKER->gameMode2 & CUP_NEW_WIN) != 0)
		{
			goto check_skip_button;
		}

		if (!g_config.skipPodiumCeremonies)
		{
			DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_PRESS_TO_CONTINUE], CS_PODIUM_CONTINUE_TEXT_X, CS_PODIUM_CONTINUE_TEXT_Y, FONT_BIG,
			                   JUSTIFY_CENTER | ORANGE);
		}
	}
	else if (!g_config.skipPodiumCeremonies)
	{
		s32 numPoints = CAM_Path_GetNumPoints();
		// NOTE(aalhendi): Retail truncates the path clock before signed comparisons.
		s16 maxFrame = numPoints * CS_PODIUM_PATH_FRAME_UNIT;

		if (maxFrame != 0)
		{
			u16 frameTime = podium->pathFrame32 + GAME_TRACKER->elapsedTimeMS;
			s32 frameTimeSigned = (s16)frameTime;
			SVec3 pos;
			SVec3 rot;
			s16 camPath[4];
			s32 frame;

			if (maxFrame - CS_PODIUM_PRIZE_DROP_LEAD_TIME < frameTimeSigned)
			{
				CS_PRIZE_DROP_READY = 1;
			}

			if (maxFrame <= frameTimeSigned)
			{
				frameTime = numPoints * CS_PODIUM_PATH_FRAME_UNIT - 1;

				if (CS_PHASE < CS_WAIT_INPUT)
				{
					CS_PHASE = CS_WAIT_INPUT;
				}
			}

			frame = (s16)frameTime >> CS_PODIUM_PATH_FRAME_FRACTION_BITS;
			CS_PODIUM_CAMERA_FRAME = frame;
			podium->pathFrame32 = frameTime;

			CAM_Path_Move(frame, CTR_VECTOR_DATA(&(pos)), CTR_VECTOR_DATA(&(rot)), camPath);

			{
				struct GameTracker *cameraTracker;
				struct PushBuffer *pb;
				cameraTracker = GAME_TRACKER;
				cameraTracker->pushBuffer[0].pos.x = pos.x;
				pb = &cameraTracker->pushBuffer[0];
				pb->pos.y = pos.y;
				pb->pos.z = pos.z;
				pb->rot.x = rot.x;
				pb->rot.y = rot.y;
				pb->rot.z = rot.z;
			}
		}
	}

	if (((GAME_TRACKER->gameMode2 & CUP_NEW_WIN) == 0) && sdata->ptrActiveMenu == NULL)
	{
		u32 modeFlags = GAME_TRACKER->gameMode2;
		u32 tapped = GAMEPADS->gamepad[0].buttonsTapped;
		s32 rewardId;

		if (!g_config.skipPodiumCeremonies && ((tapped & BTN_START) == 0) && ((CS_PHASE == CS_CAMERA_PAN || (tapped & (BTN_START | BTN_CROSS_one)) == 0)) &&
		    ((modeFlags & VEH_FREEZE_PODIUM) != 0))
		{
			return;
		}

		gGT = GAME_TRACKER;
		if ((gGT->gameMode1 & ADVENTURE_MODE) != 0)
		{
			CS_PRIZE_DROP_READY = 1;
			rewardId = gGT->podiumRewardID;
			gGT->numWinners = 0;
			gGT->renderFlags &= ~RENDER_FLAG_CONFETTI;

			if (rewardId == STATIC_BIG1)
			{
				gGT->podiumRewardID = NOFUNC;
				gGT->gameMode1 &= ~ADVENTURE_ARENA;
				gGT->gameMode2 &= ~VEH_FREEZE_PODIUM;

				if (AdventureSession_FinaleWon())
					MainRaceTrack_RequestLoad(OXIDE_TRUE_ENDING);
				else
					MainRaceTrack_RequestLoad(OXIDE_ENDING);

				th->flags |= THREAD_FLAG_DEAD;
				return;
			}
			else
			{
				if (!CS_Camera_BoolGotoBoss())
				{
					CS_FINISHED = 1;
					th->flags |= THREAD_FLAG_DEAD;

					CS_DestroyPodium_StartDriving();

					CS_Podium_PlayAwardVoice(GAME_TRACKER->podiumRewardID);

					GAME_TRACKER->podiumRewardID = NOFUNC;
					return;
				}

				{
					struct GameTracker *bossTracker;
					th->funcThTick = CS_Camera_ThTick_Boss;
					bossTracker = GAME_TRACKER;

					CS_BOSS_INDEX = -1;
					if (!AdventureSession_PodiumBringsFinale())
					{
						return;
					}
					CS_BOSS_INDEX = bossTracker->levelID - GEM_STONE_VALLEY + OXIDE_RELICS_GEMSTONE;
					return;
				}
			}
		}
		else
		{
			CS_MAIN_MENU_STATE = MAIN_MENU_TITLE;
			gGT->gameMode1 = (gGT->gameMode1 | MAIN_MENU) & ~ADVENTURE_ARENA;
			gGT->podiumRewardID = NOFUNC;
			gGT->gameMode2 &= ~VEH_FREEZE_PODIUM;
			RaceFlag_SetDrawOrder(0);
			MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
			th->flags |= THREAD_FLAG_DEAD;
			return;
		}
	}

check_skip_button:
	if ((GAMEPADS->gamepad[0].buttonsTapped & BTN_START) != 0)
	{
		CS_CAN_SKIP = 1;
	}
}
