#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/custom-tracks/native_track_library.h>

// NOTE(aalhendi): WarpPad level IDs come from "warppad#NN" instance names
// and use retail adventure numbering, not the native LevelID enum.
enum AdventureWarpPadID
{
	AH_WP_ID_SLIDE_COLISEUM = 16,
	AH_WP_ID_FIRST_BATTLE_TRACK = 18,
	AH_WP_ID_SKULL_ROCK = 21,
	AH_WP_ID_ROCKY_ROAD = 23,
	AH_WP_ID_FIRST_GEM_CUP = ADVENTURE_CUP_SYNTHETIC_LEVEL_ID_BASE,
};

enum
{
	AH_WP_BATTLE_TRACK_ID_SPAN = 7,
	AH_WP_REWARD_INSTANCE_COUNT = WPIS_PRIZE_COUNT,
	AH_WP_WISP_COUNT = 2,
	AH_WP_WARP_LOAD_FRAMES = 61,
	AH_WP_TROPHY_PORTAL_HOLD_FRAMES = 0x400,
	AH_WP_LONG_RANGE_NEAR_DIST_SQ = 0x144000,
	AH_WP_SHORT_RANGE_NEAR_DIST_SQ = 0x90000,
	AH_WP_WARP_TRIGGER_DIST_SQ = 0x8fff,
	AH_WP_REWARD_FADE_DIST_SQ = 0x900000,
	AH_WP_REWARD_FULL_SCALE = 0x100,
	AH_WP_REWARD_SPACING_ANGLE = 0x555,
	AH_WP_SPAWN_FORWARD_OFFSET = 0x400,
	AH_WP_FLOATING_OBJECT_HEIGHT = 0x100,
	AH_WP_PRIZE_RING_RADIUS = 0xc0,
	AH_WP_PRIZE_TILT_Z = 0x155,
	AH_WP_SECRET_PRIZE_SCALE = 0x1400,
	AH_WP_RELIC_PRIZE_SCALE = 0x1800,
	AH_WP_STANDARD_ITEM_SCALE = 0x2000,
	AH_WP_TROPHY_PRIZE_SCALE = 0x2800,
	AH_WP_SPIN_PRIZE_REWARD_STEP = 0x80,
	AH_WP_SPIN_BEAM_STEP = 0x200,
	AH_WP_SPIN_WISP_STEP = 0x100,
	AH_WP_SPIN_REWARD_RING_STEP = 0xc,
	AH_WP_FULL_TURN = 0x1000,
	AH_WP_REWARD_PHASE_STEP = 0x20,
	AH_WP_WISP_RISE_RATE = 0x20,
	AH_WP_WISP_RISE_RATE_STEP = 0x10,
	AH_WP_WISP_FAR_MAX_HEIGHT = 0x600,
	AH_WP_WISP_NEAR_MAX_HEIGHT = 0x400,
	AH_WP_WISP_FIRST_FRAMES = 4,
	AH_WP_WISP_FADE_IN_STEP = 0x380,
	AH_WP_WISP_FADE_OUT_RANGE = 0xc00,
	AH_WP_OPEN_BEAM_ALPHA = 0xc00,
	AH_WP_OPEN_RING_ALPHA = 0x400,
	AH_WP_OPEN_RING_HEIGHT_STEP = 0x400,
	AH_WP_FULL_ALPHA = 0x1000,
	AH_WP_NAME_LEVEL_ID_OFFSET = 8,
};

s16 *AH_WarpPad_GetSpawnPosRot(s16 *posData)
{
	struct Thread *t;
	struct Instance *inst;

	for (t = GAME_TRACKER->threadBuckets[WARPPAD].thread; t != NULL; t = t->siblingThread)
	{
		inst = t->inst;
		if (((struct WarpPad *)t->object)->levelID == AdventureSession_PadOfLevel(GAME_TRACKER->prevLEV))
		{
			posData[0] = inst->matrix.t[0] + ((MATH_Cos(inst->instDef->rot.y) * AH_WP_SPAWN_FORWARD_OFFSET) >> 12);
			posData[1] = inst->matrix.t[1];
			posData[2] = inst->matrix.t[2] + ((MATH_Sin(inst->instDef->rot.y) * -AH_WP_SPAWN_FORWARD_OFFSET) >> 12);
			return &inst->instDef->rot.x;
		}
	}
	return NULL;
}

CTR_STATIC_ASSERT(sizeof(struct WarpPad) == 0xbc);
CTR_STATIC_ASSERT(sizeof(struct WarpPad) < THREAD_MEDIUM_STACK_SIZE - sizeof(struct Item));
CTR_STATIC_ASSERT(offsetof(struct WarpPad, lightDirGem) == 0x9c);
CTR_STATIC_ASSERT(offsetof(struct WarpPad, levelID) == 0xb4);

