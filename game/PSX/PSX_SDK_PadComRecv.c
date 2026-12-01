#include "PSX_SDK_PadInternal.h"

s32 _padComRecvHeader(struct PsxPadSlot *slot)
{
	s32 mtap = 0;
	s32 rx;

	if (psxPadMtapMode != 0)
	{
		// NOTE(aalhendi): Keep rxBuf[0] signed for sra $v0, $v0, 4 and load 8
		// into $v1 in the byte-load delay slot matching retail libpad.
		s32 b0 = slot->rxBuf[0];
		register s32 eight CTR_PSX_REGISTER("$3");

		CTR_PSX_KEEP_VALUE(b0);
		eight = 8;
		CTR_PSX_ORDER_VALUES(b0, eight);
		if ((b0 >> 4) == eight)
		{
			mtap = (slot->flag55 == 0);
		}
	}
	psxPadMtapActive = mtap;
	if (mtap == 0)
	{
		psxPadHeaderCb(slot);
	}
	rx = psxPadTransByte(slot, (u8)psxPadTxByteCb(slot, psxPadMtapActive));
	if (rx == 0x5a || rx == 0 || rx < 0)
	{
		return rx;
	}
	return -4;
}

static inline s32 psxPadWaitAck60(s32 lim)
{
	// NOTE(aalhendi): Sample root-counter 2 into $a1, then load IRQ ($v1) and
	// SIO ($a0) pointers before clearing the ACK IRQ and latching wait bounds,
	// matching retail libpad's inlined ACK-wait sequence.
	register s32 start CTR_PSX_REGISTER("$5") = *(volatile u16 *)0x1f801120u;
	register volatile u32 *irq CTR_PSX_REGISTER("$3");
	register struct PsxPadSioHw *sio CTR_PSX_REGISTER("$4");
	u16 st;

	CTR_PSX_KEEP_VALUE(start);
	irq = psxPadIrqRegs;
	CTR_PSX_ORDER_VALUES(start, irq);
	sio = psxPadSioBase;
	CTR_PSX_ORDER_VALUES(irq, sio);
	*irq = ~0x80u;
	st = sio->stat;
	psxPadWaitLimit = lim;
	psxPadWaitStart = start;
	if ((st & 0x80u) != 0)
	{
		// NOTE(aalhendi): Keep the pre-check branch separated from the timeout
		// poll loop matching retail libpad's peeled ACK wait.
		CTR_PSX_MEMORY_BARRIER();
		do
		{
			if (_padCheckWait() != 0)
			{
				return 0;
			}
		} while ((psxPadSioBase->stat & 0x80u) != 0);
	}
	*(volatile u16 *)&psxPadSioBase->ctrl |= 0x10u;
	return 1;
}

