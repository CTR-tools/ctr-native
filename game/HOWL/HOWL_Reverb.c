#include <common.h>

SpuReverbAttr reverbParams[5] CTR_PSX_MATCH_SECTION(".data.reverbParams") = {
    {.mask = 1, .mode = 0x109, .depth = {0x2DFF, 0x2DFF}, .delay = 0, .feedback = 0},

    {.mask = 1, .mode = 0x101, .depth = {0x4FFF, 0x4FFF}, .delay = 0, .feedback = 0},

    {.mask = 1, .mode = 0x103, .depth = {0x37FF, 0x37FF}, .delay = 0, .feedback = 0},

    {.mask = 1, .mode = 0x103, .depth = {0x37FF, 0x37FF}, .delay = 0, .feedback = 0},

    {.mask = 1, .mode = 0x102, .depth = {0x37FF, 0x37FF}, .delay = 0, .feedback = 0},
};

u16 curReverb CTR_PSX_MATCH_SECTION(".sbss.curReverb") = 0;

void SetReverbMode(u16 newReverbMode)
{
	if (newReverbMode >= 5)
	{
		if (curReverb != 5)
		{
			// disable reverb and reset mode to 5
			SpuSetReverbModeDepth(0, 0);
			SpuSetReverb(0);
			curReverb = 5;
			// NOTE(aalhendi): Keep the mode write before the retail return jump.
			CTR_PSX_MEMORY_BARRIER();
		}
		return;
	}
	else if (curReverb != newReverbMode)
	{
		// update reverb setting if mode has changed
		SpuSetReverbModeDepth(0, 0);
		SpuSetReverb(1);
		SpuSetReverbModeParam(&GAME_HOWL_REVERB_PARAMS[newReverbMode]);
		SpuSetReverbModeDepth(GAME_HOWL_REVERB_PARAMS[newReverbMode].depth.left, GAME_HOWL_REVERB_PARAMS[newReverbMode].depth.right);
		curReverb = newReverbMode;
	}
}