void AH_WarpPad_AllWarppadNum()
{
	for (struct Thread *t = GAME_TRACKER->threadBuckets[WARPPAD].thread; t != NULL; t = t->siblingThread)
	{
		AH_Requirements_SelectDigits(&((struct WarpPad *)t->object)->requirements);
	}
	for (struct Thread *t = GAME_TRACKER->threadBuckets[STATIC].thread; t != NULL; t = t->siblingThread)
	{
		if (t->funcThTick == AH_Door_ThTick)
		{
			AH_Requirements_SelectDigits(&((struct WoodDoor *)t->object)->requirements);
		}
		else if (t->funcThTick == AH_Garage_ThTick)
		{
			AH_Requirements_SelectDigits(&((struct BossGarageDoor *)t->object)->requirements);
		}
	}
}

void AH_WarpPad_MenuProc(struct RectMenu *menu)
{
	RECTMENU_Hide(menu);

	switch (menu->rowSelected)
	{
	case 0:
		GAME_TRACKER->gameMode2 |= TOKEN_RACE;
		break;
	case 1:
		GAME_TRACKER->gameMode1 |= RELIC_RACE;
		break;
	}
}

static void AH_WarpPad_LightItem(struct WarpPad *warppadObj, struct Instance *item)
{
	switch (item->model->id)
	{
	case STATIC_GEM:
	case STATIC_KEY: Vector_SpecLightSpin3D(item, &warppadObj->spinRot_Prize, &warppadObj->lightDirGem); break;
	case STATIC_RELIC: Vector_SpecLightSpin3D(item, &warppadObj->spinRot_Prize, &warppadObj->lightDirRelic); break;
	case STATIC_TOKEN: Vector_SpecLightSpin3D(item, &warppadObj->spinRot_Prize, &warppadObj->lightDirToken); break;
	default: break;
	}
}

static s32 AH_WarpPad_PrizeScale(s32 modelID)
{
	switch (modelID)
	{
	case PU_RANDOM_CRATE: return AH_WP_SECRET_PRIZE_SCALE;
	case STATIC_TROPHY: return AH_WP_TROPHY_PRIZE_SCALE;
	case STATIC_RELIC: return AH_WP_RELIC_PRIZE_SCALE;
	default: return AH_WP_STANDARD_ITEM_SCALE;
	}
}

// Colors an item and sets its light for the reward it shows.
static void AH_WarpPad_StyleItem(struct WarpPad *warppadObj, struct Instance *item, int rewardKind)
{
	const SVec3 *light = AH_Reward_Light(rewardKind);
	if (light == NULL)
	{
		return;
	}
	switch (AdventureSession_PrizeModel(rewardKind))
	{
	case STATIC_RELIC: warppadObj->lightDirRelic = *light; break;
	case STATIC_TOKEN: warppadObj->lightDirToken = *light; break;
	default: warppadObj->lightDirGem = *light; break;
	}
	AH_Reward_Style(item, rewardKind);
}

void AH_WarpPad_SpinRewards(struct Instance *prizeInst, struct WarpPad *warppadObj, s16 index, s32 count, Vec3 position)
{
	s32 thirds;
	s32 trig;

	ConvertRotToMatrix(&prizeInst->matrix, &warppadObj->spinRot_Prize);
	AH_WarpPad_LightItem(warppadObj, prizeInst);

	thirds = (s16)(AH_WP_REWARD_SPACING_ANGLE * index + warppadObj->bobPhase);

	trig = MATH_Sin(thirds);
	trig = ((trig * 64) >> 0xc) + AH_WP_FLOATING_OBJECT_HEIGHT;
	prizeInst->matrix.t[1] = position.y + trig;

	// do not use original "thirds",
	// set new value without "+="
	thirds = AH_WP_FULL_TURN / count * index + warppadObj->spinRot_Rewards.y;

	trig = MATH_Sin(thirds);
	prizeInst->matrix.t[0] = position.x + (trig * 0xA0 >> 0xc);

	thirds = AH_WP_FULL_TURN / count * index + warppadObj->spinRot_Rewards.y;
	trig = MATH_Cos(thirds);
	prizeInst->matrix.t[2] = position.z + (trig * 0xA0 >> 0xc);
}

static void AH_WarpPad_RequestRace(s16 levelID)
{
	sdata->seedAdventureGrid = true;
	MainRaceTrack_RequestLoad(levelID);
}

static char *AH_WarpPad_LevelTitle(int level)
{
	const int cup = AdventureRules_CupOfLevel(level);
	if (cup >= 0)
	{
		return GAME_LANGUAGE_STRINGS[AH_WARP_CUPS[cup].lngIndex_CupName];
	}
	if (level >= NATIVE_TRACK_CUSTOM_ID_BASE)
	{
		const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level);
		// The font routines take mutable strings but do not write them.
		return (char *)(track != NULL ? track->title : "");
	}
	return GAME_LANGUAGE_STRINGS[AH_LEVEL_METADATA[level].name_LNG];
}

char *AH_WarpPad_Title(int pad)
{
	static char s_hiddenTitle[] = "??????";
	return AdventureSession_PadHidden(pad) ? s_hiddenTitle : AH_WarpPad_LevelTitle(AdventureSession_RaceDestination(pad));
}

