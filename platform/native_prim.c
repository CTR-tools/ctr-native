#include <platform/graphics/native_order.h>

void AddPrim(void *ot, void *p)
{
	if (SceneOrder_Push(ot, p))
	{
		return;
	}
	u32 otTag = CTR_GPU_ReadTagWord(ot);
	u32 primTag = CTR_GPU_ReadTagWord(p);

	CTR_GPU_WriteTagWord(p, CtrGpu_PackOTTag(otTag, primTag & 0xff000000u));
	CTR_GPU_WriteTagWord(ot, CtrGpu_PrimToOTLink24(p));
}
