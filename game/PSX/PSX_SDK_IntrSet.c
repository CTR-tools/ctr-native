#include "PSX_SDK_IntrInternal.h"

void *setIntr(s32 irqArg, void (*funcArg)(void))
{
	// NOTE(aalhendi): Pin irq, func, callback table base, and slot pointer to
	// match retail libetc's prologue save order and register allocation.
	register s32 irq CTR_PSX_REGISTER("$17") = irqArg;
	register void (*func)(void) CTR_PSX_REGISTER("$18") = funcArg;
	register void (**table)(void) CTR_PSX_REGISTER("$5");
	register void (**slot)(void) CTR_PSX_REGISTER("$4");
	void (*old)(void);

	table = psxIntrEnv.callbacks;
	slot = &table[irq];
	old = *slot;
	// NOTE(aalhendi): Observe irq after loading old so GCC keeps irq in $s1
	// from prologue entry rather than deferring move s1,a0 into beq's delay slot.
	CTR_PSX_OBSERVE_VALUE(irq);
	if (func != old && psxIntrEnv.active != 0)
	{
		u32 savedMask;

		{
			volatile u16 *imask = psxIntrMaskReg;
			u16 rawMask = *imask;

			*imask = 0;
			savedMask = rawMask;
		}
		if (func != NULL)
		{
			*slot = func;
			savedMask |= (u32)(1 << irq);
			psxIntrEnv.mask |= (u16)(1 << irq);
		}
		else
		{
			// NOTE(aalhendi): Pin the inverted bitmask in $v0 and forget func's
			// zero value so GCC emits sw zero,0(a0) and loads mask into $v1.
			register u32 clrMask CTR_PSX_REGISTER("$2") = ~(1u << irq);

			CTR_PSX_FORGET_VALUE(func);
			*slot = NULL;
			savedMask &= clrMask;
			psxIntrEnv.mask &= (u16)clrMask;
		}
		if (irq == 0)
		{
			ChangeClearPAD(func == NULL);
			ChangeClearRCnt(3, func == NULL);
		}
		if (irq == 4)
		{
			ChangeClearRCnt(0, func == NULL);
		}
		if (irq == 5)
		{
			ChangeClearRCnt(1, func == NULL);
		}
		if (irq == 6)
		{
			ChangeClearRCnt(2, func == NULL);
		}
		*psxIntrMaskReg = (u16)savedMask;
	}
	return (void *)old;
}