// Advances the warp animation; true once it has run long enough to load.
static b32 AH_WarpPad_Warp(struct WarpPad *warppadObj, struct Driver *driver)
{
	warppadObj->boolEnteredWarppad = 1;
	warppadObj->framesWarping++;
	driver->funcPtrs[DRIVER_FUNC_INIT] = VehStuckProc_Warp_Init;
	return warppadObj->framesWarping >= AH_WP_WARP_LOAD_FRAMES;
}

static void AH_WarpPad_StartCup(const struct WarpPad *pad)
{
	struct GameTracker *cupGT = GAME_TRACKER;
	const int cupID = AdventureRules_CupOfLevel(AdventureSession_EnterPad(pad->levelID));
	GAME_REMOVE_CONFIG_0 |= ADVENTURE_ARENA;
	GAME_ADD_CONFIG_0 |= ADVENTURE_CUP;
	cupGT->cup.trackIndex = 0;
	cupGT->cup.cupID = cupID;
	memset(cupGT->cup.points, 0, sizeof(cupGT->cup.points));

	AH_WarpPad_RequestRace((s16)AdventureSession_CupTrack(cupID, cupGT->cup.trackIndex));
}

static void AH_WarpPad_EnterRelicOnly(struct WarpPad *warppadObj, struct Driver *driver)
{
	if (!AH_WarpPad_Warp(warppadObj, driver))
	{
		return;
	}

	GAME_ADD_CONFIG_0 |= RELIC_RACE;
	GAME_REMOVE_CONFIG_0 |= ADVENTURE_ARENA;
	MainRaceTrack_RequestLoad(AdventureSession_EnterPad(warppadObj->levelID));
}

static void AH_WarpPad_EnterCrystalArena(struct WarpPad *warppadObj, struct Driver *driver)
{
	if (!AH_WarpPad_Warp(warppadObj, driver))
	{
		return;
	}

	// Dont have hint "collect every crystal"
	if (!(GAME_ADV_PROGRESS.rewards[ADV_REWARD_HINT_COLLECT_EVERY_CRYSTAL / 32] & MEMCARD_BIT_MASK(ADV_REWARD_HINT_COLLECT_EVERY_CRYSTAL)))
	{
		MainFrame_RequestMaskHint(ADV_MASK_HINT_ID_COLLECT_EVERY_CRYSTAL, 1);
	}

	// Keep animating the portal while the crystal hint finishes.
	if (!(s16)AH_MaskHint_boolCanSpawn())
	{
		return;
	}

	GAME_REMOVE_CONFIG_0 |= ADVENTURE_ARENA;
	GAME_TRACKER->originalEventTime = AH_WARP_BATTLE_TIMES[AdventureSession_RaceDestination(warppadObj->levelID) - AH_WP_ID_FIRST_BATTLE_TRACK];
	GAME_ADD_CONFIG_0 |= CRYSTAL_CHALLENGE;
	MainRaceTrack_RequestLoad(AdventureSession_EnterPad(warppadObj->levelID));
}

static void AH_WarpPad_EnterTrophyRace(struct WarpPad *warppadObj, struct Driver *driver)
{
	if (!AH_WarpPad_Warp(warppadObj, driver))
	{
		return;
	}

	// Rem Adventure Arena
	GAME_REMOVE_CONFIG_0 |= ADVENTURE_ARENA;

	AH_WarpPad_RequestRace(AdventureSession_EnterPad(warppadObj->levelID));
}

// Sets the mode of the challenge to play, asking when the pad offers both. False while the
// player is still choosing.
static b32 AH_WarpPad_ChooseChallenge(int tokenEvent, int relicEvent)
{
	if (tokenEvent < 0)
	{
		GAME_TRACKER->gameMode1 |= RELIC_RACE;
		return true;
	}
	if (relicEvent < 0)
	{
		GAME_TRACKER->gameMode2 |= TOKEN_RACE;
		return true;
	}

	if (AH_WARP_MENU_OPENED == 0 && (GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) != 0)
	{
		AH_WARP_MENU.rowSelected = AdventureSession_Won(tokenEvent);
		RECTMENU_Show(&AH_WARP_MENU);
		AH_WARP_MENU_OPENED = 1;
	}
	return (s16)RECTMENU_BoolHidden(&AH_WARP_MENU) != 0;
}

// Asks for the chosen challenge's hint if it was never shown; true once no hint is pending.
static b32 AH_WarpPad_ChallengeHintDone(void)
{
	s16 hintID = ADV_MASK_HINT_ID_RELIC_CHALLENGE;
	if ((GAME_TRACKER->gameMode2 & TOKEN_RACE) != 0)
	{
		hintID = ADV_MASK_HINT_ID_CTR_TOKEN_CHALLENGE;
	}

	if (!CHECK_ADV_BIT(GAME_ADV_PROGRESS.rewards, ADV_REWARD_FIRST_HINT + hintID))
	{
		MainFrame_RequestMaskHint(hintID, 1);
	}
	return (s16)AH_MaskHint_boolCanSpawn() != 0;
}

