#include <common.h>
#include "RB_ChaosVacuum.h"
#include "RB_ChaosGhost.h"

enum
{
	CHAOS_VACUUM_RADIUS = 0x300,
	// Faster than a kart, so a pulled pickup always catches up.
	CHAOS_VACUUM_STEP = 0x80,
};

static bool Chaos_IsCrate(int modelID)
{
	return modelID == PU_FRUIT_CRATE || modelID == PU_RANDOM_CRATE || modelID == STATIC_TIME_CRATE_01 || modelID == STATIC_TIME_CRATE_02 ||
	       modelID == STATIC_TIME_CRATE_03;
}

static bool Chaos_IsVacuumablePickup(const struct Instance *instance)
{
	const int modelID = instance->model->id;
	if (Chaos_IsCrate(modelID))
	{
		// Broken and regrowing crates cannot be hit.
		return instance->scale.x == 0x1000;
	}
	// Collected pickups shrink to nothing.
	return instance->scale.x != 0 &&
	       (modelID == PU_WUMPA_FRUIT || modelID == STATIC_CRYSTAL || modelID == STATIC_C || modelID == STATIC_T || modelID == STATIC_R);
}

// The nearest affected kart within reach, or NULL.
static struct Driver *Chaos_VacuumDriver(const struct GameTracker *gGT, const struct Instance *object)
{
	struct Driver *nearest = NULL;
	int nearestSquared = CHAOS_VACUUM_RADIUS * CHAOS_VACUUM_RADIUS;
	for (int player = 0; player < gGT->numPlyrCurrGame; player++)
	{
		struct Driver *driver = gGT->drivers[player];
		if (driver == NULL || Chaos_IsGhost(driver) || !Chaos_IsActiveForDriver(CHAOS_EFFECT_VACUUM_CLEANER, driver) ||
		    // Hard Crates would leave a pulled crate stuck on the kart.
		    (Chaos_IsCrate(object->model->id) && Chaos_IsActiveForDriver(CHAOS_EFFECT_UNBREAKABLE, driver)))
		{
			continue;
		}
		const int dx = driver->instSelf->matrix.t[0] - object->matrix.t[0];
		const int dy = driver->instSelf->matrix.t[1] - object->matrix.t[1];
		const int dz = driver->instSelf->matrix.t[2] - object->matrix.t[2];
		if (abs(dx) >= CHAOS_VACUUM_RADIUS || abs(dy) >= CHAOS_VACUUM_RADIUS || abs(dz) >= CHAOS_VACUUM_RADIUS)
		{
			continue;
		}
		const int squared = dx * dx + dy * dy + dz * dz;
		if (squared < nearestSquared)
		{
			nearest = driver;
			nearestSquared = squared;
		}
	}
	return nearest;
}

static int Chaos_VacuumStep(int from, int to)
{
	const int distance = to - from;
	if (abs(distance) <= CHAOS_VACUUM_STEP)
	{
		return to;
	}
	return from + (distance > 0 ? CHAOS_VACUUM_STEP : -CHAOS_VACUUM_STEP);
}

static bool Chaos_PullObject(struct Instance *object, const struct Driver *driver)
{
	bool arrived = true;
	for (int axis = 0; axis < 3; axis++)
	{
		const int target = driver->instSelf->matrix.t[axis];
		object->matrix.t[axis] = Chaos_VacuumStep(object->matrix.t[axis], target);
		arrived = arrived && object->matrix.t[axis] == target;
	}
	return arrived;
}

static void Chaos_CollectPickup(struct Instance *pickup, struct Driver *driver)
{
	const struct MetaDataMODEL *meta = COLL_LevModelMeta(pickup->model->id);
	if (meta != NULL && meta->LInC != NULL)
	{
		// The retail callbacks award the pickup and only read the collector's model.
		struct ScratchpadStruct collision = {0};
		collision.Input1.modelID = DYNAMIC_PLAYER;
		meta->LInC(pickup, driver->instSelf->thread, &collision);
	}
}

// Level objects belong where their hitbox is; crates also regrow there.
static void Chaos_ReturnPickup(struct Instance *pickup, const struct InstDef *placement)
{
	if (pickup->matrix.t[0] == placement->pos.x && pickup->matrix.t[2] == placement->pos.z)
	{
		return;
	}
	pickup->matrix.t[0] = placement->pos.x;
	pickup->matrix.t[1] = placement->pos.y;
	pickup->matrix.t[2] = placement->pos.z;
}

static void Chaos_VacuumPickups(const struct GameTracker *gGT)
{
	const struct Level *level = gGT->level1;
	if (level == NULL)
	{
		return;
	}
	for (int i = 0; i < (int)level->numInstances; i++)
	{
		const struct InstDef *placement = &level->ptrInstDefs[i];
		struct Instance *pickup = placement->ptrInstance;
		// Modes hide their unused objects from collision.
		if (pickup == NULL || (pickup->flags & DRAW_COLLISION_MASK) == 0 || !Chaos_IsVacuumablePickup(pickup))
		{
			continue;
		}
		struct Driver *driver = Chaos_VacuumDriver(gGT, pickup);
		if (driver == NULL)
		{
			Chaos_ReturnPickup(pickup, placement);
		}
		else if (Chaos_PullObject(pickup, driver))
		{
			Chaos_CollectPickup(pickup, driver);
			Chaos_ReturnPickup(pickup, placement);
		}
	}
}

// Beakers, TNT and Nitro at rest hit karts by themselves once they are pulled.
// Thrown ones and TNT riding a head run other ticks.
static void Chaos_VacuumMines(const struct GameTracker *gGT)
{
	for (struct Thread *thread = gGT->threadBuckets[MINE].thread; thread != NULL; thread = thread->siblingThread)
	{
		struct Instance *mine = thread->inst;
		if (thread->funcThTick != RB_GenericMine_ThTick || (thread->flags & THREAD_FLAG_DEAD) != 0 || mine->scale.x == 0 ||
		    (mine->instDef != NULL && (mine->flags & DRAW_COLLISION_MASK) == 0))
		{
			continue;
		}
		const struct Driver *driver = Chaos_VacuumDriver(gGT, mine);
		if (driver != NULL)
		{
			Chaos_PullObject(mine, driver);
			// A resting mine is held at this height.
			struct MineWeapon *weapon = thread->object;
			weapon->stopFallAtY = mine->matrix.t[1];
		}
	}
}

void Chaos_UpdateVacuum(struct GameTracker *gGT)
{
	Chaos_VacuumPickups(gGT);
	Chaos_VacuumMines(gGT);
}
