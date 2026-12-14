#include <common.h>

s32 HwCARD_EvSpERROR;
s32 HwCARD_EvSpNEW;
s32 SwCARD_EvSpNEW;
s32 SwCARD_EvSpERROR;
s32 HwCARD_EvSpIOE;
s32 SwCARD_EvSpIOE;
s32 HwCARD_EvSpTIMOUT;
s32 SwCARD_EvSpTIMOUT;

s32 MEMCARD_GetNextSwEvent(void)
{
	// IOE = IO End, meaning "finished without error"
	if (TestEvent(SwCARD_EvSpIOE) == 1)
	{
		return MC_RETURN_IOE;
	}
	if (TestEvent(SwCARD_EvSpERROR) == 1)
	{
		return MC_RETURN_TIMEOUT;
	}
	if (TestEvent(SwCARD_EvSpTIMOUT) == 1)
	{
		return MC_RETURN_NOCARD;
	}
	if (TestEvent(SwCARD_EvSpNEW) == 1)
	{
		return MC_RETURN_NEWCARD;
	}

	return MC_RETURN_PENDING;
}

s32 MEMCARD_GetNextHwEvent(void)
{
	// IOE = IO End, meaning "finished without error"
	if (TestEvent(HwCARD_EvSpIOE) == 1)
	{
		return MC_RETURN_IOE;
	}
	if (TestEvent(HwCARD_EvSpERROR) == 1)
	{
		return MC_RETURN_TIMEOUT;
	}
	if (TestEvent(HwCARD_EvSpTIMOUT) == 1)
	{
		return MC_RETURN_NOCARD;
	}
	if (TestEvent(HwCARD_EvSpNEW) == 1)
	{
		return MC_RETURN_NEWCARD;
	}

	return MC_RETURN_PENDING;
}

s32 MEMCARD_WaitForHwEvent(void)
{
	while (1)
	{
		// IOE = IO End, meaning "finished without error"
		// NOTE(aalhendi): Retail recognizes the signaled state only when TestEvent returns 1.
		if (TestEvent(HwCARD_EvSpIOE) == 1)
		{
			return MC_RETURN_IOE;
		}
		if (TestEvent(HwCARD_EvSpERROR) == 1)
		{
			return MC_RETURN_TIMEOUT;
		}
		if (TestEvent(HwCARD_EvSpTIMOUT) == 1)
		{
			return MC_RETURN_NOCARD;
		}
		if (TestEvent(HwCARD_EvSpNEW) == 1)
		{
			return MC_RETURN_NEWCARD;
		}

		// Not allowed to return PENDING, the goal is to
		// wait until the memcard is not PENDING anymore
		// return MC_RETURN_PENDING;
	}
}

s32 MEMCARD_SkipEvents(void)
{
	// Flush all "previous" Events until everything shows PENDING
	while (MEMCARD_GetNextSwEvent() != MC_RETURN_PENDING)
	{
		;
	}
	while (MEMCARD_GetNextHwEvent() != MC_RETURN_PENDING)
	{
		;
	}
	return MC_RETURN_PENDING;
}
