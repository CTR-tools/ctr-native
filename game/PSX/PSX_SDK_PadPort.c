#include "PSX_SDK_PadInternal.h"

s32 psxPadIntrCheck(void)
{
	struct PsxPadSioHw *sio = psxPadSioBase;

	if ((*(volatile u16 *)&sio->ctrl & 2u) != 0)
	{
		sio->ctrl = 0;
	}
	else
	{
		// NOTE(aalhendi): Keep the VSync-seen store out of the ctrl-clear
		// branch delay slot matching retail libpad.
		CTR_PSX_MEMORY_BARRIER();
		psxPadVSyncSeen = 1;
		if (psxPadPollTarget != 0)
		{
			if (psxPadPollState[0] < 150)
			{
				psxPadPollState[0]++;
			}
		}
		if (psxPadPortMax == 0)
		{
			if (psxPadPollState[1] < 150)
			{
				psxPadPollState[1]++;
			}
		}
		if (psxPadComActive != 0)
		{
			s32 port = psxPadPollTarget;
			s32 maxPort = psxPadPortMax;
			u32 portShift = (u32)port << 4;

			if (port <= maxPort)
			{
				u32 slotOff = (portShift - (u32)port) << 4;
				struct PsxPadSlot *slot = (struct PsxPadSlot *)(void *)((u8 *)psxPadRootSlots + slotOff);

				psxPadPortBusy = 0;
				psxPadPollCur = port;
				if (psxPadStartPort(slot) == 0)
				{
					psxPadEndComCb(0xffff);
				}
				psxPadStepState = 0;
				while (psxPadPollCur <= psxPadPortMax)
				{
					psxPadStepPort(&psxPadRootSlots[psxPadPollCur]);
				}
				*(volatile u16 *)&psxPadSioBase->baud = 0x88u;
			}
		}
	}
	return 0;
}

s32 psxPadStartPort(struct PsxPadSlot *slot)
{
	*(volatile u16 *)&psxPadSioBase->ctrl = 0x40u;
	*(volatile u16 *)&psxPadSioBase->ctrl = 0;
	psxPadSioBase->mode = 0x0du;
	*(volatile u16 *)&psxPadSioBase->baud = 0x88u;
	_padStartWait(slot->mtapType == 8 ? 80u : 145u);
	{
		// NOTE(aalhendi): Pin the SIO base pointer in $a0 so the port-select
		// ctrl value takes $v1 matching retail libpad.
		register struct PsxPadSioHw *sio CTR_PSX_REGISTER("$4") = psxPadSioBase;

		*(volatile u16 *)&sio->ctrl = psxPadPollCur != 0 ? 0x3003u : 0x1003u;
	}
	{
		// NOTE(aalhendi): Materialize psxPadPortSubCount in $v1 ahead of the
		// sub-slot drain loop and copy into $s1 inside the loop matching retail.
		register s32 *sub0 CTR_PSX_REGISTER("$3") = psxPadPortSubCount;

		if (psxPadPortSubCount[psxPadPollCur] >= 0)
		{
			CTR_PSX_KEEP_VALUE(sub0);
			if (psxPadPortSubCount[psxPadPollCur] > 0)
			{
				register s32 *subPtr CTR_PSX_REGISTER("$17") = sub0;

				CTR_PSX_KEEP_VALUE(subPtr);
				do
				{
					s32 idx = --subPtr[psxPadPollCur];

					psxPadRecvAutoCb(&slot->subSlots[idx]);
				} while (subPtr[psxPadPollCur] > 0);
			}
			{
				// NOTE(aalhendi): Load psxPadPollCur into $v0 before
				// psxPadPortSubCount into $v1 to fill the load-delay slot.
				register s32 cur CTR_PSX_REGISTER("$2") = psxPadPollCur;
				register s32 *sub1 CTR_PSX_REGISTER("$3");

				CTR_PSX_KEEP_VALUE(cur);
				sub1 = psxPadPortSubCount;
				CTR_PSX_ORDER_VALUES(cur, sub1);
				if (sub1[cur] == 0)
				{
					sub1[cur] = -1;
					psxPadRecvAutoCb(slot);
					psxPadShiftFlagsCb(slot);
				}
			}
		}
	}
	if ((psxPadSioBase->stat & 0x200u) != 0)
	{
		*(volatile u16 *)&psxPadSioBase->ctrl |= 0x10u;
		if ((psxPadSioBase->stat & 0x200u) != 0)
		{
			while (_padCheckWait() == 0)
			{
			}
			psxPadSioBase->data = 1;
			_padStartWait(2000u);
			if (psxPadWaitAck() == 0)
			{
				return 0;
			}
			psxPadWaitRxRdy();
			(void)psxPadSioBase->data;
			_padStartWait(430u);
			while ((*psxPadIrqRegs & 0x80u) == 0)
			{
				if (_padCheckWait() != 0)
				{
					return 0;
				}
			}
			psxPadSioBase->data = 0x42u;
			_padStartWait(60u);
			if (psxPadWaitAck() == 0)
			{
				return 0;
			}
			psxPadWaitRxRdy();
			(void)psxPadSioBase->data;
			_padStartWait(430u);
			while ((*psxPadIrqRegs & 0x80u) == 0)
			{
				if (_padCheckWait() != 0)
				{
					return 0;
				}
			}
			psxPadSioBase->data = 1;
			_padStartWait(60u);
			if (psxPadWaitAck() == 0)
			{
				return 0;
			}
			psxPadWaitRxRdy();
			(void)psxPadSioBase->data;
			return 0;
		}
		*psxPadIrqRegs = ~0x80u;
	}
	if (slot->unk50 != 0 && slot->flag55 != 0)
	{
		return 0;
	}
	return 1;
}

