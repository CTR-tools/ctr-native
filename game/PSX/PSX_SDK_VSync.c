#include <ctr_compiler.h>
#include <macros.h>

extern volatile u32 *psxVsyncGpuStat;
extern volatile u32 *psxVsyncHCount;
extern volatile u32 psxVsyncLastHCount;
extern volatile s32 psxVsyncLastTick;
extern volatile s32 psxVsyncTick;

extern int puts(const char *s);
extern void ChangeClearPAD(s32 val);
extern void ChangeClearRCnt(s32 spec, s32 flag);

void psxVsyncWait(s32 target, s32 count);

int VSync(int modeArg)
{
	// NOTE(aalhendi): Keep mode in $a0 matching retail libetc rather than
	// copying it into $a2 before the H-counter stabilization loop.
	register int mode CTR_PSX_REGISTER("$4") = modeArg;
	u32 gpuStat = *psxVsyncGpuStat;
	// NOTE(aalhendi): Match retail libetc's volatile local H-counter sample
	// spilled at 16(sp) across the double-read stabilization check.
	volatile u32 curH;
	u32 diff;

	do
	{
		curH = *psxVsyncHCount;
	} while (curH != *psxVsyncHCount);

	diff = (curH - psxVsyncLastHCount) & 0xffffu;
	if (mode < 0)
	{
		return psxVsyncTick;
	}
	if (mode == 1)
	{
		return (int)diff;
	}
	{
		s32 target;

		if (mode > 0)
		{
			// NOTE(aalhendi): Keep (lastTick - 1) materialized ahead of adding
			// mode so GCC places addu v0,v0,a0 in the jump delay slot.
			s32 base = psxVsyncLastTick - 1;

			CTR_PSX_KEEP_VALUE(base);
			target = base + mode;
		}
		else
		{
			target = psxVsyncLastTick;
		}
		psxVsyncWait(target, mode > 0 ? mode - 1 : 0);
	}
	gpuStat = *psxVsyncGpuStat;
	// NOTE(aalhendi): Keep the GPUSTAT read ahead of loading psxVsyncTick and
	// pinning the count argument 1 in $a1 so GCC places addiu a0,a0,1 in the
	// jal delay slot instead of CSEing 1 into addu a0,a0,a1.
	CTR_PSX_MEMORY_BARRIER();
	{
		s32 tick = psxVsyncTick;
		register s32 one CTR_PSX_REGISTER("$5");

		CTR_PSX_KEEP_VALUE(tick);
		one = 1;
		CTR_PSX_ORDER_VALUES(one, tick);
		CTR_PSX_KEEP_VALUE(one);
		psxVsyncWait(tick + 1, one);
	}
	if ((gpuStat & 0x00400000u) != 0)
	{
		while (((gpuStat ^ *psxVsyncGpuStat) & 0x80000000u) == 0)
		{
		}
	}
	psxVsyncLastTick = psxVsyncTick;
	do
	{
		psxVsyncLastHCount = *psxVsyncHCount;
	} while (psxVsyncLastHCount != *psxVsyncHCount);
	return (int)diff;
}

void psxVsyncWait(s32 target, s32 count)
{
	// NOTE(aalhendi): Match retail libetc's volatile local countdown spilled
	// at 16(sp) on each timeout loop iteration.
	volatile s32 timer = count << 15;

	while (psxVsyncTick < target)
	{
		if (--timer == -1)
		{
			puts("VSync: timeout\n");
			ChangeClearPAD(0);
			ChangeClearRCnt(3, 0);
			return;
		}
	}
}