static void AH_WarpPad_EnterChallenge(struct WarpPad *warppadObj, struct Driver *driver, int tokenEvent, int relicEvent)
{
	if (warppadObj->framesWarping >= AH_WP_WARP_LOAD_FRAMES && AH_WarpPad_ChooseChallenge(tokenEvent, relicEvent) && AH_WarpPad_ChallengeHintDone())
	{
		// reset for future gameplay
		AH_WARP_MENU_OPENED = 0;

		// Rem Adventure Arena
		GAME_REMOVE_CONFIG_0 |= ADVENTURE_ARENA;

		AH_WarpPad_RequestRace(AdventureSession_EnterPad(warppadObj->levelID));
	}

	// The portal holds the driver while the choice and the hint are pending.
	if (warppadObj->framesWarping < AH_WP_TROPHY_PORTAL_HOLD_FRAMES)
	{
		warppadObj->framesWarping++;
	}
	warppadObj->boolEnteredWarppad = 1;
	driver->funcPtrs[DRIVER_FUNC_INIT] = VehStuckProc_Warp_Init;
}

static void AH_WarpPad_Enter(struct WarpPad *pad, struct Driver *driver)
{
	int event = AdventureSession_PadActivation(pad->levelID);
	if (event < 0 || (!g_config.unlockAllPortals && !AdventureSession_Met(event)))
	{
		return;
	}
	const struct AdventureEvent *activation = &AdventureSession_Rules()->events[event];
	switch (activation->kind)
	{
	case ADV_EVENT_GEM_CUP:
		if (AH_WarpPad_Warp(pad, driver))
		{
			AH_WarpPad_StartCup(pad);
		}
		break;
	case ADV_EVENT_CRYSTAL_ARENA:
		AH_WarpPad_EnterCrystalArena(pad, driver);
		break;
	case ADV_EVENT_TROPHY_RACE:
		if (!AdventureSession_Won(event) || AdventureSession_Won(AdventureSession_BossEvent(GAME_TRACKER->levelID)))
		{
			AH_WarpPad_EnterTrophyRace(pad, driver);
		}
		break;
	case ADV_EVENT_CTR_CHALLENGE:
	case ADV_EVENT_RELIC_RACE:
	{
		int token = AdventureSession_PadEvent(ADV_EVENT_CTR_CHALLENGE, pad->levelID);
		int relic = AdventureSession_PadEvent(ADV_EVENT_RELIC_RACE, pad->levelID);
		if (token < 0 && AdventureSession_PadEvent(ADV_EVENT_TROPHY_RACE, pad->levelID) < 0)
		{
			AH_WarpPad_EnterRelicOnly(pad, driver);
		}
		else
		{
			AH_WarpPad_EnterChallenge(pad, driver, token, relic);
		}
		break;
	}
	}
}

static void AH_WarpPad_AnimateRequirements(struct WarpPad *warppadObj, const struct Instance *warppadInst)
{
	const struct PushBuffer *pushBuffer = &GAME_TRACKER->pushBuffer[0];
	const Vec3 *position = (const Vec3 *)warppadInst->matrix.t;
	const s16 angle = -ratan2(position->x - pushBuffer->pos.x, position->z - pushBuffer->pos.z);
	AH_Requirements_Animate(&warppadObj->requirements, position, angle, AH_REQUIREMENT_PAD_COLUMNS);
}

