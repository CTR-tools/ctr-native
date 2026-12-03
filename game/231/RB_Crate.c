#include "RB_Pickup.h"

char rb_crateExplosionName[28] = "explosion1";

void RB_CrateAny_ThTick_Explode(struct Thread *t)
{
	// The break-up visual has its own instance and thread, separate from the solid crate.
	struct Instance *crateExplodeInst = t->inst;

	for (;;)
	{
		if ((crateExplodeInst->animFrame + 1) < INSTANCE_GetNumAnimFrames(crateExplodeInst, 0))
		{
			crateExplodeInst->animFrame++;
		}
		else
		{
			t->flags |= THREAD_FLAG_DEAD;
			INSTANCE_Death(crateExplodeInst);
		}

		ThTick_FastRET(t);
		// NOTE(aalhendi): Native ticks return as callbacks; retail resumes after the yield.
		return;
	}
}

void RB_CrateAny_ThTick_Grow(struct Thread *t)
{
	struct Instance *crateInst;
	struct Crate *crateObj;
	int modelID;

	crateObj = (struct Crate *)t->object;
	crateInst = t->inst;
	for (;;)
	{
		modelID = crateInst->model->id;

		if ((modelID == STATIC_TIME_CRATE_01) || (modelID == STATIC_TIME_CRATE_02) || (modelID == STATIC_TIME_CRATE_03))
		{
			crateInst->thread = 0;
			t->flags |= THREAD_FLAG_DEAD;
		}

		// if cooldown is not done (about a second long)
		if (crateObj->cooldown != 0)
		{
			// if cooldown not paused,
			// (no driver or mine, sitting in the way)
			if (crateObj->boolPauseCooldown == 0)
			{
				// reduce cooldown
				crateObj->cooldown = (u32)crateObj->cooldown - 1;
			}
		}
		else if (crateInst->scale.x < 0x1000)
		{
			crateInst->scale.x += 0x100;
			crateInst->scale.y += 0x100;
			crateInst->scale.z += 0x100;
		}
		else
		{
			crateInst->scale.x = 0x1000;
			crateInst->scale.y = 0x1000;
			crateInst->scale.z = 0x1000;

			// kill thread
			crateInst->thread = 0;
			crateInst->animFrame++;
			t->flags |= THREAD_FLAG_DEAD;
		}

		ThTick_FastRET(t);
		// NOTE(aalhendi): Native ticks return as callbacks; retail resumes after the yield.
		return;
	}
}
