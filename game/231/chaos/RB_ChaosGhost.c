#include <common.h>
#include "RB_ChaosGhost.h"

enum
{
	CHAOS_GHOST_ALPHA = 0xa00,
	// How far a ghost must be from karts and objects before turning solid.
	CHAOS_GHOST_CLEARANCE = 0x90
};

bool Chaos_IsGhost(const struct Driver *driver)
{
	return driver != NULL && (driver->actionsFlagSet & ACTION_BOT) == 0 && driver->driverID < CHAOS_MAX_HUMAN_PLAYERS &&
	       sdata->chaosRuntime.ghost[driver->driverID];
}

bool Chaos_IsUntargetable(const struct Driver *driver)
{
	return Chaos_IsGhost(driver);
}

// Level objects have hitboxes; a ghost still collides with the track.
u32 Chaos_PlayerSearchFlags(const struct Driver *driver, u32 flags)
{
	return Chaos_IsGhost(driver) ? flags & ~COLL_SEARCH_TEST_INSTANCES : flags;
}

static bool Chaos_IsGhostThread(const struct Thread *thread)
{
	return thread != NULL && thread->modelIndex == DYNAMIC_PLAYER && Chaos_IsGhost(thread->object);
}

bool Chaos_IgnoresContact(const struct Thread *source, const struct Thread *target)
{
	return Chaos_IsGhostThread(target) || (Chaos_IsFrozenWorldThread(source) && !Chaos_IsTimeStopImmune(target));
}

bool Chaos_InterceptDriverDamage(struct Driver *victim, int damage, struct Driver *attacker, int reason)
{
	return Chaos_IsGhost(victim) || Chaos_DeferDriverDamage(victim, damage, attacker, reason);
}

static bool Chaos_GhostOverlapsInstance(const struct Instance *kart, const struct Instance *other)
{
	if (other == NULL || other == kart || other->scale.x == 0)
	{
		return false;
	}
	int squared = 0;
	for (int axis = 0; axis < 3; axis++)
	{
		const int distance = other->matrix.t[axis] - kart->matrix.t[axis];
		if (abs(distance) >= CHAOS_GHOST_CLEARANCE)
		{
			return false;
		}
		squared += distance * distance;
	}
	return squared < CHAOS_GHOST_CLEARANCE * CHAOS_GHOST_CLEARANCE;
}

static bool Chaos_IsGhostInsideSomething(const struct GameTracker *gGT, const struct Driver *ghost)
{
	const struct Instance *kart = ghost->instSelf;
	for (int i = 0; i < (int)len(gGT->drivers); i++)
	{
		if (gGT->drivers[i] != NULL && Chaos_GhostOverlapsInstance(kart, gGT->drivers[i]->instSelf))
		{
			return true;
		}
	}
	for (const struct Thread *mine = gGT->threadBuckets[MINE].thread; mine != NULL; mine = mine->siblingThread)
	{
		if ((mine->flags & THREAD_FLAG_DEAD) == 0 && Chaos_GhostOverlapsInstance(kart, mine->inst))
		{
			return true;
		}
	}
	const struct Level *level = gGT->level1;
	for (int i = 0; level != NULL && i < (int)level->numInstances; i++)
	{
		const struct Instance *object = level->ptrInstDefs[i].ptrInstance;
		if (object != NULL && (object->flags & DRAW_COLLISION_MASK) != 0 && Chaos_GhostOverlapsInstance(kart, object))
		{
			return true;
		}
	}
	return false;
}

// A TNT already riding the driver vanishes without exploding.
static void Chaos_DropRidingTnt(struct Driver *driver)
{
	struct Instance *tnt = driver->instTntRecv;
	if (tnt == NULL)
	{
		return;
	}
	tnt->scale.x = tnt->scale.y = tnt->scale.z = 0;
	tnt->flags |= HIDE_MODEL;
	tnt->thread->flags |= THREAD_FLAG_DEAD;
	driver->instTntRecv = NULL;
}

// The retail flag covers kart and thread searches. Retail toggles it too, so a
// ghost sets it every frame.
static void Chaos_SetGhostCollision(struct Driver *driver, bool ghost)
{
	struct Thread *thread = driver->instSelf->thread;
	if (thread == NULL)
	{
		return;
	}
	if (ghost)
	{
		thread->flags |= THREAD_FLAG_DISABLE_COLLISION;
	}
	else if (driver->kartState != KS_MASK_GRABBED)
	{
		thread->flags &= ~THREAD_FLAG_DISABLE_COLLISION;
	}
}

// Invisibility shares the ghost drawing flag and restores its own backup.
static void Chaos_SetGhostLook(struct Driver *driver, bool ghost)
{
	struct Instance *kart = driver->instSelf;
	if (driver->invisibleTimer != 0)
	{
		if (!ghost)
		{
			driver->instFlagsBackup &= ~GHOST_DRAW_TRANSPARENT;
		}
		return;
	}
	if (ghost)
	{
		kart->flags = (kart->flags & ~DRAW_TRANSPARENT) | GHOST_DRAW_TRANSPARENT;
		kart->alphaScale = CHAOS_GHOST_ALPHA;
	}
	else
	{
		kart->flags &= ~GHOST_DRAW_TRANSPARENT;
		kart->alphaScale = 0;
	}
}

void Chaos_EndGhost(struct Driver *driver)
{
	if (!Chaos_IsGhost(driver) || driver->instSelf == NULL)
	{
		return;
	}
	sdata->chaosRuntime.ghost[driver->driverID] = false;
	Chaos_SetGhostCollision(driver, false);
	Chaos_SetGhostLook(driver, false);
}

void Chaos_UpdateGhosts(struct GameTracker *gGT)
{
	for (int player = 0; player < gGT->numPlyrCurrGame && player < CHAOS_MAX_HUMAN_PLAYERS; player++)
	{
		struct Driver *driver = gGT->drivers[player];
		if (driver == NULL || driver->instSelf == NULL)
		{
			continue;
		}
		bool *ghost = &sdata->chaosRuntime.ghost[player];
		if (Chaos_IsActiveForDriver(CHAOS_EFFECT_GHOSTING, driver))
		{
			*ghost = true;
			Chaos_DropRidingTnt(driver);
			Chaos_SetGhostCollision(driver, true);
			Chaos_SetGhostLook(driver, true);
		}
		else if (*ghost && !Chaos_IsGhostInsideSomething(gGT, driver))
		{
			Chaos_EndGhost(driver);
		}
	}
}