void psxPadStepPort(struct PsxPadSlot *slot)
{
	s32 res;

	res = psxPadStepTable[psxPadPortBusy++](slot);
	if (res >= 0)
	{
		if (psxPadPortBusy != 0)
		{
			if (psxPadPortBusy != 3 || slot->rxBuf[0] != 0x80u)
			{
				_padStartWait(60u);
				if (psxPadWaitAck() == 0)
				{
					psxPadEndComCb(-3);
				}
			}
		}
		if (psxPadPortBusy >= 5)
		{
			psxPadPortBusy--;
		}
	}
	else
	{
		psxPadEndComCb(res);
	}
}

s32 psxPadTransStart(struct PsxPadSlot *slot, s32 txByte)
{
	// NOTE(aalhendi): Pin slot ($s0), txByte ($s3), rx ($s1), and baud ($s2),
	// ordering $s0 ahead of $s3 to match retail's prologue save sequence.
	register struct PsxPadSlot *sl CTR_PSX_REGISTER("$16") = slot;
	register s32 tx CTR_PSX_REGISTER("$19") = txByte;
	register s32 rx CTR_PSX_REGISTER("$17");
	register s32 baud CTR_PSX_REGISTER("$18");

	CTR_PSX_KEEP_VALUE(sl);
	CTR_PSX_ORDER_VALUES(sl, tx);
	CTR_PSX_KEEP_VALUE(tx);
	if (tx < 0)
	{
		// NOTE(aalhendi): Hold the initial SIO data byte in $a0 across the
		// TX-ready poll and keep ~tx materialized in $v0 matching retail.
		register u32 raw CTR_PSX_REGISTER("$4") = psxPadSioBase->data;

		sl->recvBufLen = 0xffu;
		sl->txIdx = 1;
		sl->txBuf[0] = (u8)~tx;
		{
			struct PsxPadSioHw *sio = psxPadSioBase;

			CTR_PSX_KEEP_VALUE(raw);
			if ((sio->stat & 1u) == 0)
			{
				rx = raw & 0xffu;
				CTR_PSX_MEMORY_BARRIER();
				do
				{
				} while ((sio->stat & 1u) == 0);
			}
			else
			{
				rx = raw & 0xffu;
			}
		}
		while (_padCheckWait() == 0)
		{
		}
		{
			register u32 inv CTR_PSX_REGISTER("$2") = (u32)~tx;

			CTR_PSX_KEEP_VALUE(inv);
			psxPadSioBase->data = (u8)inv;
		}
		return rx;
	}
	{
		// NOTE(aalhendi): Keep rxBuf[0] signed for sra $v0, $v0, 4 and load 8
		// into $v1 in the byte-load delay slot matching retail libpad.
		s32 b0 = sl->rxBuf[0];
		register s32 eight CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(b0);
		eight = 8;
		CTR_PSX_ORDER_VALUES(b0, eight);
		baud = 0x88;
		if ((b0 >> 4) == eight && sl->recvBufLen >= 9)
		{
			baud = 0x22;
		}
	}
	psxPadWaitLimit = 430;
	psxPadWaitStart = *(volatile u16 *)0x1f801120u;
	psxPadWaitMode = *(volatile u16 *)0x1f801124u;
	{
		// NOTE(aalhendi): Keep the RX-ready poll pointer in $v1 inside the
		// peeled wait loop matching retail libpad.
		struct PsxPadSioHw *sio = psxPadSioBase;
		register struct PsxPadSioHw *sio2 CTR_PSX_REGISTER("$3");

		if ((sio->stat & 2u) == 0)
		{
			sio2 = sio;
			do
			{
			} while ((sio2->stat & 2u) == 0);
		}
	}
	{
		// NOTE(aalhendi): Load psxPadSioBase ($v0) ahead of psxPadIrqRegs
		// ($v1) and keep raw in $a0 so andi $s1, $a0, 0xff fills the bnez slot.
		register struct PsxPadSioHw *sio CTR_PSX_REGISTER("$2") = psxPadSioBase;
		register volatile u32 *irq CTR_PSX_REGISTER("$3");
		register u32 raw CTR_PSX_REGISTER("$4");

		CTR_PSX_KEEP_VALUE(sio);
		irq = psxPadIrqRegs;
		CTR_PSX_ORDER_VALUES(sio, irq);
		raw = sio->data;
		*(volatile u16 *)&sio->baud = (u16)baud;
		CTR_PSX_KEEP_VALUE(raw);
		if ((*irq & 0x80u) == 0)
		{
			rx = raw & 0xffu;
			CTR_PSX_MEMORY_BARRIER();
			do
			{
				if (_padCheckWait() != 0)
				{
					return -20;
				}
			} while ((*psxPadIrqRegs & 0x80u) == 0);
		}
		else
		{
			rx = raw & 0xffu;
		}
	}
	psxPadSioBase->data = (u8)tx;
	if (baud == 0x22)
	{
		// NOTE(aalhendi): Pin irq ($v1) and sio ($a0) matching retail's ACK
		// clear sequence.
		register volatile u32 *irq CTR_PSX_REGISTER("$3") = psxPadIrqRegs;
		register struct PsxPadSioHw *sio CTR_PSX_REGISTER("$4") = psxPadSioBase;

		*irq = ~0x80u;
		*(volatile u16 *)&sio->ctrl |= 0x10u;
	}
	sl->txIdx++;
	sl->rxBuf[sl->recvBufLen] = (u8)rx;
	sl->recvBufLen++;
	// NOTE(aalhendi): Keep move $v0, $s1 ordered after the recvBufLen store.
	CTR_PSX_MEMORY_BARRIER();
	return rx;
}

