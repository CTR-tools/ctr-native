#include <common.h>

// Tilt Panic drags karts to one side and rolls their camera to match, swaying slowly
// from side to side.
enum
{
	CHAOS_TILT_PANIC_SWAY_PERIOD_MS = 8000,
	// Fade at both ends of the activation.
	CHAOS_TILT_PANIC_RAMP_MS = 2000,
	// Sideways velocity at full tilt.
	CHAOS_TILT_PANIC_PUSH_SPEED = 0xc00,
	// Twenty-eight degrees.
	CHAOS_TILT_PANIC_ROLL = 0x13e,
};

static const struct ChaosActivation *Chaos_FindTiltPanic(const struct Driver *driver)
{
	if (!Chaos_IsRunning(sdata->gGT))
	{
		return NULL;
	}
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		const struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
		for (int i = 0; i < pool->numActive; i++)
		{
			if (pool->active[i].effect == CHAOS_EFFECT_TILT_PANIC && Chaos_ActivationTargetsDriver(CHAOS_EFFECT_TILT_PANIC, player, driver))
			{
				return &pool->active[i];
			}
		}
	}
	return NULL;
}

// Signed fraction of FP(1.0): positive leans to the kart's right.
static int Chaos_TiltPanicAmount(const struct Driver *driver)
{
	const struct ChaosActivation *entry = driver != NULL && (driver->actionsFlagSet & ACTION_BOT) == 0 ? Chaos_FindTiltPanic(driver) : NULL;
	if (entry == NULL)
	{
		return 0;
	}
	s32 ramp = entry->elapsedMS < entry->remainingMS ? entry->elapsedMS : entry->remainingMS;
	if (ramp > CHAOS_TILT_PANIC_RAMP_MS)
	{
		ramp = CHAOS_TILT_PANIC_RAMP_MS;
	}
	const u32 angle = (entry->elapsedMS % CHAOS_TILT_PANIC_SWAY_PERIOD_MS) * ANG_TWO_PI / CHAOS_TILT_PANIC_SWAY_PERIOD_MS;
	return MATH_Sin(angle) * ramp / CHAOS_TILT_PANIC_RAMP_MS;
}

static Vec3 Chaos_TiltPanicRight(const struct Driver *driver)
{
	return (Vec3){-MATH_Sin(driver->angle + ANG_TWO_PI / 4), 0, MATH_Sin(driver->angle)};
}

static int Chaos_TiltPanicPush(const struct Driver *driver)
{
	const bool held = driver != NULL && (driver->kartState == KS_MASK_GRABBED || driver->kartState == KS_ENGINE_REVVING ||
	                                     driver->kartState == KS_WARP_PAD || driver->kartState == KS_FREEZE);
	return held ? 0 : Chaos_TiltPanicAmount(driver) * CHAOS_TILT_PANIC_PUSH_SPEED / FP(1.0);
}

void Chaos_PushDriver(struct Driver *driver)
{
	const int push = Chaos_TiltPanicPush(driver);
	if (push == 0)
	{
		return;
	}
	const Vec3 right = Chaos_TiltPanicRight(driver);
	driver->velocity.x += right.x * push / FP(1.0);
	driver->velocity.z += right.z * push / FP(1.0);
}

// The next frame derives the kart's speed from its velocity, so the push must not
// stay in it. Only what collision left of the push is taken back.
void Chaos_ReleaseDriver(struct Driver *driver)
{
	const int push = Chaos_TiltPanicPush(driver);
	if (push == 0)
	{
		return;
	}
	const Vec3 right = Chaos_TiltPanicRight(driver);
	int remaining = (int)(((s64)driver->velocity.x * right.x + (s64)driver->velocity.z * right.z) / FP(1.0));
	if (push > 0)
	{
		remaining = remaining < 0 ? 0 : remaining > push ? push : remaining;
	}
	else
	{
		remaining = remaining > 0 ? 0 : remaining < push ? push : remaining;
	}
	driver->velocity.x -= right.x * remaining / FP(1.0);
	driver->velocity.z -= right.z * remaining / FP(1.0);
}

// Added on top of the retail camera, which rewrites its roll every frame except
// during a mask grab. There it eases the previous roll out, so adding more would
// pile up.
void Chaos_ApplyTiltPanicRoll(struct CameraDC *camera)
{
	const struct Driver *driver = camera->driverToFollow;
	const int amount = Chaos_TiltPanicAmount(driver);
	if (amount != 0 && driver->kartState != KS_MASK_GRABBED)
	{
		// A positive camera roll raises the right side of the horizon.
		camera->pushBuffer->rot.z -= (s16)(amount * CHAOS_TILT_PANIC_ROLL / FP(1.0));
	}
}
