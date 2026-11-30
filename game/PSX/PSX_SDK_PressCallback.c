#include <macros.h>

extern void *DMACallback(s32 dma, void *func);

void *DecDCToutCallback(void *func)
{
	return DMACallback(1, func);
}
