#pragma once

#include <common.h>
#include <platform/native_gpu.h>

enum { UI_FINAL_LAP_FRAMES = CTR_SECONDS_TO_FRAMES(3) };

struct FinalLapFrame
{
	u16 remaining[len(sdata->finalLapTextTimer)];
	SVec2 size[len(sdata->finalLapTextTimer)];
};

struct FinalLapFrame UI_FinalLap_Advance(const struct GameTracker *game);
size_t UI_FinalLap_Draw(const struct GameTracker *game, const struct FinalLapFrame *frame, int phase, struct NativeScreenGroup *groups);
