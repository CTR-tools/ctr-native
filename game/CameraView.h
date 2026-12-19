#pragma once

#include <common.h>

// The active world view is rebuilt before queueing each confirmed or sampled
// scene. Preserve its unrounded Q12 rotation independently of GTE registers.
struct CameraProjection
{
	const struct PushBuffer *source;
	double rotation[9], translation[3];
	float position[3];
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

struct CameraPose
{
	SVec3 position;
	SVec3 rotation;
	float precisePosition[3];
	float preciseRotation[3];
};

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
void CameraView_PrepareTick(struct GameTracker *game);
struct CameraView CameraView_Capture(const struct PushBuffer *source);
void CameraView_Rebuild(struct PushBuffer *target, int viewIndex, const struct CameraView *from, const struct CameraView *to,
                        const struct GameTracker *game, int phase);
