#include <common.h>

void MEMCARD_InitCard(void)
{
	EnterCriticalSection();
	SwCARD_EvSpIOE = OpenEvent(SwCARD, EvSpIOE, EvMdNOINTR, NULL);
	SwCARD_EvSpERROR = OpenEvent(SwCARD, EvSpERROR, EvMdNOINTR, NULL);
	SwCARD_EvSpTIMOUT = OpenEvent(SwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
	SwCARD_EvSpNEW = OpenEvent(SwCARD, EvSpNEW, EvMdNOINTR, NULL);
	HwCARD_EvSpIOE = OpenEvent(HwCARD, EvSpIOE, EvMdNOINTR, NULL);
	HwCARD_EvSpERROR = OpenEvent(HwCARD, EvSpERROR, EvMdNOINTR, NULL);
	HwCARD_EvSpTIMOUT = OpenEvent(HwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
	HwCARD_EvSpNEW = OpenEvent(HwCARD, EvSpNEW, EvMdNOINTR, NULL);
	EnableEvent(SwCARD_EvSpIOE);
	EnableEvent(SwCARD_EvSpERROR);
	EnableEvent(SwCARD_EvSpTIMOUT);
	EnableEvent(SwCARD_EvSpNEW);
	EnableEvent(HwCARD_EvSpIOE);
	EnableEvent(HwCARD_EvSpERROR);
	EnableEvent(HwCARD_EvSpTIMOUT);
	EnableEvent(HwCARD_EvSpNEW);
	ExitCriticalSection();
	InitCARD(0);
	StartCARD();
	_bu_init();
	memcardStatusFlags = 1;
}
