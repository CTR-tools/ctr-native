#include "PSX_SDK_GpuInternal.h"

void psxGpuCheckRect(const char *name, RECT16 *rect)
{
	switch (psxGpuEnv.debug)
	{
	case 1:
		if (rect->w > psxGpuEnv.vramW || rect->w + rect->x > psxGpuEnv.vramW || rect->y > psxGpuEnv.vramH || rect->y + rect->h > psxGpuEnv.vramH ||
		    rect->w <= 0 || rect->x < 0 || rect->y < 0 || rect->h <= 0)
		{
			psxGpuPrintf("%s:bad RECT", name);
			psxGpuPrintf("(%d,%d)-(%d,%d)\n", rect->x, rect->y, rect->w, rect->h);
		}
		break;
	case 2:
		psxGpuPrintf("%s:", name);
		psxGpuPrintf("(%d,%d)-(%d,%d)\n", rect->x, rect->y, rect->w, rect->h);
		break;
	}
}
