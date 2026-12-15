#include <common.h>
#include <platform.h>
#include <platform/native_external_file.h>
#include <platform/native_replay_scheduler.h>
#include <platform/native_tick_trace.h>
#include <stdio.h>
#include <string.h>

static FILE *s_tickTrace;
static struct GamepadSystem s_tickPads;
static int s_tickStartVBlank;
static u32 s_tickStartRandom;

bool NativeTickTrace_Open(int argc, char **argv)
{
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--tick-trace") == 0)
		{
			s_tickTrace = i + 1 < argc ? NativeExternalFile_CreateExclusive(argv[i + 1]) : NULL;
			if (!s_tickTrace)
			{
				Platform_Log("--tick-trace requires a new output file\n");
				return false;
			}
			break;
		}
	}
	return true;
}

void NativeTickTrace_Close(void)
{
	if (s_tickTrace)
	{
		if (fclose(s_tickTrace) != 0)
		{
			Platform_Log("Failed to flush tick trace\n");
		}
		s_tickTrace = NULL;
	}
}

void NativeTickTrace_Begin(const struct GamepadSystem *pads)
{
	if (s_tickTrace)
	{
		// VBlank polling can replace this input before the frame ends.
		s_tickPads = *pads;
		s_tickStartVBlank = Platform_GetVBlankCount();
		s_tickStartRandom = sdata->randomNumber;
	}
}

// Emit only named scalar values. Never compare raw resident memory.
#define TRACE_FIELD(owner, field) fprintf(s_tickTrace, " " #field "=%u", (unsigned)(owner)->field)

static void NativeTickTrace_Drivers(const struct GameTracker *game, enum THREAD_BUCKET bucket)
{
	for (const struct Thread *t = game->threadBuckets[bucket].thread; t; t = t->siblingThread)
	{
		// The box cutscene also uses the ghost bucket.
		if (!t->object || (bucket == GHOST && t->funcThTick != GhostReplay_ThTick))
		{
			continue;
		}
		const struct Driver *d = t->object;
		fprintf(s_tickTrace, " bucket=%d", bucket);
		TRACE_FIELD(d, driverID);
		TRACE_FIELD(d, kartState);
		TRACE_FIELD(d, posCurr.x);
		TRACE_FIELD(d, posCurr.y);
		TRACE_FIELD(d, posCurr.z);
		TRACE_FIELD(d, velocity.x);
		TRACE_FIELD(d, velocity.y);
		TRACE_FIELD(d, velocity.z);
		TRACE_FIELD(d, angle);
		TRACE_FIELD(d, speedApprox);
		TRACE_FIELD(d, reserves);
		TRACE_FIELD(d, actionsFlagSet);
		TRACE_FIELD(d, heldItemID);
		TRACE_FIELD(d, numHeldItems);
		TRACE_FIELD(d, numWumpas);
		TRACE_FIELD(d, lapIndex);
		TRACE_FIELD(d, lapTime);
		TRACE_FIELD(d, timeElapsedInRace);
		TRACE_FIELD(d, distanceDriven);
		if (bucket == ROBOT)
		{
			TRACE_FIELD(d, botData.botPath);
			TRACE_FIELD(d, botData.botAccel);
			TRACE_FIELD(d, botData.aiDamageState);
		}
		if (bucket == GHOST)
		{
			TRACE_FIELD(d, ghostID);
			TRACE_FIELD(d, ghostBoolStarted);
		}
	}
}

void NativeTickTrace_End(const struct NativeReplaySchedulerFrameInfo *frame, const struct GameTracker *game)
{
	if (!s_tickTrace)
	{
		return;
	}
	fprintf(s_tickTrace, "startVBlank=%d endVBlank=%d", s_tickStartVBlank, Platform_GetVBlankCount());
	fprintf(s_tickTrace, " startRandom=%u", (unsigned)s_tickStartRandom);
	TRACE_FIELD(frame, frameCounter);
	TRACE_FIELD(frame, mainGameState);
	TRACE_FIELD(frame, loadingStage);
	TRACE_FIELD(frame, levelID);
	TRACE_FIELD(game, gameMode1);
	TRACE_FIELD(game, gameMode2);
	TRACE_FIELD(game, numPlyrCurrGame);
	TRACE_FIELD(frame, timer);
	TRACE_FIELD(frame, elapsedTimeMS);
	TRACE_FIELD(frame, elapsedEventTime);
	TRACE_FIELD(frame, msInThisLEV);
	TRACE_FIELD(frame, mixRandomNumber);
	TRACE_FIELD(frame, audioRNG);
	TRACE_FIELD(frame, deadcoed0);
	TRACE_FIELD(frame, deadcoed1);
	TRACE_FIELD(frame, advRng0);
	TRACE_FIELD(frame, advRng1);
	for (size_t i = 0; i < sizeof(s_tickPads.gamepad) / sizeof(s_tickPads.gamepad[0]); i++)
	{
		const struct GamepadBuffer *pad = &s_tickPads.gamepad[i];
		fprintf(s_tickTrace, " pad=%u", (unsigned)i);
		TRACE_FIELD(pad, buttonsHeldCurrFrame);
		TRACE_FIELD(pad, buttonsTapped);
		TRACE_FIELD(pad, buttonsReleased);
		TRACE_FIELD(pad, stickLX);
		TRACE_FIELD(pad, stickLY);
		TRACE_FIELD(pad, stickRX);
		TRACE_FIELD(pad, stickRY);
	}
	for (int i = 0; i < ADV_PROGRESS_WORD_COUNT; i++)
	{
		fprintf(s_tickTrace, " reward%d=%u", i, (unsigned)sdata->advProgress.rewards[i]);
	}
	// Loading can replace the thread pools between frames.
	if (frame->loadingStage == LOAD_IDLE)
	{
		NativeTickTrace_Drivers(game, PLAYER);
		NativeTickTrace_Drivers(game, ROBOT);
		NativeTickTrace_Drivers(game, GHOST);
		for (int bucket = STATIC; bucket < NUM_BUCKETS; bucket++)
		{
			for (const struct Thread *t = game->threadBuckets[bucket].thread; t; t = t->siblingThread)
			{
				fprintf(s_tickTrace, " objectBucket=%d", bucket);
				TRACE_FIELD(t, timesDestroyed);
				TRACE_FIELD(t, flags);
			}
		}
	}
	if (fputc('\n', s_tickTrace) == EOF || ferror(s_tickTrace))
	{
		Platform_Log("Tick trace write failed\n");
		NativeTickTrace_Close();
	}
}

#undef TRACE_FIELD
