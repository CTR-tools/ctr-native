#include <common.h>


struct Instance *LinkedCollide_Radius(struct Instance *objInst, struct Thread *_objTh, struct Thread *thBucket, u32 hitRadius)
{
	(void)_objTh;
	u32 diff_z, diff_x;
	s32 diff_y;
	u32 diff_dist;
	struct Instance *thInst;

	// if thread valid, loop through every thread in the linked list until there are no more threads
	while (thBucket != 0)
	{
		if (Chaos_IgnoresContact(_objTh, thBucket))
		{
			thBucket = thBucket->siblingThread;
			continue;
		}
		thInst = thBucket->inst;
		const u32 reach = Chaos_SquaredHitRadius(thBucket, hitRadius);

		// get difference in X, Y, and Z, from both instances
		diff_x = (u32)thInst->matrix.t[0] - (u32)objInst->matrix.t[0];
		diff_y = (s32)((u32)thInst->matrix.t[1] - (u32)objInst->matrix.t[1]);
		diff_z = (u32)thInst->matrix.t[2] - (u32)objInst->matrix.t[2];

		diff_dist = diff_x * diff_x + diff_z * diff_z;

		// Minecart
		if (objInst->model->id == DYNAMIC_MINE_CART)
		{
			// Cylinder collision
			if ((diff_dist < reach) && (-0x20 < diff_y))
			{
				return thInst;
			}
		}

		// Spherical collision for everything else
		else if (diff_dist + (u32)diff_y * (u32)diff_y < reach)
		{
			return thInst;
		}

		// next thread in the list (thread bucket)
		thBucket = thBucket->siblingThread;
	}
	// no collision
	return 0;
}


struct Instance *LinkedCollide_Hitbox_Desc(struct HitboxDesc *objBoxDesc)
{
	return LinkedCollide_Hitbox(objBoxDesc->inst, objBoxDesc->thread, objBoxDesc->bucket, objBoxDesc->bbox);
}


struct Instance *LinkedCollide_Hitbox(struct Instance *objInst, struct Thread *_objTh, struct Thread *thBucket, struct BoundingBox bbox)
{
	struct Instance *thInst;
	int diff_y;
	MATRIX thInstMatrix;
	SVECTOR thInstPos;
	VECTOR outVec;
	s32 flags[2];

	(void)_objTh;

	// Loop over thBucket Linked List
	for (; thBucket != 0; thBucket = thBucket->siblingThread)
	{
		if (Chaos_IgnoresContact(_objTh, thBucket))
		{
			continue;
		}
		thInst = thBucket->inst;

		thInstPos.vx = thInst->matrix.t[0];
		thInstPos.vy = thInst->matrix.t[1];
		thInstPos.vz = thInst->matrix.t[2];

		diff_y = thInst->matrix.t[1] - objInst->matrix.t[1];

		MATH_HitboxMatrix(&thInstMatrix, &objInst->matrix);

		SetRotMatrix(&thInstMatrix);
		SetTransMatrix(&thInstMatrix);

		RotTrans(&thInstPos, &outVec, flags);

		if ((bbox.min.x < outVec.vx) && (outVec.vx < bbox.max.x) && (bbox.min.z < outVec.vz) && (outVec.vz < bbox.max.z) && (bbox.min.y <= diff_y) &&
		    (diff_y < bbox.max.y))
		{
			return thInst; // collision thread instance
		}
	}
	return 0;
}
