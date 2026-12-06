#include <common.h>

char s_ghost1[8] CTR_PSX_MATCH_SECTION(".data.s_ghost1") = "ghost1";
char s_ghost0[8] CTR_PSX_MATCH_SECTION(".data.s_ghost0") = "ghost0";
b16 boolGhostTooBigToSave CTR_PSX_MATCH_SECTION(".sbss.boolGhostTooBigToSave") = 0;
s16 ghostOverflowTextTimer CTR_PSX_MATCH_SECTION(".sbss.ghostOverflowTextTimer") = 0;
struct GhostHeader *ptrGhostTapePlaying CTR_PSX_MATCH_SECTION(".sbss.ptrGhostTapePlaying") = 0;
b16 boolCanSaveGhost CTR_PSX_MATCH_SECTION(".sbss.boolCanSaveGhost") = 0;
struct GhostRecording GhostRecording CTR_PSX_MATCH_SECTION(".bss.GhostRecording") = {0};

void GhostTape_Start(void)
{
	struct GhostRecording *recording = &GhostRecording;
	s16 characterID;
	// NOTE(aalhendi): These bindings retain retail's short-lived lookup registers.
	register s16 *characters CTR_PSX_REGISTER("v1");
	struct GhostHeader *gh = recording->ptrGhost;
	struct GameTracker *gGT = GAME_TRACKER;
	register struct Driver *d CTR_PSX_REGISTER("a2");

#if defined(CTR_NATIVE)
	// NOTE(aalhendi): A failed player birth must not enable a recording whose
	// first sample would dereference a missing thread, driver or instance.
	if (gh == NULL || gGT->threadBuckets[PLAYER].thread == NULL || gGT->threadBuckets[PLAYER].thread->object == NULL ||
	    ((struct Driver *)gGT->threadBuckets[PLAYER].thread->object)->instSelf == NULL)
	{
		boolCanSaveGhost = 0;
		return;
	}
#endif
	d = gGT->threadBuckets[PLAYER].thread->object;
	gh->levelID = gGT->levelID;
	// The header version is serialized as two little-endian bytes.
	((s8 *)&gh->version)[0] = GHOST_TAPE_VERSION_RETAIL;
	((s8 *)&gh->version)[1] = -1;
	characters = GAME_CHARACTER_IDS;
	characterID = characters[d->driverID];
	boolGhostTooBigToSave = 0;
	ghostOverflowTextTimer = 0;
	boolCanSaveGhost = 1;
	gh->characterID = characterID;
	recording->frameCount = 0;
	recording->sampleCount = 0;
	recording->animFrame = -1;
	recording->animIndex = -1;
	recording->lastPositionPacketTimeMS = 0;
	recording->timeElapsedInRace = 0;
	recording->lastSampledPositionX = 0;
	recording->lastSampledPositionY = 0;
	recording->lastSampledPositionZ = 0;
	recording->instanceFlags = 0;
	recording->turboPadBoostCooldownFrames = 0;
	recording->ptrCurrOffset = recording->ptrStartOffset;
}


void GhostTape_End(void)
{
	struct Driver *d;
	struct GhostHeader *gh;

	// Overflowed or inactive recordings have no final packet to write.
	if (boolCanSaveGhost == 0)
	{
		return;
	}

	d = GAME_TRACKER->threadBuckets[PLAYER].thread->object;
	// Write the last chunk of ghost data
	GhostTape_WriteMoves(1);

	gh = GhostRecording.ptrGhost;
	gh->size = (u16)(u32)GhostRecording.ptrCurrOffset - (u16)(u32)GhostRecording.ptrStartOffset;
	gh->ySpeed = d->ySpeed;
	gh->speedApprox = d->speedApprox;
	gh->timeElapsedInRace = GAME_TRACKER->drivers[0]->timeElapsedInRace;
	boolCanSaveGhost = 0;
}


