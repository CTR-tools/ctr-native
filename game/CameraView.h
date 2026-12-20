#pragma once

#include <common.h>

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

void CameraView_PrepareTick(struct GameTracker *game);
struct CameraView CameraView_Capture(const struct PushBuffer *source);
void CameraView_Rebuild(struct PushBuffer *target, const struct CameraView *from, const struct CameraView *to,
                        const struct GameTracker *game, int phase);
