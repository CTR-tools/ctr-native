#pragma once

#include <common.h>
#include "../MAIN/PresentationPhase.h"
#include "RenderRotation.h"

static inline bool RenderPose_IsTurboFrame(const struct Instance *inst)
{
	return inst->model && inst->model->id >= STATIC_TURBO_EFFECT && inst->model->id <= STATIC_TURBO_EFFECT7;
}

// Value data only. Resolve the frame against the LOD chosen for each view.
struct RenderPose
{
	MATRIX matrix;
	SVec3 scale;
	s16 translationFraction[3];
	u16 animFrame;
	s16 animPhase;
	s16 vertSplit;
	u8 animIndex;
	bool loopToStart;
	bool uiProjection;
	u32 flags;
};

struct RenderPoseFrames
{
	struct ModelFrame *current;
	struct ModelFrame *next;
	int deltaArray;
	int lastTick;
	u16 vertexBlend;
};

static inline struct RenderPose RenderPose_Capture(const struct Instance *inst)
{
	return (struct RenderPose){
		.matrix = inst->matrix,
		.scale = inst->scale,
		.animFrame = (u16)inst->animFrame,
		.vertSplit = inst->vertSplit,
		.animIndex = inst->animIndex,
		.flags = inst->flags,
	};
}

static inline int RenderPose_Lerp(int from, int to, int phase)
{
	return from + ((s64)to - from) * phase / FP_ONE;
}

// Only pair consecutive samples of the same instance.
static inline struct RenderPose RenderPose_Sample(const struct GameTracker *game, const struct RenderPose *from,
                                                  const struct RenderPose *to, int phase)
{
	if (!from || from->uiProjection != to->uiProjection || ((from->flags ^ to->flags) & SCREENSPACE_INSTANCE))
	{
		return *to;
	}
	const bool screen = to->uiProjection || (to->flags & SCREENSPACE_INSTANCE) != 0;
	if (screen && ((from->flags ^ to->flags) & (HIDE_MODEL | PUSHBUFFER_EXISTS)))
	{
		return *to;
	}
	if (!screen || (game->gameMode1 & LOADING))
	{
		phase = PresentationPhase_Bounded(game, phase);
	}
	if (phase >= FP_ONE)
	{
		return *to;
	}
	struct RenderPose result = *from;
	// Visibility and draw modes belong to this tick, even at phase zero.
	result.flags = to->flags;
	if (phase > 0)
	{
		int step = to->animFrame - from->animFrame;
		if (from->animIndex == to->animIndex && (step == 1 || step == -1))
		{
			result.animPhase = step * phase;
		}
		else if (from->animIndex == to->animIndex && to->animFrame == 0 && from->animFrame > 1 &&
		         (from->flags & (ANIM_LOOP | ANIM_STOP_AT_END)) == ANIM_LOOP)
		{
			result.loopToStart = true;
			result.animPhase = phase;
		}
		RenderRotation_Sample(&result.matrix, &from->matrix, &to->matrix, phase);
		for (int axis = 0; axis < 3; axis++)
		{
			s64 offset = ((s64)to->matrix.t[axis] - from->matrix.t[axis]) * phase;
			result.matrix.t[axis] = from->matrix.t[axis] + offset / FP_ONE;
			result.translationFraction[axis] = offset % FP_ONE;
		}
		result.scale.x = RenderPose_Lerp(from->scale.x, to->scale.x, phase);
		result.scale.y = RenderPose_Lerp(from->scale.y, to->scale.y, phase);
		result.scale.z = RenderPose_Lerp(from->scale.z, to->scale.z, phase);
	}
	return result;
}

enum
{
	RENDER_POSE_HALF_STEPS = 0x8000,
	RENDER_POSE_COUNT_MASK = RENDER_POSE_HALF_STEPS - 1,
};

static inline struct RenderPoseFrames RenderPose_Resolve(const struct RenderPose *pose, const struct ModelHeader *header)
{
	struct RenderPoseFrames frames = {.lastTick = -1};
	if (!header->ptrAnimations)
	{
		frames.current = header->ptrFrameData;
		frames.deltaArray = header->unk3;
		return frames;
	}
	if (pose->animIndex >= header->numAnimations)
	{
		return frames;
	}
	struct ModelAnim *anim = header->ptrAnimations[pose->animIndex];
	if (!anim || !(anim->numFrames & RENDER_POSE_COUNT_MASK))
	{
		return frames;
	}

	frames.deltaArray = (int)anim->ptrDeltaArray;
	frames.lastTick = (anim->numFrames & RENDER_POSE_COUNT_MASK) - 1;
	const bool halfSteps = (anim->numFrames & RENDER_POSE_HALF_STEPS) != 0;
	int tick = pose->animFrame;
	int time = tick * FP_ONE;
	if (tick > frames.lastTick)
	{
		time = frames.lastTick * FP_ONE;
	}
	else if (!pose->loopToStart && time + pose->animPhase >= 0 && time + pose->animPhase <= frames.lastTick * FP_ONE)
	{
		time += pose->animPhase;
	}
	if (halfSteps)
	{
		time /= 2;
	}
	const u16 stride = (u16)anim->frameSize;
	u8 *first = (u8 *)anim + sizeof(*anim);
	u8 *current = first + (u32)(time / FP_ONE) * stride;
	frames.current = (struct ModelFrame *)current;
	frames.vertexBlend = time % FP_ONE;
	if (frames.vertexBlend)
	{
		frames.next = (struct ModelFrame *)(current + stride);
	}
	else if (pose->loopToStart && tick == frames.lastTick)
	{
		// Check the selected LOD before interpreting a jump to zero as a wrap.
		frames.next = (struct ModelFrame *)first;
		frames.vertexBlend = pose->animPhase;
	}
	return frames;
}

// Only the first player's eligible queue entry advances the animation. Retail
// writes a full word at 0x54, so splitting uses the new upper half this tick.
static inline void RenderPose_Advance(struct Instance *inst, struct RenderPose *pose, int lastTick,
                                      int gameMode1, int playerIndex, u32 *queuedFlags)
{
	if (gameMode1 || playerIndex != 0 || lastTick < 0 || !(*queuedFlags & (ANIM_LOOP | ANIM_STOP_AT_END)))
	{
		return;
	}

	int next = pose->animFrame;
	if (!(*queuedFlags & ANIM_STOP_AT_END))
	{
		next = next < lastTick ? next + 1 : 0;
	}
	else if (*queuedFlags & ANIM_LOOP)
	{
		if (next < lastTick)
		{
			next++;
		}
		else
		{
			*queuedFlags &= ~ANIM_LOOP;
			next = lastTick - 1;
		}
	}
	else if (next > 0)
	{
		next--;
	}
	else
	{
		*queuedFlags |= ANIM_LOOP;
		next = 1;
	}

	CTR_WriteU32LE((u8 *)inst + offsetof(struct Instance, animFrame), (u32)next);
	pose->vertSplit = inst->vertSplit;
}
