#include "PSX_SDK_IntrInternal.h"

int CheckCallback(void)
{
	return psxIntrEnv.inTrap;
}

u32 SetIntrMask(u32 mask)
{
	// NOTE(aalhendi): Read I_MASK through a non-volatile u16 pointer so GCC
	// emits a single lhu without a trailing andi 0xffff zero-extension.
	u16 *reg = (u16 *)(void *)psxIntrMaskReg;
	u32 prev = *reg;

	*reg = (u16)mask;
	return prev;
}

struct PsxIntrEnv *startIntr(void)
{
	if (psxIntrEnv.active != 0)
	{
		return NULL;
	}
	{
		volatile u16 *stat = psxIntrStatReg;
		volatile u16 *imask = psxIntrMaskReg;

		*imask = 0;
		*stat = *imask;
		*psxIntrDpcrReg = 0x33333333u;
	}
	psxIntrZeroWords(&psxIntrEnv, 1050);
	if (setjmp(psxIntrEnv.jmpBuf) != 0)
	{
		trapIntr();
	}
	psxIntrEnv.jmpBuf[1] = (u32)&psxIntrEnv.stack[1004];
	HookEntryInt(psxIntrEnv.jmpBuf);
	psxIntrEnv.active = 1;
	psxIntrJtb->setVsync = (void *(*)(s32, void (*)(void)))startIntrVSync();
	{
		void *dma = startIntrDMA();
		// NOTE(aalhendi): Load psxIntrJtb into $a0 matching retail libetc
		// ahead of the _96_remove() call.
		register struct PsxIntrJumpTable *jtb CTR_PSX_REGISTER("$4") = psxIntrJtb;

		jtb->setDma = (void *(*)(s32, void (*)(void)))dma;
	}
	_96_remove();
	ExitCriticalSection();
	return &psxIntrEnv;
}

void trapIntr(void)
{
	// NOTE(aalhendi): Keep &psxIntrEnv in $s1 so pending takes $s0 and the
	// dispatch loop reuses $s1/$s2/$s3/$s4 matching retail libetc.
	register struct PsxIntrEnv *env CTR_PSX_REGISTER("$17") = &psxIntrEnv;
	u16 pending;

	if (env->active == 0)
	{
		printf("unexpected interrupt(%04x)\n", *psxIntrStatReg);
		ReturnFromException();
	}
	{
		// NOTE(aalhendi): Load I_STAT and env->mask ahead of setting inTrap,
		// then read I_MASK non-volatilely so GCC omits redundant 16-bit masks.
		register u16 *stat CTR_PSX_REGISTER("$4") = (u16 *)(void *)psxIntrStatReg;
		register u32 m CTR_PSX_REGISTER("$3") = env->mask;
		u32 p;

		CTR_PSX_KEEP_VALUE(stat);
		CTR_PSX_KEEP_VALUE(m);
		env->inTrap = 1;
		CTR_PSX_MEMORY_BARRIER();
		{
			register u16 *imask CTR_PSX_REGISTER("$2") = (u16 *)(void *)psxIntrMaskReg;
			u32 sv = *stat;
			u32 kv = *imask;

			CTR_PSX_ORDER_VALUES(kv, sv);
			p = kv & (m & sv);
		}
		pending = (u16)p;
		if (p != 0)
		{
			// NOTE(aalhendi): Pin the shift base 1 in $s3 and callback table
			// base in $s4 across the nested dispatch loop matching retail.
			register s32 bit1 CTR_PSX_REGISTER("$19") = 1;
			register void (**cbBase)(void) CTR_PSX_REGISTER("$20") = env->callbacks;

			CTR_PSX_KEEP_VALUE(bit1);
			CTR_PSX_KEEP_VALUE(cbBase);
			do
			{
				s32 i = 0;

				if (pending != 0)
				{
					// NOTE(aalhendi): Pin the walking callback pointer in $s2
					// so loop index i takes $s1 matching retail libetc.
					register void (**cb)(void) CTR_PSX_REGISTER("$18") = cbBase;

					for (; pending != 0 && i < 11; i++)
					{
						if (pending & 1)
						{
							*psxIntrStatReg = (u16) ~(bit1 << i);
							if (*cb != NULL)
							{
								(*cb)();
							}
						}
						cb++;
						// NOTE(aalhendi): Keep cb increment ahead of pending >>= 1
						// so GCC places addiu s1,s1,1 in the bnez delay slot.
						CTR_PSX_OBSERVE_VALUE(cb);
						pending >>= 1;
					}
				}
				{
					// NOTE(aalhendi): Pin and order the I_STAT, env->mask, and
					// I_MASK reloads so GCC emits the exact retail poll sequence.
					register u16 *stat2 CTR_PSX_REGISTER("$4") = (u16 *)(void *)psxIntrStatReg;
					register u32 m2 CTR_PSX_REGISTER("$3") = psxIntrEnv.mask;
					register u16 *imask2 CTR_PSX_REGISTER("$2") = (u16 *)(void *)psxIntrMaskReg;
					u32 sv2;
					u32 kv2;

					CTR_PSX_KEEP_VALUE(stat2);
					CTR_PSX_KEEP_VALUE(m2);
					CTR_PSX_ORDER_VALUES(imask2, m2);
					sv2 = *stat2;
					kv2 = *imask2;
					CTR_PSX_ORDER_VALUES(kv2, sv2);
					p = kv2 & (m2 & sv2);
					pending = (u16)p;
				}
			} while (p != 0);
		}
	}
	{
		volatile u16 *stat = psxIntrStatReg;
		volatile u16 *imask = psxIntrMaskReg;

		if ((*stat & *imask) != 0)
		{
			if (psxIntrTimeoutCount++ > 2048)
			{
				// NOTE(aalhendi): Keep the format pointer materialized ahead of
				// the I_STAT/I_MASK loads matching retail libetc.
				const char *fmt = "intr timeout(%04x:%04x)\n";

				CTR_PSX_KEEP_VALUE(fmt);
				printf(fmt, *stat, *imask);
				psxIntrTimeoutCount = 0;
				*psxIntrStatReg = 0;
			}
		}
		else
		{
			psxIntrTimeoutCount = 0;
		}
	}
	psxIntrEnv.inTrap = 0;
	ReturnFromException();
}

