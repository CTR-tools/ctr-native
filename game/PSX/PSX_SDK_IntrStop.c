#include "PSX_SDK_IntrInternal.h"

int StopCallback(void)
{
	return psxIntrJtb->stop();
}
