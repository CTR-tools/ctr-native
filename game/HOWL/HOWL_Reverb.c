#include <common.h>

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