void AH_WarpPad_ThTick(struct Thread *t)
{
	struct Driver *driver;
	struct Instance *driverInst;
	s32 i;
	b16 boolOpen;

	struct WarpPad *warppadObj;
	struct Instance *warppadInst;

	s32 x, y, z, dist;
	s32 rangeLevel;
	u32 unsignedLevel;

	s16 wispMaxHeight;
	s16 wispRiseRate;
	s32 rng1;
	s32 resetQuotient;

	s16 rewardScale;
	s32 rewardScale2;
	s32 prizeCount;

	rewardScale = AH_WP_REWARD_FULL_SCALE;
	warppadObj = t->object;
	warppadInst = t->inst;
	driver = GAME_TRACKER->drivers[0];
	boolOpen = AH_Instances_InView(warppadInst);

	AH_Requirements_SetVisible(&warppadObj->requirements, boolOpen);
	AH_Instances_SetVisible(warppadObj->slots.inst, WPIS_NUM_INSTANCES, boolOpen);

	warppadInst->flags |= HIDE_MODEL;

	driverInst = driver->instSelf;

	x = driverInst->matrix.t[0];
	x = (s32)((u32)warppadInst->matrix.t[0] - (u32)x);
	y = CTR_MipsSubLo(warppadInst->matrix.t[1], driverInst->matrix.t[1]);
	// NOTE(aalhendi): Keep the Z input separate from its displacement while
	// the three squared terms overlap in the register schedule.
	{
		s32 portalZ;
		register s32 playerZ CTR_PSX_REGISTER("$2");
		portalZ = warppadInst->matrix.t[2];
		playerZ = driverInst->matrix.t[2];
		z = (s32)((u32)portalZ - (u32)playerZ);
	}
	dist = (s32)((u32)CTR_MipsMulLo(x, x) + (u32)CTR_MipsMulLo(y, y) + (u32)CTR_MipsMulLo(z, z));

	rangeLevel = warppadObj->levelID;
	unsignedLevel = (u16)warppadObj->levelID;
	// if near a portal
	if (
	    // Trophy tracks (-16)
	    ((rangeLevel < AH_WP_ID_SLIDE_COLISEUM) && (dist < AH_WP_LONG_RANGE_NEAR_DIST_SQ)) ||

	    // Slide Col + Turbo Track (-16)
	    (((unsignedLevel - AH_WP_ID_SLIDE_COLISEUM) < 2) && (dist < AH_WP_SHORT_RANGE_NEAR_DIST_SQ)) ||

	    // Battle tracks (-18)
	    (((unsignedLevel - AH_WP_ID_FIRST_BATTLE_TRACK) < AH_WP_BATTLE_TRACK_ID_SPAN) && (dist < AH_WP_LONG_RANGE_NEAR_DIST_SQ)) ||

	    // Gem cups
	    ((rangeLevel >= AH_WP_ID_FIRST_GEM_CUP) && (dist < AH_WP_SHORT_RANGE_NEAR_DIST_SQ)))
	{
		// if you are near a new warppad, or if you already were
		// determined as near the same warppad in the last frame,
		// then use this warppad as the "closest". Otherwise the
		// game could run this for two warppads right next to each other
		if ((AH_WARP_NEAREST_ID == -1) || (AH_WARP_NEAREST_ID == warppadObj->levelID))
		{
			// saved as nearest warppad
			AH_WARP_NEAREST_ID = warppadObj->levelID;
			{
				struct PushBuffer *pushBuffer = &GAME_TRACKER->pushBuffer[0];
				if (AH_HINT_STATE == 0)
				{
					DecalFont_DrawLine(AH_WarpPad_Title(warppadObj->levelID),
					                   pushBuffer->rect.x + (pushBuffer->rect.w >> 1), pushBuffer->rect.y + pushBuffer->rect.h - 30, FONT_BIG,
					                   JUSTIFY_CENTER | ORANGE);
				}
				if (!AdventureSession_PadHidden(warppadObj->levelID) && AdventureSession_PadEvent(ADV_EVENT_GEM_CUP, warppadObj->levelID) >= 0)
				{
					if (!(GAME_ADV_PROGRESS.rewards[ADV_REWARD_HINT_GEM_CUPS_CHALLENGE / 32] & MEMCARD_BIT_MASK(ADV_REWARD_HINT_GEM_CUPS_CHALLENGE)) &&
					    warppadObj->requirements.count > 0)
					{
						MainFrame_RequestMaskHint(ADV_MASK_HINT_ID_GEM_CUPS_CHALLENGE, 0);
					}
				}
				else
				{
					// The hint follows what the closed pad is missing.
					struct AdventureUnlockProgress missing;
					s32 askedModel = 0;
					if (warppadObj->requirements.count > 0 && AdventureSession_UnlockProgress(warppadObj->levelID, &missing))
					{
						askedModel = AdventureSession_PrizeModel(AH_Requirements_RewardKind(&missing));
					}
					if (askedModel == STATIC_RELIC)
					{
						if (!(GAME_ADV_PROGRESS.rewards[ADV_REWARD_HINT_MUST_GET_10_RELICS / 32] & MEMCARD_BIT_MASK(ADV_REWARD_HINT_MUST_GET_10_RELICS)))
						{
							MainFrame_RequestMaskHint(ADV_MASK_HINT_ID_MUST_GET_10_RELICS, 0);
						}
					}
					else if (askedModel == STATIC_TROPHY)
					{
						if (!(GAME_ADV_PROGRESS.rewards[ADV_REWARD_HINT_NEED_MORE_TROPHIES / 32] & MEMCARD_BIT_MASK(ADV_REWARD_HINT_NEED_MORE_TROPHIES)))
						{
							MainFrame_RequestMaskHint(ADV_MASK_HINT_ID_NEED_MORE_TROPHIES, 0);
						}
					}
				}
			}
		}
	}

	// not near portal
	else
	{
		AH_WARP_NEAREST_ID = -1;
	}

	// if warppad is locked
	if (warppadObj->requirements.count > 0)
	{
		AH_WarpPad_AnimateRequirements(warppadObj, warppadInst);
		return;
	}

	// === Assume Unlocked ===

	// A warp already under way goes on even if the driver drifts out of reach. Once the flag
	// is on screen, loading has been finalized.
	if ((dist <= AH_WP_WARP_TRIGGER_DIST_SQ || warppadObj->boolEnteredWarppad != 0) && !RaceFlag_IsTransitioning())
	{
		AH_WarpPad_Enter(warppadObj, driver);
	}

	if ((warppadObj->slots.inst[WPIS_OPEN_BEAM] != 0) && ((GAME_TRACKER->timer & 1) != 0))
	{
		s32 beamRng;
		warppadObj->spinRot_Beam.x = 0;
		// Randomized beam rotation advances only on odd frames.
		beamRng = MixRNG_Scramble();
		warppadObj->spinRot_Beam.z = 0;
		warppadObj->spinRot_Beam.y += ((beamRng >> 3) % 6 + 1) * AH_WP_SPIN_BEAM_STEP;

		ConvertRotToMatrix(&warppadObj->slots.inst[WPIS_OPEN_BEAM]->matrix, &warppadObj->spinRot_Beam);
	}

	i = 0;


	for (; i < AH_WP_WISP_COUNT; i++)
	{
		wispRiseRate = i * AH_WP_WISP_RISE_RATE_STEP + AH_WP_WISP_RISE_RATE;

		if (warppadObj->slots.visuals.rings[i] != 0)
		{
			wispMaxHeight = AH_WP_WISP_FAR_MAX_HEIGHT;

			// if close to this warppad
			if (AH_WARP_NEAREST_ID != -1)
			{
				wispMaxHeight = AH_WP_WISP_NEAR_MAX_HEIGHT;
			}

			warppadObj->spinRot_Wisp[i].x = 0;
			warppadObj->spinRot_Wisp[i].z = 0;

			warppadObj->spinRot_Wisp[i].y += AH_WP_SPIN_WISP_STEP;

			ConvertRotToMatrix(&warppadObj->slots.visuals.rings[i]->matrix,
			                   (SVec3 *)((u32)warppadObj + offsetof(struct WarpPad, spinRot_Wisp) + i * sizeof(SVec3Slot)));

			// if height hasn't reached max height
			if (warppadObj->slots.visuals.rings[i]->matrix.t[1] < (warppadInst->matrix.t[1] + wispMaxHeight))
			{
				warppadObj->slots.visuals.rings[i]->matrix.t[1] += wispRiseRate;

				// if height hasn't reached 4x RiseRate,
				// first 4 frames of rising
				if (warppadObj->slots.visuals.rings[i]->matrix.t[1] < (warppadInst->matrix.t[1] + wispRiseRate * AH_WP_WISP_FIRST_FRAMES))
				{
					// reduce transparency
					warppadObj->slots.visuals.rings[i]->alphaScale -= AH_WP_WISP_FADE_IN_STEP;
				}

				// after first 4 frames
				else
				{
					// add transparency as the wisp spirals upward (~0x60  per frame)
					warppadObj->slots.visuals.rings[i]->alphaScale += AH_WP_WISP_FADE_OUT_RANGE / (wispMaxHeight / wispRiseRate);
				}
			}

			// eached max height
			else
			{
				// reset height
				warppadObj->slots.visuals.rings[i]->matrix.t[1] = warppadInst->matrix.t[1];

				// full transparency
				warppadObj->slots.visuals.rings[i]->alphaScale = AH_WP_FULL_ALPHA;

				rng1 = MixRNG_Scramble() >> 3;

				resetQuotient = rng1;
				if (rng1 < 0)
				{
					resetQuotient = rng1 + 0xfff;
				}

				warppadObj->spinRot_Wisp[i].y = rng1 + (resetQuotient >> 0xc) * -AH_WP_FULL_ALPHA;
			}
		}
	}

	warppadObj->spinRot_Prize.y += AH_WP_SPIN_PRIZE_REWARD_STEP;


	if (dist > AH_WP_REWARD_FADE_DIST_SQ)
	{
		u32 fadeDistance = dist - AH_WP_REWARD_FADE_DIST_SQ;
		if (fadeDistance > AH_WP_REWARD_FADE_DIST_SQ)
		{
			fadeDistance = AH_WP_REWARD_FADE_DIST_SQ;
		}
		// The fixed-point numerator reaches 0x90000000, beyond signed 32-bit range.
		rewardScale = (AH_WP_REWARD_FADE_DIST_SQ - fadeDistance) * AH_WP_REWARD_FULL_SCALE / AH_WP_REWARD_FADE_DIST_SQ;
	}

	prizeCount = 0;
	while (prizeCount < AH_WP_REWARD_INSTANCE_COUNT && warppadObj->slots.visuals.prizes[prizeCount] != 0)
	{
		prizeCount++;
	}

	for (i = 0; i < AH_WP_REWARD_INSTANCE_COUNT; i++)
	{
		warppadObj->spinRot_Prize.z = AH_WP_PRIZE_TILT_Z;

		if (warppadObj->slots.visuals.prizes[i] != 0)
		{
			// NOTE(aalhendi): Position is a by-value vector, split between
			// the last argument register and the stack on MIPS.
			AH_WarpPad_SpinRewards(warppadObj->slots.visuals.prizes[i], warppadObj, i, prizeCount, *(const Vec3 *)warppadInst->matrix.t);

			rewardScale2 = (AH_WarpPad_PrizeScale(warppadObj->slots.visuals.prizes[i]->model->id) * rewardScale) >> 8;
			warppadObj->slots.visuals.prizes[i]->scale.x = rewardScale2;
			warppadObj->slots.visuals.prizes[i]->scale.y = rewardScale2;
			warppadObj->slots.visuals.prizes[i]->scale.z = rewardScale2;
			if (rewardScale == 0)
				warppadObj->slots.visuals.prizes[i]->flags |= HIDE_MODEL;
			else
				warppadObj->slots.visuals.prizes[i]->flags &= ~HIDE_MODEL;
		}

	}
	warppadObj->bobPhase += AH_WP_REWARD_PHASE_STEP;
	warppadObj->spinRot_Rewards.y += AH_WP_SPIN_REWARD_RING_STEP;
}

