#include <common.h>

u32 memcardStatusFlags CTR_PSX_MATCH_SECTION(".sbss.memcardStatusFlags") = 0;

void MEMCARD_CloseCard(void)
{
	// This function was copy/pasted by Naughty Dog,
	// psx\sample\memcard\CARD\CARD.C lines 355 to 365

	StopCARD();
	EnterCriticalSection();
	CloseEvent(SwCARD_EvSpIOE);
	CloseEvent(SwCARD_EvSpERROR);
	CloseEvent(SwCARD_EvSpTIMOUT);
	CloseEvent(SwCARD_EvSpNEW);
	CloseEvent(HwCARD_EvSpIOE);
	CloseEvent(HwCARD_EvSpERROR);
	CloseEvent(HwCARD_EvSpTIMOUT);
	CloseEvent(HwCARD_EvSpNEW);
	ExitCriticalSection();

	return;
}