void GhostTape_WriteMoves(s16 raceFinished)
{
	s16 velocity[3];
	s16 position[3];
	struct Driver *driver;
	struct Instance *inst;
	s32 timeSincePositionPacket;

	if (raceFinished == 0)
	{
		struct GameTracker *gGT;
		u32 gameMode;
		if (boolCanSaveGhost == 0)
		{
			return;
		}
		gGT = GAME_TRACKER;
		gameMode = gGT->gameMode1;
		if (gameMode & GAME_MODE_GHOST_RECORD_BLOCK_MASK)
		{
			return;
		}
		if (gGT->trafficLightsTimer > 0)
		{
			return;
		}
		if (gameMode & END_OF_RACE)
		{
			GhostTape_End();
			return;
		}
	}
	if (GhostRecording.turboPadBoostCooldownFrames != 0)
	{
		GhostRecording.turboPadBoostCooldownFrames--;
	}
	if (raceFinished || !(GhostRecording.frameCount & GHOST_RECORD_INTERVAL_MASK_8))
	{
		driver = GAME_TRACKER->threadBuckets[PLAYER].thread->object;
		inst = driver->instSelf;
		position[0] = inst->matrix.t[0] >> GHOST_RECORD_POSITION_SHIFT;
		position[1] = inst->matrix.t[1] >> GHOST_RECORD_POSITION_SHIFT;
		position[2] = inst->matrix.t[2] >> GHOST_RECORD_POSITION_SHIFT;
		velocity[0] = position[0] - GhostRecording.lastSampledPositionX;
		velocity[1] = position[1] - GhostRecording.lastSampledPositionY;
		velocity[2] = position[2] - GhostRecording.lastSampledPositionZ;
		timeSincePositionPacket = GhostRecording.timeElapsedInRace - GhostRecording.lastPositionPacketTimeMS;

		if (GhostRecording.animFrame != inst->animFrame || GhostRecording.animIndex != inst->animIndex)
		{
			char *writeCursor;
			*GhostRecording.ptrCurrOffset++ = GHOST_OP_ANIMATION;
			writeCursor = GhostRecording.ptrCurrOffset;
			writeCursor[1] = (GhostRecording.animFrame = inst->animFrame);
			writeCursor[0] = (GhostRecording.animIndex = inst->animIndex);
			GhostRecording.ptrCurrOffset += GHOST_SIZE_ANIMATION - 1;
		}
		if ((inst->flags & GHOST_RECORD_INSTANCE_SPLIT_FLAG) != (GhostRecording.instanceFlags & GHOST_RECORD_INSTANCE_SPLIT_FLAG))
		{
			*GhostRecording.ptrCurrOffset++ = GHOST_OP_INSTANCE;
			*GhostRecording.ptrCurrOffset++ = (inst->flags >> GHOST_RECORD_INSTANCE_SPLIT_SHIFT) & 1;
		}

		// A full position anchors each group; small deltas fill its intermediate frames.
		if (raceFinished || !(GhostRecording.sampleCount & GHOST_RECORD_INTERVAL_MASK_32) || velocity[0] >= GHOST_RECORD_VELOCITY_MAX ||
		    velocity[0] <= GHOST_RECORD_VELOCITY_MIN_EXCLUSIVE || velocity[1] >= GHOST_RECORD_VELOCITY_MAX ||
		    velocity[1] <= GHOST_RECORD_VELOCITY_MIN_EXCLUSIVE || velocity[2] >= GHOST_RECORD_VELOCITY_MAX ||
		    velocity[2] <= GHOST_RECORD_VELOCITY_MIN_EXCLUSIVE || timeSincePositionPacket >= GHOST_RECORD_TIME_DELTA_MAX_EXCLUSIVE)
		{
			char *writeCursor;
			*GhostRecording.ptrCurrOffset++ = GHOST_OP_POSITION;
			writeCursor = GhostRecording.ptrCurrOffset;
			writeCursor[0] = (u16)position[0] >> 8;
			writeCursor[1] = ((u8 *)&position[0])[0];
			writeCursor[2] = (u16)position[1] >> 8;
			writeCursor[3] = ((u8 *)&position[1])[0];
			writeCursor[4] = (u16)position[2] >> 8;
			writeCursor[5] = ((u8 *)&position[2])[0];
			writeCursor[8] = (u16)driver->rotCurr.y >> GHOST_RECORD_ROTATION_SHIFT;
			writeCursor[9] = (u16)driver->rotCurr.z >> GHOST_RECORD_ROTATION_SHIFT;
			writeCursor[6] = timeSincePositionPacket >> 8;
			writeCursor[7] = timeSincePositionPacket;
			GhostRecording.lastPositionPacketTimeMS = GhostRecording.timeElapsedInRace;
			GhostRecording.ptrCurrOffset += GHOST_SIZE_POSITION - 1;
		}
		else if (velocity[0] == 0 && velocity[1] == 0 && velocity[2] == 0)
		{
			*GhostRecording.ptrCurrOffset++ = GHOST_OP_IDLE;
		}
		else
		{
			char *writeCursor;
			// Velocity packets have no opcode; -128..-124 are reserved above.
			writeCursor = GhostRecording.ptrCurrOffset;
			writeCursor[0] = ((u8 *)&velocity[0])[0];
			writeCursor[1] = ((u8 *)&velocity[1])[0];
			writeCursor[2] = ((u8 *)&velocity[2])[0];
			writeCursor[3] = (u16)driver->rotCurr.y >> GHOST_RECORD_ROTATION_SHIFT;
			writeCursor[4] = (u16)driver->rotCurr.z >> GHOST_RECORD_ROTATION_SHIFT;
			GhostRecording.ptrCurrOffset += GHOST_SIZE_VELOCITY;
		}
		GhostRecording.lastSampledPositionX = position[0];
		GhostRecording.lastSampledPositionY = position[1];
		GhostRecording.lastSampledPositionZ = position[2];
		GhostRecording.instanceFlags = inst->flags;
		if ((u32)GhostRecording.ptrEndOffset < (u32)GhostRecording.ptrCurrOffset + GHOST_RECORD_BUFFER_END_GUARD)
		{
			boolCanSaveGhost = 0;
			if (!(GAME_TRACKER->gameMode1 & END_OF_RACE))
			{
				boolGhostTooBigToSave = 1;
				ghostOverflowTextTimer = GHOST_RECORD_OVERFLOW_TEXT_FRAMES;
			}
		}
		GhostRecording.sampleCount++;
	}
	GhostRecording.frameCount++;
	GhostRecording.timeElapsedInRace += GAME_TRACKER->elapsedTimeMS;
}


void GhostTape_WriteBoosts(s32 addReserve, u32 type, s32 speedCap)
{
	char *writeCursor;

	if (boolCanSaveGhost == 0)
	{
		return;
	}

	if ((type & TURBO_PAD) != 0)
	{
		if (GhostRecording.turboPadBoostCooldownFrames != 0)
		{
			return;
		}
		GhostRecording.turboPadBoostCooldownFrames = GHOST_RECORD_BOOST_COOLDOWN_FRAMES;
	}

	// Boost payload: big-endian reserves, boost type, big-endian speed cap.
	*GhostRecording.ptrCurrOffset++ = GHOST_OP_BOOST;
	writeCursor = GhostRecording.ptrCurrOffset;

	writeCursor[0] = (char)(addReserve >> 8);
	writeCursor[1] = (char)addReserve;

	writeCursor[2] = type;

	writeCursor[3] = (char)(speedCap >> 8);
	writeCursor[4] = (char)speedCap;

	GhostRecording.ptrCurrOffset += GHOST_SIZE_BOOST - 1;
}


void GhostTape_Destroy(void)
{
	if (ptrGhostTapePlaying != 0)
	{
		MEMPACK_ClearHighMem();
		ptrGhostTapePlaying = 0;
	}
}
