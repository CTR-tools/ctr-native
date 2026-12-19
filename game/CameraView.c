#include "CameraView.h"
#include "MAIN/PresentationPhase.h"
#include <math.h>
#include <platform/native_pgxp.h>

static s32 s_pushBufferFrustumSavedCameraZ;

s32 PushBuffer_GetFrustumSavedCameraZ(void)
{
	return s_pushBufferFrustumSavedCameraZ;
}

void CameraView_PrepareTick(struct GameTracker *game)
{
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		struct PushBuffer *view = &game->pushBuffer[i];
		PushBuffer_UpdateFrustum(view, i);
		// Crystal Challenge rewards read the last logical view's camera Z.
		s_pushBufferFrustumSavedCameraZ = view->pos.z;
	}
}

static struct CameraPose CameraView_ReadPose(const SVec3 *position, const SVec3 *rotation)
{
	struct CameraPose pose = {.position = *position, .rotation = *rotation};
	if (NATIVE_PGXP_ACTIVE())
	{
		NativePgxp_GetPosition(position, &position->x, pose.precisePosition);
		NativePgxp_GetPosition(rotation, &rotation->x, pose.preciseRotation);
	}
	else
	{
		pose.precisePosition[0] = position->x;
		pose.precisePosition[1] = position->y;
		pose.precisePosition[2] = position->z;
		pose.preciseRotation[0] = rotation->x;
		pose.preciseRotation[1] = rotation->y;
		pose.preciseRotation[2] = rotation->z;
	}
	return pose;
}

static int CameraView_Step(int delta, int phase)
{
	return CTR_MipsSra(CTR_MipsMulLo(delta, phase), 12);
}

static s16 CameraView_Angle(int from, int to, int phase)
{
	const int delta = ANG_MODULO_TWO_PI(to - from + ANG_PI) - ANG_PI;
	return ANG_MODULO_TWO_PI(from + CameraView_Step(delta, phase));
}

static void CameraView_Interpolate(SVec3 *position, SVec3 *rotation, const struct CameraPose *from,
                                   const struct CameraPose *to, int phase)
{
	position->x = from->position.x + CameraView_Step(to->position.x - from->position.x, phase);
	position->y = from->position.y + CameraView_Step(to->position.y - from->position.y, phase);
	position->z = from->position.z + CameraView_Step(to->position.z - from->position.z, phase);
	rotation->x = CameraView_Angle(from->rotation.x, to->rotation.x, phase);
	rotation->y = CameraView_Angle(from->rotation.y, to->rotation.y, phase);
	rotation->z = CameraView_Angle(from->rotation.z, to->rotation.z, phase);

	if (NATIVE_PGXP_ACTIVE())
	{
		float pos[3], rot[3];
		const float fraction = (float)phase / FP_ONE;
		for (int i = 0; i < 3; i++)
		{
			const float start = from->precisePosition[i];
			const float angle = from->preciseRotation[i];
			const float delta = fmodf(to->preciseRotation[i] - angle + (ANG_TWO_PI + ANG_PI), ANG_TWO_PI) - ANG_PI;
			pos[i] = start + (to->precisePosition[i] - start) * fraction;
			rot[i] = angle + delta * fraction;
		}
		NativePgxp_SetPosition(position, &position->x, pos);
		NativePgxp_SetPosition(rotation, &rotation->x, rot);
	}
}

void CAM_ProcessTransition(SVec3 *currPos, SVec3 *currRot, SVec3 *startPos, SVec3 *startRot, SVec3 *endPos, SVec3 *endRot, s32 frame)
{
	const struct CameraPose from = CameraView_ReadPose(startPos, startRot);
	const struct CameraPose to = CameraView_ReadPose(endPos, endRot);
	CameraView_Interpolate(currPos, currRot, &from, &to, frame);
}

struct CameraView CameraView_Capture(const struct PushBuffer *source)
{
	return (struct CameraView){
		.pose = CameraView_ReadPose(&source->pos, &source->rot),
		.rect = source->rect,
		.distance = source->distanceToScreen_PREV,
		.aspectX = source->aspectX,
		.aspectY = source->aspectY,
		.cameraID = source->cameraID,
	};
}

// The caller owns a separate draw buffer and supplies consecutive views of one camera.
// On a cut or a layout change, use the new view directly.
void CameraView_Rebuild(struct PushBuffer *target, int viewIndex, const struct CameraView *from, const struct CameraView *to,
                        const struct GameTracker *game, int phase)
{
	phase = PresentationPhase_Bounded(game, phase);
	if (!from || from->cameraID != to->cameraID || from->rect.x != to->rect.x || from->rect.y != to->rect.y ||
	    from->rect.w != to->rect.w || from->rect.h != to->rect.h || from->aspectX != to->aspectX || from->aspectY != to->aspectY)
	{
		phase = FP_ONE;
	}
	target->cameraID = to->cameraID;
	target->rect = to->rect;
	target->aspectX = to->aspectX;
	target->aspectY = to->aspectY;
	if (phase == 0 || phase == FP_ONE)
	{
		const struct CameraView *view = phase == 0 ? from : to;
		target->pos = view->pose.position;
		target->rot = view->pose.rotation;
		target->distanceToScreen_PREV = view->distance;
		if (NATIVE_PGXP_ACTIVE())
		{
			NativePgxp_SetPosition(&target->pos, &target->pos.x, view->pose.precisePosition);
			NativePgxp_SetPosition(&target->rot, &target->rot.x, view->pose.preciseRotation);
		}
	}
	else
	{
		target->distanceToScreen_PREV = from->distance + CameraView_Step(to->distance - from->distance, phase);
		CameraView_Interpolate(&target->pos, &target->rot, &from->pose, &to->pose, phase);
	}
	target->distanceToScreen_CURR = target->distanceToScreen_PREV;
	PushBuffer_UpdateFrustum(target, viewIndex);
}