void AH_WarpPad_ThDestroy(struct Thread *t)
{
	struct WarpPad *warppadObj = t->object;

	AH_Requirements_Destroy(&warppadObj->requirements);
	AH_Instances_Destroy(warppadObj->slots.inst, WPIS_NUM_INSTANCES);
}

static struct Instance *AH_WarpPad_BirthPrizeModel(struct Thread *t, struct Instance *inst, int model)
{
	if (model == NOFUNC || GAME_TRACKER->modelPtr[model] == NULL)
	{
		return NULL;
	}

	struct Instance *prize = INSTANCE_Birth3D(GAME_TRACKER->modelPtr[model], "prize", t);
	if (prize == NULL)
	{
		return NULL;
	}
	prize->matrix = inst->matrix;
	prize->matrix.t[1] += AH_WP_FLOATING_OBJECT_HEIGHT;
	prize->scale.x = AH_WarpPad_PrizeScale(model);
	prize->scale.y = prize->scale.x;
	prize->scale.z = prize->scale.x;
	return prize;
}

static struct Instance *AH_WarpPad_BirthPrize(struct WarpPad *warppadObj, struct Thread *t, struct Instance *inst, int reward)
{
	const int model = AdventureSession_PrizeModel(reward);
	struct Instance *prize = AH_WarpPad_BirthPrizeModel(t, inst, model);
	if (prize == NULL)
	{
		return NULL;
	}
	AH_WarpPad_StyleItem(warppadObj, prize, reward);
	if (model == STATIC_TOKEN)
	{
		prize->flags |= DRAW_TRANSPARENT;
	}
	return prize;
}

