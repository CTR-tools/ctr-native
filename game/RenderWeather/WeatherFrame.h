#pragma once

#include <common.h>

#define RENDER_WEATHER_XY_MASK 0xfffeffffu

struct RainFrame
{
	u32 particles;
	u32 startXY, startZ;
	u32 endXY, endZ;
	SVec3 previousCamera;
	u32 colorRGBA_top, colorRGBA_bottom;
	int fillMode, offsetOT;
};

struct WeatherFrame
{
	bool rainEnabled;
	struct RainFrame rain;
	u32 winnerCount;
	struct
	{
		int view;
		u32 particles;
	} winners[len(((struct GameTracker *)0)->winnerIndex)];
	u32 timer;
	s32 velocityY;
};

 void WeatherFrame_UpdateIntensity(struct GameTracker *game);
struct WeatherFrame WeatherFrame_Advance(struct GameTracker *game);
void WeatherFrame_Draw(struct GameTracker *game, const struct WeatherFrame *frame);
void RenderWeather(struct PushBuffer *pb, struct PrimMem *primMem, const struct RainFrame *rain);
void DrawConfetti(struct PushBuffer *pb, struct PrimMem *primMem, u32 particles, u32 timer, s32 velocityY);
