#include "PSX_SDK_PadInternal.h"

s32 psxPadIntrHandler(void)
{
	volatile u32 *irq = psxPadIrqRegs;

	if ((irq[1] & 1u) != 0 && (irq[0] & 1u) != 0)
	{
		if (psxPadVsyncUserCb != NULL)
		{
			psxPadVsyncUserCb();
		}
		return 1;
	}
	return 0;
}

s32 psxPadWaitAck(void)
{
	volatile u32 *irq = psxPadIrqRegs;
	struct PsxPadSioHw *sio = psxPadSioBase;

	*irq = ~0x80u;
	if ((sio->stat & 0x80u) != 0)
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
