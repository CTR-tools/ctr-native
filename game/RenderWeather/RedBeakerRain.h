#pragma once

#include <common.h>
#include "../MAIN/MainPools.h"

struct BeakerRainCloud
{
	const struct Instance *instance;
	s32 frameCount;
	u32 velocityXY;
	s32 velocityZ;
	SVec3 start[len(sdata->gGT->pushBuffer)];
};

// Borrowed instances are valid only while building this scene.
struct BeakerRainFrame
{
	int players;
	int count;
	struct BeakerRainCloud clouds[MAIN_POOL_MAX_RAIN];
};

void RedBeaker_AdvanceRain(struct GameTracker *game, struct BeakerRainFrame *frame);
void RedBeaker_DrawRain(struct GameTracker *game, const struct BeakerRainFrame *frame);
