#include <macros.h>

extern volatile u16 *psxSpuRegs;
extern int printf(const char *fmt, ...);

s32 SpuSetIRQ(s32 on_off)
{
	u32 count;

	if (on_off == 0 || on_off == 3)
	{
		psxSpuRegs[213] &= (u16)~0x40;
		count = 0;
		while ((psxSpuRegs[213] & 0x40) != 0)
		{
			if (++count > 3840)
			{
				printf("SPU:T/O [%s]\n", "wait (IRQ/ON)");
				return -1;
			}
		}
	}
	if (on_off == 1 || on_off == 3)
	{
		psxSpuRegs[213] |= 0x40;
		count = 0;
		while ((psxSpuRegs[213] & 0x40) == 0)
		{
			if (++count > 3840)
			{
				printf("SPU:T/O [%s]\n", "wait (IRQ/OFF)");
				return -1;
			}
		}
	}
	return on_off;
}
