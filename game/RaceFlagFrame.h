#pragma once

#include <common.h>

enum RaceFlagLayer
{
	RACE_FLAG_HIDDEN,
	RACE_FLAG_FOREGROUND,
	RACE_FLAG_BACKGROUND,
};

struct RaceFlagFrame
{
	enum RaceFlagLayer layer;
	bool fade;
	s32 fadePosition;
	s16 position;
	s32 elapsed;
	s32 wave[len(data.checkerFlagVariables)];
	s32 height;
	s32 light;
	s32 textFrame;
	s32 textOffset;
};

struct RaceFlagFrame RaceFlag_PrepareFrame(void);
bool RaceFlag_DrawFrame(const struct RaceFlagFrame *frame);
void RaceFlag_FinishFrame(const struct RaceFlagFrame *frame, bool complete);
