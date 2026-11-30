#include "PSX_SDK_PadInternal.h"

void PadStartCom(void)
{
	psxPadComActive = 0;
	EnterCriticalSection();
	SysDeqIntRP(2, psxPadIntrNode);
	SysEnqIntRP(2, psxPadIntrNode);
	{
		volatile u32 *reg = psxIntrRegBase;

		reg[0] = (u32)-2;
		reg[1] |= 1u;
	}
	ChangeClearRCnt(3, 0);
	ExitCriticalSection();
	psxPadResetSlot(psxPadRootSlots);
	psxPadResetSlot(psxPadRootSlots + 1);
	{
		// NOTE(aalhendi): Keep the base pointer materialized before the two
		// zero stores so GCC emits sw $0,4(v0) / sw $0,0(v0) instead of
		// shifting the base to &psxPadPollState[1].
		s32 *state = psxPadPollState;

		CTR_PSX_KEEP_VALUE(state);
		state[1] = 0;
		state[0] = 0;
	}
	psxPadComActive = 1;
	// NOTE(aalhendi): Keep the active-flag store ordered before the epilogue
	// loads matching retail libpad.
	CTR_PSX_MEMORY_BARRIER();
}

void _padStartWait(u32 limit)
{
	psxPadWaitLimit = (s32)limit;
	psxPadWaitStart = *(volatile u16 *)0x1f801120;
}
