#include <common.h>

void RenderBucket_InitDepthGTE(void)
{
	CTC2(0, 27);
	CTC2(0, 28);
	CTC2(FP_ONE / 3, 29);
	CTC2(0x400, 30);
}