struct PsxIntrEnv *stopIntr(void)
{
	if (psxIntrEnv.active == 0)
	{
		return NULL;
	}
	EnterCriticalSection();
	{
		// NOTE(aalhendi): Keep I_MASK in $v0 and load I_STAT before storing
		// savedDpcr so GCC fills the lw load-delay slot matching retail libetc.
		register volatile u16 *imask CTR_PSX_REGISTER("$2") = psxIntrMaskReg;
		volatile u32 *dpcr = psxIntrDpcrReg;
		u32 savedDpcr;
		volatile u16 *stat;

		psxIntrEnv.savedMask = *imask;
		savedDpcr = *dpcr;
		stat = psxIntrStatReg;
		CTR_PSX_ORDER_VALUES(stat, savedDpcr);
		psxIntrEnv.savedDpcr = savedDpcr;
		*imask = 0;
		*stat = *imask;
	}
	*psxIntrDpcrReg &= 0x77777777u;
	ResetEntryInt();
	psxIntrEnv.active = 0;
	return &psxIntrEnv;
}

struct PsxIntrEnv *restartIntr(void)
{
	if (psxIntrEnv.active != 0)
	{
		return NULL;
	}
	HookEntryInt(psxIntrEnv.jmpBuf);
	psxIntrEnv.active = 1;
	*psxIntrMaskReg = psxIntrEnv.savedMask;
	*psxIntrDpcrReg = psxIntrEnv.savedDpcr;
	ExitCriticalSection();
	return &psxIntrEnv;
}

typedef u32 PsxIntrZeroWord CTR_MAY_ALIAS;

void psxIntrZeroWords(void *dst, s32 count)
{
	if (count != 0)
	{
		PsxIntrZeroWord *out = (PsxIntrZeroWord *)dst;
		// NOTE(aalhendi): Keep the decremented counter in $v0 so -1 takes $v1
		// matching retail libetc.
		register s32 n CTR_PSX_REGISTER("$2") = count - 1;

		do
		{
			*out++ = 0;
		} while (--n != -1);
	}
}
