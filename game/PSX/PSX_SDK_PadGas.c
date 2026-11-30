#include "PSX_SDK_PadInternal.h"

void PadInitMtap(unsigned char *buf1, unsigned char *buf2)
{
	// NOTE(aalhendi): Pin loop counters and the 0xff fill byte so GCC keeps
	// the outer/inner induction variables and GIV bases matching retail libpad.
	register s32 port CTR_PSX_REGISTER("$14");
	register s32 sub CTR_PSX_REGISTER("$10");
	s32 j;
	register u8 ff CTR_PSX_REGISTER("$12");
	struct PsxPadSlot *base;
	struct PsxPadSlot *root;
	struct PsxPadSlot *slot;
	s32 *status;

	psxPadComActive = 0;
	psxPadMtapMode = 1;
	_mtapInit();
	port = 0;
	ff = 0xff;
	CTR_PSX_KEEP_VALUE(port);
	CTR_PSX_KEEP_VALUE(ff);
	// NOTE(aalhendi): Keep the base slot pointer materialized before loading
	// psxPadPortStatus so GCC emits lw v0,-14432(v0) / move t3,v0 matching retail.
	base = psxPadRootSlots;
	CTR_PSX_KEEP_VALUE(base);
	status = psxPadPortStatus;
	CTR_PSX_ORDER_VALUES(status, base);
	root = base;
	root[0].recvBuf = buf1;
	root[1].recvBuf = buf2;
	do
	{
		// NOTE(aalhendi): Pin the root actAlign cursor in $a1 matching retail.
		register u8 *align CTR_PSX_REGISTER("$5") = root->actAlign;

		root->parent = root;
		root->recvBuf[0] = ff;
		root->recvBuf[1] = 0;
		*status = 0;
		for (j = 5; j >= 0; j--)
		{
			*align++ = ff;
		}
		slot = root->subSlots;
		{
			// NOTE(aalhendi): Pin the inner buffer byte offsets in $t1/$a3
			// matching retail libpad's stride registers.
			register s32 txOff CTR_PSX_REGISTER("$9");
			register s32 rxOff CTR_PSX_REGISTER("$7");

			sub = 0;
			CTR_PSX_KEEP_VALUE(sub);
			txOff = 3;
			rxOff = 2;
			do
			{
				u8 *subAlign;

				slot->parent = root;
				slot->recvBuf = root->recvBuf + rxOff;
				// NOTE(aalhendi): Keep the recvBuf store ahead of the byte
				// flag writes so GCC reloads slot->recvBuf for the 0xff/0 write.
				CTR_PSX_MEMORY_BARRIER();
				slot->flag56 = ff;
				slot->cmdLen = 0;
				slot->actLen = 0;
				slot->recvBuf[0] = ff;
				slot->recvBuf[1] = 0;
				slot->rxBuf = root->rxBuf + rxOff;
				slot->txBuf = root->txBuf + txOff;
				subAlign = slot->actAlign;
				for (j = 5; j >= 0; j--)
				{
					*subAlign++ = ff;
				}
				txOff += 8;
				rxOff += 8;
				sub++;
				// NOTE(aalhendi): Observe sub ahead of slot++ so GCC places
				// addiu t0,t0,240 in the inner loop branch delay slot.
				CTR_PSX_OBSERVE_VALUE(sub);
				slot++;
			} while (sub < 4);
		}
		status++;
		port++;
		// NOTE(aalhendi): Observe port ahead of root++ so GCC places
		// addiu t3,t3,240 in the outer loop branch delay slot.
		CTR_PSX_OBSERVE_VALUE(port);
		root++;
	} while (port < 2);
	psxPadComActive = 1;
	// NOTE(aalhendi): Keep the active-flag store ordered before the epilogue
	// loads matching retail libpad.
	CTR_PSX_MEMORY_BARRIER();
}

void PadStartCom(void)
{
	psxPadComActive = 0;
	EnterCriticalSection();
	SysDeqIntRP(2, psxPadIntrNode);
	SysEnqIntRP(2, psxPadIntrNode);
	{
		volatile u32 *reg = psxIntrRegBase;

		reg[0] = (u32)-2;
		reg[1] |= 1u;
	}
	ChangeClearRCnt(3, 0);
	ExitCriticalSection();
	psxPadResetSlot(psxPadRootSlots);
	psxPadResetSlot(psxPadRootSlots + 1);
	{
		// NOTE(aalhendi): Keep the base pointer materialized before the two
		// zero stores so GCC emits sw $0,4(v0) / sw $0,0(v0) instead of
		// shifting the base to &psxPadPollState[1].
		s32 *state = psxPadPollState;

		CTR_PSX_KEEP_VALUE(state);
		state[1] = 0;
		state[0] = 0;
	}
	psxPadComActive = 1;
	// NOTE(aalhendi): Keep the active-flag store ordered before the epilogue
	// loads matching retail libpad.
	CTR_PSX_MEMORY_BARRIER();
}

void _padStartWait(u32 limit)
{
	psxPadWaitLimit = (s32)limit;
	psxPadWaitStart = *(volatile u16 *)0x1f801120;
}
