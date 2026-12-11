#include <common.h>

// Wrong Kart Game: the drift charges by itself and boosts on release.
enum
{
	CHAOS_DRIFT_LEVELS = 3,
	CHAOS_DRIFT_FIRE_LEVEL_STEP = 0x40,
	// The boost sound, quieter than a real boost and higher at every level.
	CHAOS_DRIFT_LEVEL_SFX = 0xd,
	CHAOS_DRIFT_LEVEL_VOLUME = 0x80,
	// A color channel of this value keeps the smoke's own brightness.
	CHAOS_DRIFT_SMOKE_NEUTRAL = 0x80,
};

static const s16 s_chaosDriftLevelMS[CHAOS_DRIFT_LEVELS] = {1000, 2000, 3500};
static const u8 s_chaosDriftLevelPitch[CHAOS_DRIFT_LEVELS] = {0x6c, 0x80, 0x94};

static bool Chaos_UsesAutoDrift(const struct Driver *driver)
{
	return driver->driverID < CHAOS_MAX_HUMAN_PLAYERS && Chaos_IsActiveForDriver(CHAOS_EFFECT_WRONG_KART_GAME, driver);
}

static int Chaos_DriftLevel(int chargeMS)
{
	int level = 0;
	while (level < CHAOS_DRIFT_LEVELS && chargeMS >= s_chaosDriftLevelMS[level])
	{
		level++;
	}
	return level;
}

bool Chaos_ChargeDrift(struct Driver *driver)
{
	if (!Chaos_UsesAutoDrift(driver))
	{
		return false;
	}
	s16 *charge = &sdata->chaosRuntime.driftChargeMS[driver->driverID];
	// Every drift starts without successful boosts, which marks a new charge.
	if (driver->KartStates.Drifting.numBoostsSuccess == 0)
	{
		driver->KartStates.Drifting.numBoostsSuccess = 1;
		*charge = 0;
	}
	// The retail meter stays empty, and a long drift does not spin out.
	driver->turbo_MeterRoomLeft = 0;
	driver->KartStates.Drifting.numFramesDrifting = 0;

	const int previous = Chaos_DriftLevel(*charge);
	const int full = s_chaosDriftLevelMS[CHAOS_DRIFT_LEVELS - 1];
	const int next = *charge + sdata->gGT->elapsedTimeMS;
	*charge = (s16)(next < full ? next : full);
	const int level = Chaos_DriftLevel(*charge);
	if (level > previous)
	{
		const u32 echo = (driver->actionsFlagSet & ACTION_ENGINE_ECHO) != 0;
		OtherFX_Play_LowLevel(CHAOS_DRIFT_LEVEL_SFX, 1,
		                      HowlSfx_Pack(HOWL_SFX_LR_CENTER, s_chaosDriftLevelPitch[level - 1], CHAOS_DRIFT_LEVEL_VOLUME, echo));
	}
	return true;
}

void Chaos_ReleaseDrift(struct Driver *driver, u32 buttonsHeld)
{
	if (!Chaos_UsesAutoDrift(driver))
	{
		return;
	}
	s16 *charge = &sdata->chaosRuntime.driftChargeMS[driver->driverID];
	const int level = Chaos_DriftLevel(*charge);
	*charge = 0;
	// A drift that ends against a wall, braking or too slow loses its charge.
	const bool released = (buttonsHeld & driver->buttonUsedToStartDrift) == 0 &&
	    (driver->actionsFlagSet & (ACTION_DRIVING_AGAINST_WALL | ACTION_ACCEL_PREVENTION | ACTION_BRAKE_WITH_ACCEL)) == 0;
	if (level == 0 || !released)
	{
		return;
	}
	const int reserves = level * (driver->const_turboFullBarReserveGain << 5);
	VehFire_Increment(driver, reserves, POWER_SLIDE_HANG_TIME, (level - 1) * CHAOS_DRIFT_FIRE_LEVEL_STEP);
}

// The smoke takes the color of the level already earned: blue, orange, purple.
void Chaos_TintDriftSmoke(const struct Driver *driver, struct Particle *particle)
{
	static const Color colors[CHAOS_DRIFT_LEVELS] = {
		{.g = 0x60, .b = 0xff},
		{.r = 0xff, .g = 0x80},
		{.r = 0xb0, .b = 0xff},
	};
	if (!Chaos_UsesAutoDrift(driver) || driver->kartState != KS_DRIFTING)
	{
		return;
	}
	const int level = Chaos_DriftLevel(sdata->chaosRuntime.driftChargeMS[driver->driverID]);
	if (level == 0)
	{
		return;
	}
	const u8 channels[3] = {colors[level - 1].r, colors[level - 1].g, colors[level - 1].b};
	const struct ParticleAxis gray = particle->axis[PARTICLE_AXIS_COLOR_R];
	for (int channel = 0; channel < 3; channel++)
	{
		struct ParticleAxis *axis = &particle->axis[PARTICLE_AXIS_COLOR_R + channel];
		axis->startVal = gray.startVal * channels[channel] / CHAOS_DRIFT_SMOKE_NEUTRAL;
		axis->velocity = (s16)(gray.velocity * channels[channel] / CHAOS_DRIFT_SMOKE_NEUTRAL);
		axis->accel = (s16)(gray.accel * channels[channel] / CHAOS_DRIFT_SMOKE_NEUTRAL);
	}
	// Exhaust has no icon animation, which shares these flag bits.
	particle->flagsAxis |= PARTICLE_AXIS_FLAG_COLOR_G | PARTICLE_AXIS_FLAG_COLOR_B;
	particle->flagsSetColor |= PARTICLE_SET_COLOR_FLAG_GREEN | PARTICLE_SET_COLOR_FLAG_BLUE;
}