static const int s_prizeEvents[] = {ADV_EVENT_TROPHY_RACE, ADV_EVENT_RELIC_RACE, ADV_EVENT_CTR_CHALLENGE, ADV_EVENT_CRYSTAL_ARENA, ADV_EVENT_GEM_CUP};

// Each event the pad still offers shows its rewards. While a trophy race is pending they circle the pad together.
// A single crate stands for all the rewards that are a secret.
static void AH_WarpPad_ShowPrizes(struct WarpPad *warppadObj, struct Thread *t, struct Instance *inst)
{
	const struct AdventureRules *rules = AdventureSession_Rules();
	int shown = 0;
	b32 hosted = false;
	b32 raceHosted = false;
	b32 pending = false;
	b32 trophyPending = false;
	b32 secret = false;

	for (size_t i = 0; i < sizeof(s_prizeEvents) / sizeof(s_prizeEvents[0]); i++)
	{
		const int kind = s_prizeEvents[i];
		const int event = AdventureSession_PadEvent(kind, warppadObj->levelID);
		if (event < 0)
		{
			continue;
		}
		hosted = true;
		raceHosted |= kind == ADV_EVENT_TROPHY_RACE || kind == ADV_EVENT_CTR_CHALLENGE;
		const int positions = AdventureSession_ShownPositions(event);
		for (int position = 0; position < positions && shown < AH_WP_REWARD_INSTANCE_COUNT; position++)
		{
			if (AdventureProgress_IsGranted(AdventureSession_Progress(), event, position))
			{
				continue;
			}
			pending = true;
			trophyPending |= kind == ADV_EVENT_TROPHY_RACE;
			if (AdventureSession_RewardHidden(event, position))
			{
				secret = true;
				continue;
			}
			struct Instance *prize = AH_WarpPad_BirthPrize(warppadObj, t, inst, rules->events[event].positions[position]);
			if (prize != NULL)
			{
				warppadObj->slots.visuals.prizes[shown++] = prize;
			}
		}
	}
	if (secret && shown < AH_WP_REWARD_INSTANCE_COUNT)
	{
		warppadObj->slots.visuals.prizes[shown] = AH_WarpPad_BirthPrizeModel(t, inst, PU_RANDOM_CRATE);
	}
	// The map would tell apart a hidden pad by its color.
	if (hosted && !trophyPending && !AdventureSession_PadHidden(warppadObj->levelID))
	{
		if (!pending)
		{
			t->modelIndex = AH_WP_VISUAL_COMPLETE;
		}
		else
		{
			t->modelIndex = raceHosted ? AH_WP_VISUAL_RELIC_TOKEN_OPEN : AH_WP_VISUAL_COLOR_CYCLE_OPEN;
		}
	}
}

