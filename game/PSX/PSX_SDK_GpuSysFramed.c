#include "PSX_SDK_GpuInternal.h"

void psxGpuResetTimeout(void)
{
	psxGpuTimeoutLimit = VSync(-1) + 240;
	psxGpuTimeoutCount = 0;
	// NOTE(aalhendi): Keep the counter reset store ordered before the framed
	// epilogue restores $ra matching retail libgpu.
	CTR_PSX_MEMORY_BARRIER();
}

s32 psxGpuCheckTimeout(void)
{
	if (VSync(-1) > psxGpuTimeoutLimit || psxGpuTimeoutCount++ > 0xf0000)
	{
		// NOTE(aalhendi): Retail libgpu performs a discarded GPU_STAT read
		// before formatting the timeout diagnostic; keep it volatile so GCC
		// emits the load.
		(void)*(volatile u32 *)psxGpuStatReg;
		printf("GPU timeout:que=%d,stat=%08x,chcr=%08x,madr=%08x\n", (psxGpuQueHead - psxGpuQueTail) & 0x3f, *(volatile u32 *)psxGpuStatReg, *psxGpuDmaChcr,
		       *psxGpuDmaMadr);
		psxGpuSavedMask = SetIntrMask(0);
		psxGpuQueTail = 0;
		psxGpuQueHead = psxGpuQueTail;
		*psxGpuDmaChcr = 0x401u;
		*psxGpuDpcr |= 0x800u;
		*(volatile u32 *)psxGpuStatReg = 0x02000000u;
		*(volatile u32 *)psxGpuStatReg = 0x01000000u;
		SetIntrMask(psxGpuSavedMask);
		return -1;
	}
	return 0;
}
