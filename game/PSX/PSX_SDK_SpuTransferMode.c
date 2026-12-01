#include "PSX_SDK_SpuInternal.h"

void psxSpuSetDmaPriority(s32 mode)
{
	*psxSpuDmaDpcr &= ~0x00070000u;
	if (mode != 0)
	{
		*psxSpuDmaDpcr |= 0x00030000u;
	}
	else
	{
		*psxSpuDmaDpcr |= 0x00050000u;
	}
}

void psxSpuSetDmaWriteMode(void)
{
	*psxSpuDelayReg = (*psxSpuDelayReg & ~0x0f000000u) | 0x20000000u;
}

void psxSpuSetDmaReadMode(void)
{
	*psxSpuDelayReg = (*psxSpuDelayReg & ~0x0f000000u) | 0x22000000u;
}

void psxSpuWaitReady(void)
{
	// NOTE(aalhendi): Retail libspu spins on two stack-allocated volatile
	// counters multiplying by 13 for 60 iterations to pace SPU status changes.
	volatile s32 i;
	volatile u32 x __attribute__((unused));

	x = 13u;
	for (i = 0; i < 60; i++)
	{
		x *= 13u;
	}
}