s32 psxPadComRecvData(struct PsxPadSlot *slot)
{
	// NOTE(aalhendi): Pin psxPadMtapActive in $s4 across all three transfer
	// loops so loop invariants match retail register assignments.
	register s32 mtap CTR_PSX_REGISTER("$20");
	s32 res;

	if (psxPadMtapActive != 0)
	{
		psxPadHeaderCb(slot);
	}
	mtap = psxPadMtapActive;
	if (mtap != 0)
	{
		s32 i;

		for (i = -1; i < 4; i++)
		{
			s32 lim60 = 60;

			if (--psxPadRecvBytes <= 0)
			{
				break;
			}
			if (i >= 0)
			{
				psxPadHeaderCb(&slot->subSlots[i]);
			}
			res = psxPadTransByte(slot, (u8)psxPadTxByteCb(slot, 1));
			if (res < 0)
			{
				return res;
			}
			if (psxPadWaitAck60(lim60) == 0)
			{
				return -3;
			}
		}
	}
	{
		struct PsxPadSlot *otherSlot = NULL;
		s32 otherPort = (psxPadPollCur == 0);

		if (psxPadRecvBytes >= 2)
		{
			// NOTE(aalhendi): Materialize psxPadPortSubCount in $v1 before
			// shifting otherPort into $v0, then sum as integer+base so addu
			// keeps retail's $v0, $v1 operand order in $s1.
			register s32 *subBase CTR_PSX_REGISTER("$3") = psxPadPortSubCount;
			register u32 byteOff CTR_PSX_REGISTER("$2");
			register s32 *subPtr CTR_PSX_REGISTER("$17");

			CTR_PSX_KEEP_VALUE(subBase);
			byteOff = (u32)otherPort << 2;
			CTR_PSX_ORDER_VALUES(subBase, byteOff);
			subPtr = (s32 *)(byteOff + (unsigned long)subBase);
			CTR_PSX_KEEP_VALUE(subPtr);
			do
			{
				s32 cnt = *subPtr;

				if (cnt < 0)
				{
					break;
				}
				if (cnt > 0)
				{
					otherSlot = &psxPadRootSlots[otherPort].subSlots[cnt] - 1;
					psxPadRecvAutoCb(otherSlot);
				}
				switch (*subPtr)
				{
				case 4:
					*subPtr = 3;
					break;
				case 3:
					psxPadRecvAutoCb(otherSlot - 1);
					*subPtr = 1;
					break;
				case 0:
				case 1:
					otherSlot = &psxPadRootSlots[otherPort];
					psxPadRecvAutoCb(otherSlot);
					psxPadShiftFlagsCb(otherSlot);
					*subPtr = -1;
					break;
				}
				res = psxPadTransStart(slot, (u8)psxPadTxByteCb(slot, mtap));
				if (res < 0)
				{
					return res;
				}
				if (psxPadWaitAck60(60) == 0)
				{
					return -3;
				}
			} while (--psxPadRecvBytes >= 2);
		}
	}
	if (--psxPadRecvBytes > 0)
	{
		// NOTE(aalhendi): Hoist the fast-baud constant ($s3), wait limit ($s1),
		// and root-counter 2 MMIO pointer ($s0) into the loop preheader
		// matching retail libpad.
		register s32 baudFast CTR_PSX_REGISTER("$19") = 0x22;
		register s32 lim60 CTR_PSX_REGISTER("$17") = 60;
		register volatile u16 *rcnt CTR_PSX_REGISTER("$16") = (volatile u16 *)0x1f801120u;

		do
		{
			res = psxPadTransStart(slot, (u8)psxPadTxByteCb(slot, mtap));
			if (res < 0)
			{
				return res;
			}
			{
				struct PsxPadSioHw *sio = psxPadSioBase;

				if (sio->baud != baudFast)
				{
					// NOTE(aalhendi): Sample root-counter 2 into $a0 ahead of
					// the ACK wait matching retail libpad's final receive loop.
					register s32 start CTR_PSX_REGISTER("$4") = *rcnt;
					volatile u32 *irq = psxPadIrqRegs;
					u16 st;
					s32 ack;

					*irq = ~0x80u;
					st = sio->stat;
					psxPadWaitLimit = lim60;
					psxPadWaitStart = start;
					if ((st & 0x80u) != 0)
					{
						// NOTE(aalhendi): Keep the pre-check branch separated
						// from the timeout poll loop matching retail libpad.
						CTR_PSX_MEMORY_BARRIER();
						do
						{
							if (_padCheckWait() != 0)
							{
								ack = 0;
								goto ack3_done;
							}
						} while ((psxPadSioBase->stat & 0x80u) != 0);
					}
					*(volatile u16 *)&psxPadSioBase->ctrl |= 0x10u;
					ack = 1;
				ack3_done:
					if (ack == 0)
					{
						return -3;
					}
				}
			}
		} while (--psxPadRecvBytes > 0);
	}
	while ((psxPadSioBase->stat & 2u) == 0)
	{
	}
	{
		// NOTE(aalhendi): Pin index ($v1), received byte ($v0), and rxBuf ($a0)
		// and sum as index+base so addu matches retail's $v1, $a0 operand order.
		register u32 idx CTR_PSX_REGISTER("$3") = slot->recvBufLen;
		register u32 val CTR_PSX_REGISTER("$2");
		register u8 *buf CTR_PSX_REGISTER("$4");

		slot->recvBufLen = (u8)(idx + 1);
		val = psxPadSioBase->data;
		buf = slot->rxBuf;
		CTR_PSX_ORDER_VALUES(val, buf);
		*(u8 *)(idx + (unsigned long)buf) = (u8)val;
	}
	psxPadEndComCb(0);
	return 0;
}
