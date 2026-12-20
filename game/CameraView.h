#pragma once

#include <common.h>

struct CameraPose
{
	SVec3 position;
	SVec3 rotation;
	float precisePosition[3];
	float preciseRotation[3];
};

static inline struct CameraPose CameraPose_FromVectors(const SVec3 *position, const SVec3 *rotation)
{
	return (struct CameraPose){
	    .position = *position,
	    .rotation = *rotation,
	    .precisePosition = {position->x, position->y, position->z},
	    .preciseRotation = {rotation->x, rotation->y, rotation->z},
	};
}

// The active world view is rebuilt before queueing each confirmed or sampled
// scene. Preserve its unrounded Q12 rotation independently of GTE registers.
struct CameraProjection
{
	const struct PushBuffer *source;
	double rotation[9], translation[3];
	struct CameraPose pose;
};

static inline void CameraProjection_Rows(float rows[3][4], const double *rotation, const double *translation)
{
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			rows[i][j] = (float)(rotation[3 * i + j] / FP_ONE);
		}
		rows[i][3] = (float)translation[i];
	}
}

// No ordering tables, instance pointers or scratch addresses survive capture.
struct CameraView
{
	struct CameraPose pose;
	RECT rect;
	int distance;
	s16 aspectX, aspectY;
	s8 cameraID;
};

const struct CameraProjection *CameraView_Projection(const struct PushBuffer *source);
const struct CameraProjection *CameraView_UIProjection(void);
void CameraView_TransitionDriver(struct GameTracker *game, struct PushBuffer *pb, const SVec3 *start, const SVec3 *angles, int phase);
void PushBuffer_UpdateFrustum(struct PushBuffer *pb, int viewIndex, const struct CameraPose *pose);
void CameraView_PrepareTick(struct GameTracker *game);
struct CameraView CameraView_Capture(const struct PushBuffer *source);
void CameraView_Rebuild(struct PushBuffer *target, int viewIndex, const struct CameraView *from, const struct CameraView *to,
                        const struct GameTracker *game, int phase);

// Write the integer registers for visibility and sorting, then bind the
// unrounded rows for drawing without looking up a MATRIX by address.
static inline void CameraProjection_Load(const MATRIX *matrix, int bank, const double *rotation, const double *translation)
{
	for (int word = 0; word < 5; word++)
	{
		CTC2(CTR_ReadU32LE((const u8 *)matrix + word * sizeof(u32)), bank * 8 + word);
	}
	NativeProjection_LoadBank(bank, rotation, NULL);
	if (translation)
	{
		for (int axis = 0; axis < 3; axis++)
		{
			CTC2((u32)matrix->t[axis], bank * 8 + 5 + axis);
		}
		NativeProjection_LoadBank(bank + 4, NULL, translation);
	}
}

void CameraView_Rotation(MATRIX *matrix, const SVec3 *rot);
