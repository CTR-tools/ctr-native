#pragma once

#include <common.h>

struct WindowFade
{
	s16 from, to;
};

struct WindowFadeFrame
{
	struct WindowFade players[len(sdata->gGT->pushBuffer)];
	struct WindowFade ui;
	int playerCount;
};

struct WindowFadeFrame PushBuffer_AdvanceFades(struct GameTracker *game);
void PushBuffer_DrawFades(struct GameTracker *game, const struct WindowFadeFrame *frame, int phase);
