#include <common.h>

#include "PSX_SDK_SpuInternal.h"

void SpuSetVoiceStartAddr(int vNum, unsigned int startAddr)
{
	// NOTE(aalhendi): Retail libspu spins on two stack-allocated volatile
	// counters multiplying by 13 for two iterations after programming the
	// voice start-address register; use unsigned x to avoid signed overflow UB.
	volatile s32 i;
	volatile u32 x;

	_spu_FsetRXXa((vNum << 3) | 3, startAddr);
	x = 1u;
	for (i = 0; i < 2; i++)
	{
		x = x * 13u;
	}
}