s32 psxPadTransByte(struct PsxPadSlot *slot, s32 txByte)
{
	// NOTE(aalhendi): Pin slot ($s0), txByte ($s3), baud ($s1), and rx ($s2),
	// ordering $s0 ahead of $s3 to match retail's prologue save sequence.
	register struct PsxPadSlot *sl CTR_PSX_REGISTER("$16") = slot;
	register s32 tx CTR_PSX_REGISTER("$19") = txByte;
	register s32 baud CTR_PSX_REGISTER("$17");
	register s32 rx CTR_PSX_REGISTER("$18");

	CTR_PSX_KEEP_VALUE(sl);
	CTR_PSX_ORDER_VALUES(sl, tx);
	CTR_PSX_KEEP_VALUE(tx);
	{
		// NOTE(aalhendi): Keep rxBuf[0] signed for sra $v0, $v0, 4 and load 8
		// into $v1 in the byte-load delay slot matching retail libpad.
		s32 b0 = sl->rxBuf[0];
		register s32 eight CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(b0);
		eight = 8;
		CTR_PSX_ORDER_VALUES(b0, eight);
		baud = 0x88;
		if ((b0 >> 4) == eight && sl->recvBufLen >= 9)
		{
			baud = 0x22;
		}
	}
	while ((psxPadSioBase->stat & 2u) == 0)
	{
	}
	_padStartWait(400u);
	{
		// NOTE(aalhendi): Keep sio loaded ahead of sio->data ($v0) and
		// recvBufLen so andi $s2, $v0, 0xff fills the bnez delay slot.
		struct PsxPadSioHw *sio = psxPadSioBase;
		register u32 raw CTR_PSX_REGISTER("$2");
		u8 rlen;

		CTR_PSX_KEEP_VALUE(sio);
		raw = sio->data;
		CTR_PSX_KEEP_VALUE(raw);
		rlen = sl->recvBufLen;
		CTR_PSX_ORDER_VALUES(raw, rlen);
		rx = raw & 0xff;
		if (rlen != 0 || (rx >> 4) != 8)
		{
			*(volatile u16 *)&sio->baud = (u16)baud;
		}
		else
		{
			*(volatile u16 *)&sio->baud = 0x22u;
		}
	}
	{
		// NOTE(aalhendi): Hoist the root-counter 2 MMIO addresses, wrap
		// constant, IRQ pointer, and wait window into retail's exact
		// temporary registers across the ACK wait loop.
		register volatile u32 *irq0 CTR_PSX_REGISTER("$3") = psxPadIrqRegs;

		if ((*irq0 & 0x80u) == 0)
		{
			register volatile u16 *rcntMode CTR_PSX_REGISTER("$7") = (volatile u16 *)0x1f801124u;
			register volatile u16 *rcntVal CTR_PSX_REGISTER("$9") = (volatile u16 *)0x1f801120u;
			register volatile u16 *rcntTgt CTR_PSX_REGISTER("$6") = (volatile u16 *)0x1f801128u;
			register s32 wrap CTR_PSX_REGISTER("$10") = 0x10000;
			register volatile u32 *irq CTR_PSX_REGISTER("$8") = irq0;
			register s32 start CTR_PSX_REGISTER("$4");
			register s32 limit CTR_PSX_REGISTER("$5");

			CTR_PSX_KEEP_VALUE(wrap);
			CTR_PSX_ORDER_VALUES(rcntTgt, wrap);
			CTR_PSX_ORDER_VALUES(wrap, irq);
			CTR_PSX_KEEP_VALUE(irq);
			CTR_PSX_MEMORY_BARRIER();
			start = psxPadWaitStart;
			limit = psxPadWaitLimit;
			CTR_PSX_ORDER_VALUES(start, limit);
			do
			{
				register u32 rawCur CTR_PSX_REGISTER("$2");
				register s32 cur CTR_PSX_REGISTER("$3");

				(void)*rcntMode;
				rawCur = *rcntVal;
				CTR_PSX_KEEP_VALUE(rawCur);
				cur = (s32)(rawCur & 0xffffu);
				if (cur < start)
				{
					if (*rcntTgt != 0)
					{
						cur += *rcntTgt;
					}
					else
					{
						cur += wrap;
					}
				}
				{
					register u32 modeVal CTR_PSX_REGISTER("$2") = *rcntMode;

					modeVal &= 0x200u;
					if (modeVal != 0)
					{
						register s32 diff CTR_PSX_REGISTER("$2") = cur - start;

						if (diff >= limit)
						{
							return -2;
						}
					}
					else
					{
						register s32 diff CTR_PSX_REGISTER("$2") = cur - start;

						if ((diff >> 3) >= limit)
						{
							return -2;
						}
					}
				}
			} while ((*irq & 0x80u) == 0);
		}
	}
	if (sl->mtapType != 8 && psxPadPortBusy == 2)
	{
		_padStartWait(60u);
		while (_padCheckWait() == 0)
		{
		}
	}
	psxPadSioBase->data = (u8)tx;
	if (psxPadPortBusy == 3 && rx == 0x80)
	{
		// NOTE(aalhendi): Pin irq ($v1) and sio ($a0) matching retail's ACK
		// clear sequence.
		register volatile u32 *irq CTR_PSX_REGISTER("$3") = psxPadIrqRegs;
		register struct PsxPadSioHw *sio CTR_PSX_REGISTER("$4") = psxPadSioBase;

		*irq = ~0x80u;
		*(volatile u16 *)&sio->ctrl |= 0x10u;
	}
	sl->txIdx++;
	if (sl->recvBufLen != 0xffu)
	{
		// NOTE(aalhendi): Retail reloads recvBufLen into $v1 before indexing
		// rxBuf; qualify the read as volatile so GCC preserves the reload.
		register u32 idx CTR_PSX_REGISTER("$3") = *(volatile u8 *)&sl->recvBufLen;

		CTR_PSX_KEEP_VALUE(idx);
		sl->rxBuf[idx] = (u8)rx;
	}
	sl->recvBufLen++;
	return rx;
}

void psxPadWaitRxRdy(void)
{
	while ((psxPadSioBase->stat & 2u) == 0)
	{
	}
}
