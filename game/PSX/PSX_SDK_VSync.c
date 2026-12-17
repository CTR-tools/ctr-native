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
	int mode = modeArg;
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

			target = base + mode;
		}
		else
		{
			target = psxVsyncLastTick;
		}
		psxVsyncWait(target, mode > 0 ? mode - 1 : 0);
	}
	gpuStat = *psxVsyncGpuStat;
	psxVsyncWait(psxVsyncTick + 1, 1);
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
