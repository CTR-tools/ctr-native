#include <common.h>

// Nitro-Fueled doubles a kart's collision size, but not its looks or pickup reach.
enum
{
	CHAOS_NITRO_SIZE = 2,
	// Speed into a wall below this still slides along it.
	CHAOS_NITRO_STOP_APPROACH = 0x400,
};

static bool Chaos_IsNitroFueled(const struct Driver *driver)
{
	return driver != NULL && Chaos_IsActiveForDriver(CHAOS_EFFECT_NITRO_FUELED, driver);
}

int Chaos_CollisionRadius(const struct Driver *driver, int radius)
{
	return Chaos_IsNitroFueled(driver) ? radius * CHAOS_NITRO_SIZE : radius;
}

u32 Chaos_SquaredHitRadius(const struct Thread *thread, u32 radius)
{
	const bool player = thread != NULL && thread->modelIndex == DYNAMIC_PLAYER;
	return player && Chaos_IsNitroFueled(thread->object) ? radius * CHAOS_NITRO_SIZE * CHAOS_NITRO_SIZE : radius;
}

s16 Chaos_PlayerSweepRadius(const struct Driver *driver, s16 radius)
{
	const bool nitro = Chaos_IsNitroFueled(driver);
	// Remembered for the touch hitboxes this sweep is about to test.
	sdata->chaosRuntime.touchRadius = nitro ? radius : 0;
	return (s16)Chaos_CollisionRadius(driver, radius);
}

s32 Chaos_HitboxSweepRadius(const struct ScratchpadStruct *sps, bool touch)
{
	const s16 touchRadius = sdata->chaosRuntime.touchRadius;
	return touch && touchRadius != 0 && sps->Input1.modelID == DYNAMIC_PLAYER ? touchRadius : sps->Input1.hitRadius;
}

void Chaos_StopAtWall(const struct Driver *driver, const struct ScratchpadStruct *sps, SVec3 normal, Vec3 *velocity)
{
	const bool wall = sps->boolDidTouchHitbox != 0 ||
	                  (sps->boolDidTouchQuadblock != 0 && (sps->hit.ptrQuadblock->quadFlags & QUADBLOCK_FLAG_GROUND) == 0);
	if (!wall || !Chaos_IsNitroFueled(driver))
	{
		return;
	}
	const s64 approach = ((s64)velocity->x * normal.x + (s64)velocity->z * normal.z) >> 12;
	if (approach < -CHAOS_NITRO_STOP_APPROACH)
	{
		velocity->x = 0;
		velocity->z = 0;
	}
}
