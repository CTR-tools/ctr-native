#include "WeatherFrame.h"

void WeatherFrame_UpdateIntensity(struct GameTracker *game)
{
	const int players = game->numPlyrCurrGame;
	for (int i = 0; i < players; i++)
	{
		const struct QuadBlock *block = game->cameraDC[i].ptrQuadBlock;
		if (block)
		{
			game->rainBuffer[i].numParticles_max = (block->weather_intensity << 2) / players;
			game->rainBuffer[i].vanishRate = (block->weather_vanishRate << 2) / players;
		}
	}
}

static u32 WeatherFrame_NextCount(u32 count, u16 target, u16 rate)
{
	// Preserve the original word arithmetic even when a step overshoots.
	const u32 delta = target - count;
	if ((s32)delta < 0)
	{
		return (s32)(delta + rate) > 0 ? target : count - rate;
	}
	return delta < rate ? target : count + rate;
}

static struct RainFrame WeatherFrame_AdvanceRain(struct GameTracker *game, bool paused)
{
	struct RainBuffer *rain = &game->rainBuffer[0];
	if (!paused)
	{
		rain->numParticles_curr = WeatherFrame_NextCount(rain->numParticles_curr, rain->numParticles_max, rain->vanishRate);
	}

	// Paused streaks still span half a step, without committing either endpoint.
	const u32 velocityXY = rain->velocityXY & RENDER_WEATHER_XY_MASK;
	const u32 halfXY = (u32)CTR_MipsSra((s32)velocityXY, 1) & RENDER_WEATHER_XY_MASK;
	const struct RainFrame frame = {
		.particles = rain->numParticles_curr,
		.startXY = (rain->scrollXY + halfXY) & RENDER_WEATHER_XY_MASK,
		.startZ = rain->scrollZ + (u32)CTR_MipsSra((s32)rain->velocityZ, 1),
		.endXY = (rain->scrollXY + velocityXY) & RENDER_WEATHER_XY_MASK,
		.endZ = rain->scrollZ + rain->velocityZ,
		.previousCamera = rain->cameraPos,
		.colorRGBA_top = rain->colorRGBA_top,
		.colorRGBA_bottom = rain->colorRGBA_bottom,
		.fillMode = rain->fillMode,
		.offsetOT = rain->offsetOT,
	};
	if (!paused)
	{
		rain->scrollXY = frame.endXY;
		rain->scrollZ = frame.endZ;
		rain->cameraPos = game->pushBuffer[0].pos;
		rain->cameraPos.y &= ~1;
	}
	return frame;
}

struct WeatherFrame WeatherFrame_Advance(struct GameTracker *game)
{
	struct WeatherFrame frame = {0};
	const bool paused = (game->gameMode1 & PAUSE_ALL) != 0;
	if ((game->renderFlags & RENDER_FLAG_RAIN) && game->numPlyrCurrGame <= 1)
	{
		frame.rainEnabled = true;
		frame.rain = WeatherFrame_AdvanceRain(game, paused);
	}
	if (game->renderFlags & RENDER_FLAG_CONFETTI)
	{
		struct GameTrackerConfetti *confetti = &game->confetti;
		frame.timer = game->frameTimer_Confetti;
		frame.velocityY = confetti->velY;
		frame.winnerCount = game->numWinners;
		if (frame.winnerCount > len(frame.winners))
		{
			frame.winnerCount = len(frame.winners);
		}
		// Each winner historically advanced the same counter before drawing.
		for (u32 i = 0; i < frame.winnerCount; i++)
		{
			if (!paused)
			{
				confetti->numParticles_currWord = WeatherFrame_NextCount(confetti->numParticles_currWord, confetti->numParticles_max, confetti->vanishRate);
			}
			frame.winners[i].view = game->winnerIndex[i];
			frame.winners[i].particles = confetti->numParticles_currWord;
		}
	}
	return frame;
}

void WeatherFrame_Draw(struct GameTracker *game, const struct WeatherFrame *frame)
{
	if (frame->rainEnabled)
	{
		RenderWeather(&game->pushBuffer[0], &game->backBuffer->primMem, &frame->rain);
	}
	for (u32 i = 0; i < frame->winnerCount; i++)
	{
		const int view = frame->winners[i].view;
		if ((u32)view < len(game->pushBuffer))
		{
			DrawConfetti(&game->pushBuffer[view], &game->backBuffer->primMem,
				frame->winners[i].particles, frame->timer, frame->velocityY);
		}
	}
}
