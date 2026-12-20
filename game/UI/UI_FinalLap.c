#include "UI_FinalLap.h"

enum
{
	FINAL_LAP_SLIDE_FRAMES = 10,
	FINAL_LAP_EXIT_START = UI_FINAL_LAP_FRAMES - FINAL_LAP_SLIDE_FRAMES,
	FINAL_LAP_OFFSCREEN_MARGIN = 100,
};

struct FinalLapFrame UI_FinalLap_Advance(const struct GameTracker *game)
{
	struct FinalLapFrame frame = {0};
	for (size_t i = 0; i < len(frame.remaining); i++)
	{
		const int remaining = sdata->finalLapTextTimer[i];
		if (!remaining)
		{
			continue;
		}

		const struct PushBuffer *view = &game->pushBuffer[i];
		frame.remaining[i] = remaining;
		frame.size[i].x = view->rect.w;
		frame.size[i].y = view->rect.h;
		sdata->finalLapTextTimer[i]--;
	}
	return frame;
}

static int UI_FinalLap_SampleX(int width, int remaining)
{
	const int center = width / 2;
	const int elapsed = UI_FINAL_LAP_FRAMES - remaining;
	const int slide = FINAL_LAP_SLIDE_FRAMES;
	if (elapsed < slide)
	{
		const int start = width + FINAL_LAP_OFFSCREEN_MARGIN;
		return start + (s64)elapsed * (center - start) / slide;
	}
	const int exitTime = elapsed - FINAL_LAP_EXIT_START;
	if (exitTime > 0)
	{
		return center + (s64)exitTime * (-FINAL_LAP_OFFSCREEN_MARGIN - center) / slide;
	}
	return center;
}

size_t UI_FinalLap_Draw(const struct GameTracker *game, const struct FinalLapFrame *frame, struct NativeScreenGroup *groups)
{
	size_t count = 0;
	for (size_t i = 0; i < len(frame->remaining); i++)
	{
		if (frame->remaining[i])
		{
			// The viewport OT keeps the banner below the character icons.
			const int x = UI_FinalLap_SampleX(frame->size[i].x, frame->remaining[i]);
			uintptr_t start = groups ? (uintptr_t)game->backBuffer->primMem.cursor : 0;
			DecalFont_DrawLineOT(sdata->lngStrings[LNG_FINAL_LAP], x, frame->size[i].y / 4, FONT_BIG, JUSTIFY_CENTER | ORANGE, game->pushBuffer[i].ptrOT);
			if (groups && frame->remaining[i] < UI_FINAL_LAP_FRAMES)
			{
				int previous = UI_FinalLap_SampleX(frame->size[i].x, frame->remaining[i] + 1);
				if (x != previous)
				{
					groups[count++] = (struct NativeScreenGroup){
						.packets = {start, (uintptr_t)game->backBuffer->primMem.cursor},
						.dx = x - previous,
					};
				}
			}
		}
	}
	return count;
}
