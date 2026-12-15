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
	for (size_t i = 0; i < len(frame.visible); i++)
	{
		const int remaining = sdata->finalLapTextTimer[i];
		if (!remaining)
		{
			continue;
		}

		const struct PushBuffer *view = &game->pushBuffer[i];
		const int elapsed = UI_FINAL_LAP_FRAMES - remaining;
		const s16 center = view->rect.w / 2;
		const s16 y = view->rect.h / 4;
		SVec2 *position = &frame.position[i];
		if (elapsed <= FINAL_LAP_SLIDE_FRAMES)
		{
			UI_Lerp2D_Linear(CTR_VECTOR_DATA(position), view->rect.w + FINAL_LAP_OFFSCREEN_MARGIN, y, center, y, elapsed, FINAL_LAP_SLIDE_FRAMES);
		}
		else if (elapsed <= FINAL_LAP_EXIT_START)
		{
			position->x = center;
			position->y = y;
		}
		else
		{
			UI_Lerp2D_Linear(CTR_VECTOR_DATA(position), center, y, -FINAL_LAP_OFFSCREEN_MARGIN, y, elapsed - FINAL_LAP_EXIT_START, FINAL_LAP_SLIDE_FRAMES);
		}
		frame.visible[i] = true;
		sdata->finalLapTextTimer[i]--;
	}
	return frame;
}

void UI_FinalLap_Draw(const struct GameTracker *game, const struct FinalLapFrame *frame)
{
	for (size_t i = 0; i < len(frame->visible); i++)
	{
		if (frame->visible[i])
		{
			// The viewport OT keeps the banner below the character icons.
			const SVec2 position = frame->position[i];
			DecalFont_DrawLineOT(sdata->lngStrings[LNG_FINAL_LAP], position.x, position.y, FONT_BIG, JUSTIFY_CENTER | ORANGE, game->pushBuffer[i].ptrOT);
		}
	}
}
