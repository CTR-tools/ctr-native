#pragma once

#include <common.h>

struct WindowFadeFrame
{
	s16 players[len(sdata->gGT->pushBuffer)];
	s16 ui;
	int playerCount;
};

struct WindowFadeFrame PushBuffer_AdvanceFades(struct GameTracker *game);
void PushBuffer_DrawFades(struct GameTracker *game, const struct WindowFadeFrame *frame);
