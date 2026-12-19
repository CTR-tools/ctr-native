#include "CameraView.h"
#include "MAIN/PresentationPhase.h"
#include <math.h>
#include <platform/native_pgxp.h>

static s32 s_pushBufferFrustumSavedCameraZ;

s32 PushBuffer_GetFrustumSavedCameraZ(void)
{
	return s_pushBufferFrustumSavedCameraZ;
}

static struct CameraPose CameraView_ReadPose(const SVec3 *position, const SVec3 *rotation)
{
	struct CameraPose pose = {.position = *position, .rotation = *rotation};
	if (g_config.renderer != RENDERER_NATIVE && NATIVE_PGXP_ACTIVE())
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

static struct CameraPose CameraView_Interpolate(const struct CameraPose *from, const struct CameraPose *to, int phase)
{
	struct CameraPose pose;
	SVec3 *position = &pose.position;
	SVec3 *rotation = &pose.rotation;
	position->x = from->position.x + CameraView_Step(to->position.x - from->position.x, phase);
	position->y = from->position.y + CameraView_Step(to->position.y - from->position.y, phase);
	position->z = from->position.z + CameraView_Step(to->position.z - from->position.z, phase);
	rotation->x = CameraView_Angle(from->rotation.x, to->rotation.x, phase);
	rotation->y = CameraView_Angle(from->rotation.y, to->rotation.y, phase);
	rotation->z = CameraView_Angle(from->rotation.z, to->rotation.z, phase);

	const float fraction = (float)phase / FP_ONE;
	for (int i = 0; i < 3; i++)
	{
		const float start = from->precisePosition[i];
		const float angle = from->preciseRotation[i];
		const float delta = fmodf(to->preciseRotation[i] - angle + (ANG_TWO_PI + ANG_PI), ANG_TWO_PI) - ANG_PI;
		pose.precisePosition[i] = start + (to->precisePosition[i] - start) * fraction;
		pose.preciseRotation[i] = angle + delta * fraction;
	}
	return pose;
}

static void CameraView_Apply(SVec3 *position, SVec3 *rotation, const struct CameraPose *pose)
{
	*position = pose->position;
	*rotation = pose->rotation;
	if (g_config.renderer != RENDERER_NATIVE && NATIVE_PGXP_ACTIVE())
	{
		NativePgxp_SetPosition(position, &position->x, pose->precisePosition);
		NativePgxp_SetPosition(rotation, &rotation->x, pose->preciseRotation);
	}
}

void CAM_ProcessTransition(SVec3 *currPos, SVec3 *currRot, SVec3 *startPos, SVec3 *startRot, SVec3 *endPos, SVec3 *endRot, s32 frame)
{
	const struct CameraPose from = CameraView_ReadPose(startPos, startRot);
	const struct CameraPose to = CameraView_ReadPose(endPos, endRot);
	const struct CameraPose pose = CameraView_Interpolate(&from, &to, frame);
	CameraView_Apply(currPos, currRot, &pose);
}

// A driver transition can be followed by a camera override before the view is
// built. Accept each fractional component only while its integer vector matches.
static struct
{
	const struct PushBuffer *source;
	struct CameraPose pose;
} transitions[len(((struct GameTracker *)0)->pushBuffer)];

void CameraView_TransitionDriver(struct GameTracker *game, struct PushBuffer *pb, const SVec3 *start, const SVec3 *angles, int phase)
{
	const struct CameraPose from = CameraView_ReadPose(start, angles);
	const struct CameraPose to = CameraView_ReadPose(&pb->pos, &pb->rot);
	const struct CameraPose pose = CameraView_Interpolate(&from, &to, phase);
	CameraView_Apply(&pb->pos, &pb->rot, &pose);
	if (g_config.renderer == RENDERER_NATIVE)
	{
		for (int i = 0; i < game->numPlyrCurrGame; i++)
		{
			if (pb == &game->pushBuffer[i])
			{
				transitions[i].source = pb;
				transitions[i].pose = pose;
				break;
			}
		}
	}
}

void CameraView_PrepareTick(struct GameTracker *game)
{
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		struct PushBuffer *view = &game->pushBuffer[i];
		struct CameraPose pose = CameraView_ReadPose(&view->pos, &view->rot);
		if (g_config.renderer == RENDERER_NATIVE && transitions[i].source == view)
		{
			const struct CameraPose *pending = &transitions[i].pose;
			if (!memcmp(&view->pos, &pending->position, sizeof(SVec3)))
			{
				memcpy(pose.precisePosition, pending->precisePosition, sizeof(pose.precisePosition));
			}
			if (!memcmp(&view->rot, &pending->rotation, sizeof(SVec3)))
			{
				memcpy(pose.preciseRotation, pending->preciseRotation, sizeof(pose.preciseRotation));
			}
		}
		PushBuffer_UpdateFrustum(view, i, &pose);
		// Crystal Challenge rewards read the last logical view's camera Z.
		s_pushBufferFrustumSavedCameraZ = view->pos.z;
	}
	memset(transitions, 0, sizeof(transitions));
}

struct CameraView CameraView_Capture(const struct PushBuffer *source)
{
	const struct CameraProjection *projection = g_config.renderer == RENDERER_NATIVE ? CameraView_Projection(source) : NULL;
	return (struct CameraView){
		.pose = projection ? projection->pose : CameraView_ReadPose(&source->pos, &source->rot),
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
	struct CameraPose pose;
	if (phase == 0 || phase == FP_ONE)
	{
		const struct CameraView *view = phase == 0 ? from : to;
		pose = view->pose;
		target->distanceToScreen_PREV = view->distance;
	}
	else
	{
		target->distanceToScreen_PREV = from->distance + CameraView_Step(to->distance - from->distance, phase);
		pose = CameraView_Interpolate(&from->pose, &to->pose, phase);
	}
	CameraView_Apply(&target->pos, &target->rot, &pose);
	target->distanceToScreen_CURR = target->distanceToScreen_PREV;
	PushBuffer_UpdateFrustum(target, viewIndex, &pose);
}
