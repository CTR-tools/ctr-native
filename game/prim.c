#include <common.h>

void GetPrimitiveMem(void **ppPrim, u32 primSize)
{
	struct DB *backBuffer = sdata->gGT->backBuffer;
	if (backBuffer->primMem.cursor <= backBuffer->primMem.guardEnd)
	{
		*ppPrim = backBuffer->primMem.cursor;

		backBuffer->primMem.cursor = (void *)((u32)backBuffer->primMem.cursor + primSize);

		((Tag *)*ppPrim)->bits.size = (primSize - sizeof(Tag)) / sizeof(u32);
	}
	else
	{
		*ppPrim = nullptr;
	}
}

void AddPrimitive(void *pPrim, void *pOt)
{
	AddPrim(pOt, pPrim);
}
