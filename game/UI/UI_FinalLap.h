#pragma once

#include <common.h>

enum { UI_FINAL_LAP_FRAMES = CTR_SECONDS_TO_FRAMES(3) };

struct FinalLapFrame
{
	bool visible[len(sdata->finalLapTextTimer)];
	SVec2 position[len(sdata->finalLapTextTimer)];
};

struct FinalLapFrame UI_FinalLap_Advance(const struct GameTracker *game);
void UI_FinalLap_Draw(const struct GameTracker *game, const struct FinalLapFrame *frame);
