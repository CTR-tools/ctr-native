#ifndef DOT_LIGHTS_H
#define DOT_LIGHTS_H

#include <common.h>
#include <platform/native_gpu.h>

struct DotLightSequence
{
	s32 timer;
	s32 step;
	u32 players;
};

struct DotLightSequence DotLights_Advance(const struct GameTracker *game, s32 timer, s32 previous, u32 players);
struct DotLightSequence DotLights_AdvanceRace(const struct GameTracker *game);
size_t DotLights_Draw(struct GameTracker *game, const struct DotLightSequence *sequence, int phase, struct NativeScreenGroup *groups);

enum DotLightTimer
{
	DOT_LIGHT_TIMER_SHOW_MIN = -0x3bf,
	DOT_LIGHT_TIMER_GREEN = 0,
	DOT_LIGHT_TIMER_RED3 = 0x3c0,
	DOT_LIGHT_TIMER_RED2 = 0x780,
	DOT_LIGHT_TIMER_RED1 = 0xb40,
	DOT_LIGHT_TIMER_HIDE = 0xf00,
};

#endif