void AH_WarpPad_LInB(struct Instance *inst)
{
	s32 i;

	s16 nameIndex;

	struct Thread *t;
	struct WarpPad *warppadObj;

	t = inst->thread;
	if (t != NULL)
	{
		return;
	}

	inst->thread = PROC_BirthWithObject(SIZE_RELATIVE_POOL_BUCKET(sizeof(struct WarpPad), NONE, MEDIUM, WARPPAD),

	                                    AH_WarpPad_ThTick, // behavior
	                                    "warppad",         // debug name
	                                    0                  // thread relative
	);

	t = inst->thread;
	if (t == 0)
	{
		return;
	}
	t->inst = inst;

	t->funcThDestroy = AH_WarpPad_ThDestroy;

	// locked
	t->modelIndex = AH_WP_VISUAL_LOCKED;

	// make invisible
	// this is the red triangle
	// instance from DCxDemo's LEV Viewer
	warppadObj = t->object;
	inst->flags |= HIDE_MODEL;
	warppadObj->levelID = 0; // this is dingo canyon
	warppadObj->boolEnteredWarppad = 0;
	warppadObj->framesWarping = 0;


	for (nameIndex = AH_WP_NAME_LEVEL_ID_OFFSET; inst->name[nameIndex] != 0; nameIndex++)
	{
		warppadObj->levelID *= 10;
		warppadObj->levelID += (s16)((u8)inst->name[nameIndex] - '0');
	}

	// NOTE(aalhendi): Pool objects are not zeroed, and the destroy callback visits every slot.
	memset(&warppadObj->slots, 0, sizeof(warppadObj->slots));

	struct AdventureUnlockProgress requirements[ADV_RULES_MAX_CLAUSES];
	const int requirementCount = g_config.unlockAllPortals ? 0 : AdventureSession_PadRequirements(warppadObj->levelID, requirements);
	const Vec3 anchor = {.x = inst->matrix.t[0], .y = inst->matrix.t[1] + AH_WP_FLOATING_OBJECT_HEIGHT, .z = inst->matrix.t[2]};
	AH_Requirements_Show(&warppadObj->requirements, t, &anchor, AH_REQUIREMENT_PAD_COLUMNS, requirements, requirementCount);
	if (warppadObj->requirements.count > 0)
	{
		return;
	}
	t->modelIndex = AH_WP_VISUAL_TROPHY_OPEN;

	// if beam model exists
	if (GAME_TRACKER->modelPtr[STATIC_BEAM] != 0)
	{
		warppadObj->slots.inst[WPIS_OPEN_BEAM] = INSTANCE_Birth3D(GAME_TRACKER->modelPtr[STATIC_BEAM], "beam", t);

		warppadObj->slots.inst[WPIS_OPEN_BEAM]->matrix = inst->matrix;
		warppadObj->slots.inst[WPIS_OPEN_BEAM]->matrix.t[0] = inst->matrix.t[0];
		warppadObj->slots.inst[WPIS_OPEN_BEAM]->matrix.t[1] = inst->matrix.t[1];
		warppadObj->slots.inst[WPIS_OPEN_BEAM]->matrix.t[2] = inst->matrix.t[2];

		warppadObj->slots.inst[WPIS_OPEN_BEAM]->alphaScale = AH_WP_OPEN_BEAM_ALPHA;
	}

	else
		warppadObj->slots.inst[WPIS_OPEN_BEAM] = 0;

	// if spiral ring exists
	for (i = 0; i < AH_WP_WISP_COUNT; i++)
	{
		if (GAME_TRACKER->modelPtr[STATIC_BOTTOMRING] != 0)
		{
			warppadObj->slots.visuals.rings[i] = INSTANCE_Birth3D(GAME_TRACKER->modelPtr[STATIC_BOTTOMRING], "bottomRing", t);

			warppadObj->slots.visuals.rings[i]->matrix = inst->matrix;
			warppadObj->slots.visuals.rings[i]->matrix.t[0] = inst->matrix.t[0];
			warppadObj->slots.visuals.rings[i]->matrix.t[1] = inst->matrix.t[1] + i * AH_WP_OPEN_RING_HEIGHT_STEP;
			warppadObj->slots.visuals.rings[i]->matrix.t[2] = inst->matrix.t[2];

			warppadObj->slots.visuals.rings[i]->alphaScale = AH_WP_OPEN_RING_ALPHA;
		}
		else
			warppadObj->slots.visuals.rings[i] = 0;
	}

	for (i = 0; i < AH_WP_REWARD_INSTANCE_COUNT; i++)
	{
		warppadObj->slots.visuals.prizes[i] = 0;
	}
	warppadObj->bobPhase = 0;

	warppadObj->spinRot_Prize.x = 0;
	warppadObj->spinRot_Prize.y = 0;
	warppadObj->spinRot_Prize.z = 0;

	warppadObj->spinRot_Beam.x = 0;
	warppadObj->spinRot_Beam.y = 0;
	warppadObj->spinRot_Beam.z = 0;

	for (i = 0; i < AH_WP_WISP_COUNT; i++)
	{
		warppadObj->spinRot_Wisp[i].x = 0;
		warppadObj->spinRot_Wisp[i].y = 0;
		warppadObj->spinRot_Wisp[i].z = 0;
	}

	AH_WarpPad_ShowPrizes(warppadObj, t, inst);
}
