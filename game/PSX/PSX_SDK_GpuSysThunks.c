#include "PSX_SDK_GpuInternal.h"

s32 psxGpuDmaSend(void (*fn)(void *, s32), void *arg1, s32 arg3)
{
	return psxGpuAddQue(fn, arg1, 0, arg3);
}

void *psxGpuHookDma(void)
{
	return DMACallback(2, (void *)psxGpuDmaIntr);
}
