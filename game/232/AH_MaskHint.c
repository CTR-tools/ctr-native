#include <common.h>

SVec3 ah_maskOffsetPos CTR_PSX_MATCH_SECTION(".data.ah_maskOffsetPos") = {-0x14, 0, 0x50};
SVec3 ah_maskOffsetRot CTR_PSX_MATCH_SECTION(".data.ah_maskOffsetRot") = {0x7AF, 0x258, 0x78};
static SVec3 ah_maskHintPositions[2] CTR_PSX_MATCH_SECTION(".data.ah_maskHintPositions") = {{-0x46, 0, 0x140}, {-0x3C, 0, 0x118}};
static SVec3 ah_maskHintRotations[2] CTR_PSX_MATCH_SECTION(".data.ah_maskHintRotations") = {{0x7af, 0x258, 0x78}, {0x800, 0x64, 0}};
int ah_maskFrameCurr CTR_PSX_MATCH_SECTION(".data.ah_maskFrameCurr") = 0;
static struct ParticleEmitter ah_emSet_maskSpawn[0xA] CTR_PSX_MATCH_SECTION(".data.ah_emSet_maskSpawn") = {
    {.flags = 1, .initOffset = 12, .InitTypes = {.FuncInit = {.particle_colorFlags = 0xa1, .particle_lifespan = 20}}},
    {.flags = 0x1b,
	 .initOffset = 0,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0x1900, .velocity = -0x640}, .rngSeed = {.startVal = 0x3200, .velocity = 0xc80}}}},
    {.flags = 0x1b,
	 .initOffset = 2,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0x1900, .velocity = -0x640}, .rngSeed = {.startVal = 0x3200, .velocity = 0xc80}}}},
    {.flags = 0x1b,
	 .initOffset = 1,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0xc80, .velocity = 0x190}, .rngSeed = {.startVal = 0x1900, .velocity = 0x640}}}},
    {.flags = 3, .initOffset = 5, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x800, .velocity = -0x20}}}},
    {.flags = 9, .initOffset = 4, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 1}, .rngSeed = {.startVal = 0x1000}}}},
    {.flags = 5, .initOffset = 7, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {.flags = 5, .initOffset = 8, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {.flags = 5, .initOffset = 9, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {0},
};
static struct ParticleEmitter ah_emSet_maskLeave[0xA] CTR_PSX_MATCH_SECTION(".data.ah_emSet_maskLeave") = {
    {.flags = 1, .initOffset = 12, .InitTypes = {.FuncInit = {.particle_colorFlags = 0xa1, .particle_lifespan = 20}}},
    {.flags = 0x1b,
	 .initOffset = 0,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0x640, .velocity = -0xc80}, .rngSeed = {.startVal = 0xc80, .velocity = 0x1900}}}},
    {.flags = 0x1b,
	 .initOffset = 2,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0x640, .velocity = -0xc80}, .rngSeed = {.startVal = 0xc80, .velocity = 0x1900}}}},
    {.flags = 0x1b,
	 .initOffset = 1,
	 .InitTypes = {.AxisInit = {.baseValue = {.startVal = -0x190, .velocity = -0x4b0}, .rngSeed = {.startVal = 0xc80, .velocity = 0xc80}}}},
    {.flags = 3, .initOffset = 5, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x1000, .velocity = -0x80}}}},
    {.flags = 9, .initOffset = 4, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 1}, .rngSeed = {.startVal = 0x1000}}}},
    {.flags = 5, .initOffset = 7, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {.flags = 5, .initOffset = 8, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {.flags = 5, .initOffset = 9, .InitTypes = {.AxisInit = {.baseValue = {.startVal = 0x8000, .accel = -0x100}}}},
    {0},
};
static s16 ah_maskAudioTargetVolume[4] CTR_PSX_MATCH_SECTION(".data.ah_maskAudioTargetVolume") = {0x0, 0x28, 0xFF};
static SVec3 ah_eyePos CTR_PSX_MATCH_SECTION(".data.ah_eyePos") = {0x6d, 0x84, 0x85};
static SVec3 ah_lookAtPos CTR_PSX_MATCH_SECTION(".data.ah_lookAtPos") = {-0x2E5, -0x12D, -0xF1};
s16 ah_maskHintID CTR_PSX_MATCH_SECTION(".data.ah_maskHintID") = 0;
int ah_maskAngle CTR_PSX_MATCH_SECTION(".data.ah_maskAngle") = 0;
SVec3 ah_maskCamPosStart CTR_PSX_MATCH_SECTION(".data.ah_maskCamPosStart") = {0};
SVec3 ah_maskCamRotStart CTR_PSX_MATCH_SECTION(".data.ah_maskCamRotStart") = {0};
s16 ah_maskWarppadDelayFrames CTR_PSX_MATCH_SECTION(".data.ah_maskWarppadDelayFrames") = 0;
s16 ah_maskWarppadBoolInterrupt CTR_PSX_MATCH_SECTION(".data.ah_maskWarppadBoolInterrupt") = 0;
u8 ah_audioBackup[4] CTR_PSX_MATCH_SECTION(".data.ah_audioBackup") = {0};
s32 ah_maskSpawnFrame CTR_PSX_MATCH_SECTION(".data.ah_maskSpawnFrame") = 0;

#include <ctr_gte_transfer.h>

void AH_MaskHint_Start(s16 hintId, b16 bool_interruptWarppad)
{
	struct AdvProgress *adv;
	int bitIndex;
	struct Driver *d;
	int offsetSlot;
	const SVec3 *offset;
	s16 i;
	// copy parameters
	boolDraw3D_AdvMask = 1;
	ah_maskWarppadBoolInterrupt = bool_interruptWarppad;
	ah_maskHintID = hintId;

	d = GAME_TRACKER->drivers[0];
	d->funcPtrs[DRIVER_FUNC_INIT] = VehPhysProc_FreezeEndEvent_Init;

	adv = &advProgress;
	bitIndex = (int)hintId + ADV_REWARD_FIRST_HINT;
	UNLOCK_ADV_BIT(adv->rewards, bitIndex);

	// If this is "welcome to adventure arena"
	if (hintId == ADV_MASK_HINT_ID_WELCOME_TO_ARENA)
	{
		// "Using a Warppad" and "Map Information"
		UNLOCK_ADV_BIT(adv->rewards, ADV_REWARD_HINT_USING_WARP_PAD);
		UNLOCK_ADV_BIT(adv->rewards, ADV_REWARD_HINT_MAP_INFORMATION);
	}

	// If Aku / Uka model pointer is nullptr
	if (AH_HINT_MODEL == NULL)
	{
		s32 pack = LOAD_GetAdvPackIndex();
		LOAD_TalkingMask(pack, !(s16)VehPickupItem_MaskBoolGoodGuy(d));

		// 3.0s to spawn mask
		ah_maskSpawnFrame = AH_MASKHINT_LONG_SPAWN_FRAMES;
	}

	// if model is not nullptr
	else
	{
		// 0.667s to spawn mask
		ah_maskSpawnFrame = AH_MASKHINT_SHORT_SPAWN_FRAMES;
	}

	offsetSlot = bool_interruptWarppad & AH_MASKHINT_OFFSET_WARPPAD_INTERRUPT;

	offset = &ah_maskHintPositions[offsetSlot];
	ah_maskOffsetPos.x = offset->x;
	ah_maskOffsetPos.y = offset->y;
	ah_maskOffsetPos.z = offset->z;
	offset = &ah_maskHintRotations[offsetSlot];
	ah_maskOffsetRot.x = offset->x;
	ah_maskOffsetRot.y = offset->y;
	ah_maskOffsetRot.z = offset->z;

	{
		for (i = 0; i < 3; i++)
		{
			// 4 bytes for 4 volumes
			ah_audioBackup[i] = howl_VolumeGet(i);
		}
	}

	return;
}

b32 AH_MaskHint_boolCanSpawn(void)
{
	// 0 - aku is gone,
	// 1 - aku is speaking

	// return 0, if aku is speaking -- can't spawn
	// return 1, if aku is gone -- can spawn

	return AkuAkuHintState == 0;
}

void AH_MaskHint_SetAnim(int scale)
{
	SVec3 posEnd;
	SVec3 rotEnd;
	SVec3 posCurr;
	SVec3 rotCurr;
	Vec3 posEndInt;
	int rot;
	s32 radius;
	s32 frameCurrent;
	s32 frameSpawn;
	int angle;
	int sin;
	int cos;
	struct GameTracker *gGT = GAME_TRACKER;
	const MATRIX *cameraMatrix = &gGT->pushBuffer[0].matrix_Camera;

	CTR_GteSetRotMatrix(cameraMatrix);
	CTR_GteSetTransMatrix(cameraMatrix);
	MTC2((u16)ah_maskOffsetPos.x | ((u32)ah_maskOffsetPos.y << 16), 0);
	MTC2((u16)ah_maskOffsetPos.z, 1);
	CTR_GteLoadDelay();
	gte_rt();
	{
		s32 mac;
		CTR_GteReadDataDelayed(posEndInt.x, 25);
		CTR_GteReadDataDelayed(posEndInt.y, 26);
		mac = MFC2_S(27);
		posEndInt.z = mac;
	}

	posEnd.x = posEndInt.x;
	posEnd.y = posEndInt.y;
	posEnd.z = posEndInt.z;


	rotEnd.x = gGT->pushBuffer[0].rot.x - ah_maskOffsetRot.x;
	rotEnd.y = gGT->pushBuffer[0].rot.y + ah_maskOffsetRot.y;
	rotEnd.z = gGT->pushBuffer[0].rot.z - ah_maskOffsetRot.z;


	CAM_ProcessTransition(&posCurr, &rotCurr, &ah_maskCamPosStart, &ah_maskCamRotStart, &posEnd, &rotEnd, scale);

	frameCurrent = ah_maskFrameCurr;
	frameSpawn = ah_maskSpawnFrame;
	if (frameSpawn - AH_MASKHINT_SPAWN_RING_FRAMES < frameCurrent)
	{
		rot = ((frameSpawn - frameCurrent) * AH_MASKHINT_FULL_BLEND) / AH_MASKHINT_SPAWN_RING_FRAMES;
	}
	else
	{
		rot = AH_MASKHINT_FULL_BLEND;
	}

	angle = CTR_MipsSll(scale, 15) >> 12;
	{
		const struct TrigTable *table = g_trigApprox;
		sin = CTR_ReadU32AlignedLE(&table[angle & 0x3ff]);
	}
	ah_maskAngle = angle;
	if (angle & 0x400)
	{
		cos = (s16)sin;
		sin >>= 16;
		if (angle & 0x800)
			sin = -sin;
		else
			cos = -cos;
	}
	else
	{
		cos = sin >> 16;
		sin = (s32)((u32)sin << 16);
		sin >>= 16;
		if (angle & 0x800)
		{
			cos = -cos;
			sin = -sin;
		}
	}
	radius = (rot * AH_MASKHINT_SPAWN_SPIRAL_RADIUS) >> 0xc;
	rotCurr.y += ah_maskAngle;
	posCurr.x += (s16)((sin * radius) >> 0xc);
	posCurr.z += (s16)((cos * radius) >> 0xc);
	ConvertRotToMatrix(&instMaskHints3D->matrix, &rotCurr);

	((struct MaskHint *)instMaskHints3D->thread->object)->scale = scale * 4 - 1;

	angle = ((s16)frameCounter + GAME_TRACKER->timer) * 0x20;
	{
		const struct TrigTable *table = g_trigApprox;
		sin = CTR_ReadU32AlignedLE(&table[angle & 0x3ff]);
	}
	// NOTE(aalhendi): Keep sign extension in each branch; factoring it out
	// changes GCC 2.8.1's reuse of the mask pointer across this calculation.
	if (!(angle & 0x400))
	{
		sin = (s32)((u32)sin << 16);
		sin >>= 16;
	}
	else
	{
		sin >>= 16;
	}
	if (angle & 0x800)
		sin = -sin;
	posCurr.y += (s16)((CTR_MipsSll(sin, 4) >> 12) * scale >> 12);

	{
		struct Instance *mhInst = instMaskHints3D;
		mhInst->matrix.t[0] = posCurr.x;
		mhInst->matrix.t[1] = posCurr.y;
		mhInst->matrix.t[2] = posCurr.z;
	}
}

void AH_MaskHint_SpawnParticles(s16 numParticles, struct ParticleEmitter *emSet, int maskAnim)

{
	struct Particle *particle;
	struct Instance *maskInst;
	s16 i;
	s32 scale;
	s32 velocity;

	maskAnim = maskAnim + AH_MASKHINT_FULL_BLEND;
	if (maskAnim > 0x3fff)
	{
		maskAnim = 0x3fff;
	}

	for (i = 0; i < numParticles; i++)
	{
		particle = Particle_Init(0, GAME_TRACKER->iconGroup[0x10], emSet);
		if (particle == NULL)
		{
			continue;
		}

		scale = particle->axis[5].startVal * maskAnim;
		velocity = particle->axis[5].velocity * maskAnim;
		maskInst = instMaskHints3D;
		particle->axis[0].startVal += maskInst->matrix.t[0] * 0x100;
		particle->axis[1].startVal += maskInst->matrix.t[1] * 0x100;
		particle->axis[2].startVal += maskInst->matrix.t[2] * 0x100;
		particle->axis[5].startVal = scale >> 0xc;
		particle->axis[5].velocity = velocity >> 0xc;
		particle->otIndexOffset -= 5;
	}

	return;
}

void AH_MaskHint_LerpVol(int blend)
{
	int diff;
	int volume;
	s32 backup;

	{
		s16 i;
		for (i = 0; i < 3; i++)
		{
			backup = ah_audioBackup[i];

			diff = ah_maskAudioTargetVolume[i] - backup;
			volume = backup + ((diff * blend) >> 12);

			// restore backups of Volume settings,
			// that were originally saved in AH_MaskHint_Start
			howl_VolumeSet(i, volume & 0xFF);
		}
	}
}

static inline b32 AH_MaskHint_IsListed(void)
{
	s16 i;
	b32 found = 0;
	for (i = 0; ah_hintMenuLngIndex[i] >= 0; i++)
	{
		if (ah_maskHintID == (ah_hintMenuLngIndex[i] - AH_HINTMENU_HINT_LNG_FIRST) / 2)
		{
			found = 1;
			break;
		}
	}
	return found;
}

static inline s32 AH_MaskHint_DrawPromptText(void)
{
	char **message;
	if ((s16)VehPickupItem_MaskBoolGoodGuy(GAME_TRACKER->drivers[0]))
		message = &lngStrings[LNG_AKU_HINT_REPEAT_INSTRUCTIONS];
	else
		message = &lngStrings[LNG_TO_HEAR_THIS_HINT_AGAIN_PRESS_THE_START];
	return DecalFont_DrawMultiLine(*message, 0x100, 0xb4, 400, FONT_SMALL, (s16)(JUSTIFY_CENTER | ORANGE));
}

#if defined(CTR_NATIVE)
// NOTE(aalhendi): Native submits the prompt before DrawOTag; state and audio
// progression still run later through AH_MaskHint_Update.
static void AH_MaskHint_DrawRepeatPrompt(void)
{
	RECT r;
	s32 height;
	if (AkuAkuHintState != AH_MASKHINT_STATE_REPEAT_PROMPT || !AH_MaskHint_IsListed())
		return;
	height = AH_MaskHint_DrawPromptText();
	r.x = -10;
	r.w = 0x214;
	r.y = 0xb0;
	r.h = height + 8;
	RECTMENU_DrawInnerRect(&r, 4, GAME_TRACKER->backBuffer->otMem.uiOT);
}
#endif

void AH_MaskHint_Update(void)
{
	struct Driver *d = GAME_TRACKER->drivers[0];
	struct CameraDC *cdc = &GAME_TRACKER->cameraDC[0];

	// NOTE(aalhendi): These states are mutually exclusive. The camera work,
	// extracted rotation and prompt rectangle reuse the same stack workspace.
	union
	{
		struct CameraScratchWork camera;
		struct
		{
			SVECTOR matrixRot;
			RECT r;
		} ui;
	} work;
	SVec3 pos;
	SVec3 rot;
	switch ((s16)(AkuAkuHintState - 1))
	{
		s32 timer4096;
	case 0:
		if (XA_State != 0)
		{
			return;
		}

		AkuAkuHintState++;
		break;

	case 1:
	{
		s32 absSpeedApprox = d->speedApprox;
		if (absSpeedApprox < 0)
		{
			absSpeedApprox = -absSpeedApprox;
		}
		if (absSpeedApprox > AH_MASKHINT_MAX_START_SPEED)
		{
			return;
		}

		if ((ah_maskWarppadBoolInterrupt & 1) == 0)
		{
			struct GameTracker *gGT = GAME_TRACKER;
			SVec3 *dst;
			dst = &gGT->cameraDC[0].driverOffset_CamEyePos;
			dst->x = ah_eyePos.x;
			dst->y = ah_eyePos.y;
			dst->z = ah_eyePos.z;
			dst = &gGT->cameraDC[0].driverOffset_CamLookAtPos;
			dst->x = ah_lookAtPos.x;
			dst->y = ah_lookAtPos.y;
			dst->z = ah_lookAtPos.z;
			gGT->cameraDC[0].flags |= 8;

			// NOTE(aalhendi): Retail passes a stack work buffer here, not 0x1f800108.
			CAM_FollowDriver_AngleAxis(&gGT->cameraDC[0], gGT->drivers[0], CameraScratchWork_AsAngleAxis(&work.camera), &pos, &rot);
			CAM_SetDesiredPosRot(&GAME_TRACKER->cameraDC[0], &pos, &rot);
		}

		ah_maskWarppadDelayFrames = AH_MASKHINT_CAMERA_DELAY_FRAMES;

		AkuAkuHintState++;
	}
	break;

	case 2:
	{
		if (((ah_maskWarppadBoolInterrupt & 1) == 0) && ((cdc->flags & CAMERA_FLAG_TRANSITION_HOLD) == 0) &&
		    (ah_maskSpawnFrame != AH_MASKHINT_SHORT_SPAWN_FRAMES))
		{
			return;
		}

		instMaskHints3D = VehTalkMask_Init();


		CTR_MatrixToRot(&work.ui.matrixRot, &d->instSelf->matrix, 0x11);

		// NOTE(aalhendi): Camera pitch and yaw use the opposite matrix axes.
		ah_maskCamRotStart.x = work.ui.matrixRot.vy & 0xfff;
		ah_maskCamRotStart.y = work.ui.matrixRot.vx & 0xfff;
		ah_maskCamRotStart.z = work.ui.matrixRot.vz & 0xfff;

		ah_maskCamPosStart.x = d->instSelf->matrix.t[0];
		ah_maskCamPosStart.y = d->instSelf->matrix.t[1];
		ah_maskCamPosStart.z = d->instSelf->matrix.t[2];

		((struct MaskHint *)instMaskHints3D->thread->object)->scale = 0;

		AH_MaskHint_SetAnim(0);

		ah_maskFrameCurr = 0;

		AkuAkuHintState++;
		break;
	}
	case 3:
	{
		s32 *frame = &ah_maskFrameCurr;

		// first frame "whoosh" sound
		if ((*frame) == 0)
		{
			OtherFX_Play_LowLevel(AH_MASKHINT_SFX_SPAWN, 1, HOWL_SFX_DEFAULT_FLAGS);
		}

		// if 3-second spawn, play more sounds
		if (ah_maskSpawnFrame == AH_MASKHINT_LONG_SPAWN_FRAMES)
		{
			if ((*frame) == 10)
			{
				OtherFX_Play_LowLevel(AH_MASKHINT_SFX_SPAWN, 0, 0xd78a80);
			}
			else if ((*frame) == 20)
			{
				OtherFX_Play_LowLevel(AH_MASKHINT_SFX_SPAWN, 1, 0xaf9480);
			}
			else if ((*frame) == 25)
			{
				OtherFX_Play_LowLevel(AH_MASKHINT_SFX_SPAWN, 0, 0x879e80);
			}
			else if ((*frame) == 30)
			{
				OtherFX_Play_LowLevel(AH_MASKHINT_SFX_SPAWN, 1, 0x5fa880);
			}
		}

		timer4096 = CTR_MipsSll(ah_maskFrameCurr, 12) / ah_maskSpawnFrame;

		AH_MaskHint_SetAnim(timer4096);

		AH_MaskHint_SpawnParticles(AH_MASKHINT_SPAWN_PARTICLES, &ah_emSet_maskSpawn[0], CTR_MipsSll(ah_maskFrameCurr, 12) / ah_maskSpawnFrame);

		if (AH_HINT_MODEL != 0 && ah_maskFrameCurr >= ah_maskSpawnFrame &&
		    ((cdc->flags & CAMERA_FLAG_TRANSITION_HOLD) != 0 || (ah_maskWarppadBoolInterrupt & 1)))
		{
			AH_MaskHint_LerpVol(AH_MASKHINT_FULL_BLEND);
			AH_MaskHint_SpawnParticles(AH_MASKHINT_LEAVE_PARTICLES, &ah_emSet_maskLeave[0], AH_MASKHINT_FULL_BLEND);
			VehTalkMask_PlayXA(instMaskHints3D, ah_maskHintID);
			if ((GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) && ah_maskHintID != ADV_MASK_HINT_ID_WELCOME_TO_ARENA &&
			    ah_maskHintID != ADV_MASK_HINT_ID_MAP_INFORMATION)
				GAME_TRACKER->hudFlags |= HUD_FLAG_HIDE_ADVENTURE_MAP;
			AkuAkuHintState++;
			break;
		}
		if (ah_maskFrameCurr < ah_maskSpawnFrame)
			ah_maskFrameCurr++;
		AH_MaskHint_LerpVol(CTR_MipsSll(ah_maskFrameCurr, 12) / ah_maskSpawnFrame);
		break;
	}
	case 4:
	{
		b32 delayComplete;
		// NOTE(aalhendi): Native draws only this shared prompt earlier from
		// AH_Map_Main so synchronous DrawOTag sees it; the rest of this state
		// remains retail-timed here.
#if !defined(CTR_NATIVE)
		{
			b32 found = AH_MaskHint_IsListed();
			// NOTE(aalhendi): Keep the search result separate from its loop flag.
			CTR_PSX_KEEP_VALUE_RELAXED(found);
			if (found)
			{
				s32 height = AH_MaskHint_DrawPromptText();
				work.ui.r.x = -10;
				work.ui.r.w = 0x214;
				work.ui.r.y = 0xb0;
				work.ui.r.h = height + 8;
				RECTMENU_DrawInnerRect(&work.ui.r, 4, GAME_TRACKER->backBuffer->otMem.uiOT);
			}
		}
#endif

		AH_MaskHint_SetAnim(AH_MASKHINT_FULL_BLEND);

		delayComplete = ah_maskWarppadDelayFrames == 0;
		if (!delayComplete)
		{
			ah_maskWarppadDelayFrames--;
			delayComplete = ah_maskWarppadDelayFrames == 0;
		}

		if ((delayComplete && ((s16)VehTalkMask_boolNoXA() || ((g_gamepadsPtr->gamepad[0].buttonsTapped & BTN_TRIANGLE) != 0))) &&
		    (AkuAkuHintState++,

		     // If you're in Adventure Arena
		     ((GAME_TRACKER->gameMode1 & ADVENTURE_ARENA) != 0)))
		{
			// show map again
			GAME_TRACKER->hudFlags &= ~HUD_FLAG_HIDE_ADVENTURE_MAP;
		}
	}
	break;

	case 5:

		AH_MaskHint_SpawnParticles(AH_MASKHINT_VANISH_PARTICLES, &ah_emSet_maskLeave[0], AH_MASKHINT_FULL_BLEND);

		// vanish sound
		OtherFX_Play(AH_MASKHINT_SFX_VANISH, 1);

		VehTalkMask_End();

		if ((ah_maskWarppadBoolInterrupt & 1) == 0)
		{
			// transition back to player
			cdc->flags |= CAMERA_FLAG_TRANSITION_BACK;
		}

		AkuAkuHintState++;
		break;

	case 6:

		AH_MaskHint_LerpVol(AH_MASKHINT_FULL_BLEND - GAME_TRACKER->cameraDC[0].transitionBlend);

		if (((cdc->flags & CAMERA_FLAG_TRANSITION_AWAY) == 0) || ((ah_maskWarppadBoolInterrupt & 1) != 0))
		{
			AH_MaskHint_SetAnim(0);
			AH_MaskHint_LerpVol(0);

			{
				s32 delay = 0;
				if ((ah_maskWarppadBoolInterrupt & 1) != 0)
					delay = AH_MASKHINT_INTERRUPT_DONE_DELAY_FRAMES;
				ah_maskWarppadDelayFrames = delay;
			}

			AkuAkuHintState++;
		}
		break;

	case 7:

		AH_MaskHint_LerpVol(0);

		ah_maskWarppadDelayFrames--;

		if (ah_maskWarppadDelayFrames < 1)
		{
			RECTMENU_ClearInput();

			AkuAkuHintState = 0;
			boolDraw3D_AdvMask = 0;

			GAME_TRACKER->gameMode2 &= ~(VEH_FREEZE_DOOR);
			d->funcPtrs[DRIVER_FUNC_INIT] = VehPhysProc_Driving_Init;
		}

		break;
	}
}

#ifdef CTR_NATIVE
static const struct NativeOverlayVar s_ovr232MutableVars[] = {
    {&ah_menuTokenRelic, (uint32_t)sizeof(ah_menuTokenRelic), NATIVE_OVERLAY_FOURCC('A', 'H', 'T', 'M'), 0},
    {&ah_warpNearestLevelID, (uint32_t)sizeof(ah_warpNearestLevelID), 0u, 0},
    {&ah_menuHintMenu, (uint32_t)sizeof(ah_menuHintMenu), NATIVE_OVERLAY_FOURCC('A', 'H', 'H', 'M'), 0},
    {&ah_maskCooldown, (uint32_t)sizeof(ah_maskCooldown), 0u, 1},
    {&ah_maskOffsetPos, (uint32_t)sizeof(ah_maskOffsetPos), 0u, 0},
    {&ah_maskOffsetRot, (uint32_t)sizeof(ah_maskOffsetRot), 0u, 0},
    {&ah_maskFrameCurr, (uint32_t)sizeof(ah_maskFrameCurr), 0u, 1},
    {&ah_pausePageDir, (uint32_t)sizeof(ah_pausePageDir), 0u, 1},
    {&ah_pausePageTimer, (uint32_t)sizeof(ah_pausePageTimer), 0u, 1},
    {&ah_pausePagePrev, (uint32_t)sizeof(ah_pausePagePrev), 0u, 1},
    {&ah_pausePageCurr, (uint32_t)sizeof(ah_pausePageCurr), 0u, 1},
    {&ah_pausePageDir_dup, (uint32_t)sizeof(ah_pausePageDir_dup), 0u, 1},
    {&ah_maskHintID, (uint32_t)sizeof(ah_maskHintID), 0u, 1},
    {&ah_maskAngle, (uint32_t)sizeof(ah_maskAngle), 0u, 1},
    {&ah_maskCamPosStart, (uint32_t)sizeof(ah_maskCamPosStart), 0u, 1},
    {&ah_maskCamRotStart, (uint32_t)sizeof(ah_maskCamRotStart), 0u, 1},
    {&ah_maskWarppadDelayFrames, (uint32_t)sizeof(ah_maskWarppadDelayFrames), 0u, 1},
    {&ah_maskWarppadBoolInterrupt, (uint32_t)sizeof(ah_maskWarppadBoolInterrupt), 0u, 1},
    {&ah_ptrPauseObject, (uint32_t)sizeof(ah_ptrPauseObject), 0u, 1},
    {&ah_pauseObject, (uint32_t)sizeof(ah_pauseObject), NATIVE_OVERLAY_FOURCC('A', 'H', 'P', 'O'), 1},
    {&ah_hintMenu_boolViewHint, (uint32_t)sizeof(ah_hintMenu_boolViewHint), 0u, 1},
    {&ah_hintMenu_scrollIndex, (uint32_t)sizeof(ah_hintMenu_scrollIndex), 0u, 1},
    {ah_audioBackup, (uint32_t)sizeof(ah_audioBackup), 0u, 1},
    {&ah_maskSpawnFrame, (uint32_t)sizeof(ah_maskSpawnFrame), 0u, 1},
    {&ah_mapPriorityArrowDrawn, (uint32_t)sizeof(ah_mapPriorityArrowDrawn), 0u, 1},
};

static struct NativeOverlayState s_ovr232State = {
    s_ovr232MutableVars, (uint32_t)(sizeof(s_ovr232MutableVars) / sizeof(s_ovr232MutableVars[0])), NULL, 0, 0,
};

const struct NativeOverlayVar *OVR232_GetMutableVars(uint32_t *outCount)
{
	*outCount = s_ovr232State.count;
	return s_ovr232State.vars;
}

void OVR232_ResetRuntimeState(void)
{
	NativeOverlay_ResetState(&s_ovr232State);
}

void OVR232_InitData(void)
{
	OVR232_ResetRuntimeState();
}
#endif
