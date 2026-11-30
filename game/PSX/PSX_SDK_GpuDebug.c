#include "PSX_SDK_GpuInternal.h"

int SetGraphDebug(int level)
{
	int prev = psxGpuEnv.debug;

	psxGpuEnv.debug = (u8)level;
	if ((u8)level != 0)
	{
		psxGpuPrintf("SetGraphDebug:level:%d,type:%d reverse:%d\n", psxGpuEnv.debug, psxGpuEnv.version, psxGpuEnv.reverse);
	}
	return prev;
}
