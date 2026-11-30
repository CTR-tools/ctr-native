#include "PSX_SDK_GpuInternal.h"

int ResetGraph(int mode)
{
	switch (mode & 7)
	{
	case 0:
	case 3:
		printf("ResetGraph:jtb=%08x,env=%08x\n", (u32)&psxGpuJtbTable, (u32)&psxGpuEnv);
		/* fall through */
	case 5:
		psxGpuFillBytes(&psxGpuEnv, 0, sizeof(psxGpuEnv));
		ResetCallback();
		GPU_cw((u32)psxGpuJtb & 0x00ffffffu);
		// NOTE(aalhendi): Reload psxGpuEnv.version through a volatile byte
		// view matching retail libgpu so GCC reads lbu 0(s0) for both VRAM
		// dimension lookups and schedules addiu a0,s0,16 ahead of the store.
		*(volatile u8 *)&psxGpuEnv.version = (u8)psxGpuResetCore(mode);
		psxGpuEnv.isque = 1;
		psxGpuEnv.vramW = (s16)psxGpuVramW[*(volatile u8 *)&psxGpuEnv.version];
		psxGpuEnv.vramH = (s16)psxGpuVramH[*(volatile u8 *)&psxGpuEnv.version];
		psxGpuFillBytes(&psxGpuEnv.drawEnv, -1, sizeof(DRAWENV));
		psxGpuFillBytes(&psxGpuEnv.dispEnv, -1, sizeof(DISPENV));
		return psxGpuEnv.version;
	default:
		if (psxGpuEnv.debug >= 2)
		{
			psxGpuPrintf("ResetGraph(%d)...\n", mode);
		}
		return psxGpuJtb->reset(1);
	}
}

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
