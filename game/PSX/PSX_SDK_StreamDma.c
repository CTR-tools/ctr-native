#include <common.h>

extern volatile u8 *psxStCdReg0;
extern volatile u32 *psxStDpcr;
extern volatile u32 *psxStDicr;
#if !defined(CTR_NATIVE)
extern int printf(const char *fmt, ...);
#endif

void psxStCopyWords(u32 *dst, const u32 *src, u32 count, s32 unused)
{
	u32 i;

	(void)unused;
	for (i = 0; i < count; i++)
	{
		*dst++ = *src++;
	}
}

void psxStStartDma(u32 ch, void *madr, u32 bcrHi, u32 bcrLo, u32 chcr, u32 irqEnable, u32 unused)
{
	u32 dummy;
	// NOTE(aalhendi): Pin the DMA channel register pointer in $a1 so MADR/BCR
	// and CHCR writes match retail libcd's streaming DMA starter.
	register volatile u32 *dmaReg CTR_PSX_REGISTER("$5");
	u8 irqFlag = (u8)irqEnable;
	u32 timeout = 0;

	(void)unused;
	while ((*(volatile u32 *)(0x1f801088u + (ch << 4)) & 0x01000000u) != 0u)
	{
		if (timeout == 0x10000u)
		{
			printf("DMA STATUS ERROR %x\n", *(volatile u32 *)(0x1f801088u + (ch << 4)));
			break;
		}
		timeout++;
	}
	{
		// NOTE(aalhendi): Pin the DICR byte pointer in $v1 and updated mask in
		// $v0 so the enable/disable branches share the final sb store.
		register volatile u8 *dicrByte CTR_PSX_REGISTER("$3");
		register u32 val CTR_PSX_REGISTER("$2");

		if (irqFlag == 1u)
		{
			dicrByte = (volatile u8 *)psxStDicr;
			val = dicrByte[2] | (1u << ch);
		}
		else
		{
			dicrByte = (volatile u8 *)psxStDicr;
			val = dicrByte[2] & ~(1u << ch);
		}
		dicrByte[2] = (u8)val;
	}
	*(volatile u32 *)&dummy = *psxStDicr;
	// NOTE(aalhendi): Keep the DICR readback store ahead of DPCR/DMA setup
	// matching retail libcd.
	CTR_PSX_MEMORY_BARRIER();
	{
		// NOTE(aalhendi): Keep the DPCR bit shift in $a2, mask in $v1, base
		// pointer in $a0, and DMA base in $a1 so the shift/addiu sequence and
		// BCR schedule match retail libcd.
		register u32 shift CTR_PSX_REGISTER("$6") = ch << 2;
		register u32 dpcrBit CTR_PSX_REGISTER("$3");
		register u32 dmaBase CTR_PSX_REGISTER("$5");
		register volatile u32 *dpcr CTR_PSX_REGISTER("$4");
		register u32 dpcrVal CTR_PSX_REGISTER("$6");

		CTR_PSX_KEEP_VALUE(shift);
		shift += 3u;
		CTR_PSX_KEEP_VALUE(shift);
		dpcrBit = 1u << shift;
		CTR_PSX_KEEP_VALUE(dpcrBit);
		dmaBase = 0x1f801080u;
		CTR_PSX_KEEP_VALUE(dmaBase);
		dmaReg = (volatile u32 *)((ch << 4) + dmaBase);
		CTR_PSX_KEEP_VALUE(dmaReg);
		dpcr = psxStDpcr;
		CTR_PSX_KEEP_VALUE(dpcr);
		dpcrVal = *dpcr;
		dpcrVal |= dpcrBit;
		*dpcr = dpcrVal;
		*dmaReg++ = (u32)madr;
		*dmaReg++ = (bcrHi << 16) | bcrLo;
	}
	while ((*psxStCdReg0 & 0x40u) == 0u)
	{
	}
	*dmaReg = chcr;
	*(volatile u32 *)&dummy = *dmaReg;
	// NOTE(aalhendi): Keep the dummy CHCR readback store ahead of callee-saved
	// restores matching retail libcd.
	CTR_PSX_MEMORY_BARRIER();
}
