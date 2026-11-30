#include <ctr_compiler.h>
#include <macros.h>

extern volatile u32 *psxDma0Madr;
extern volatile u32 *psxDma0Bcr;
extern volatile u32 *psxDma0Chcr;
extern volatile u32 *psxDma1Madr;
extern volatile u32 *psxDma1Bcr;
extern volatile u32 *psxDma1Chcr;
extern volatile u32 *psxMdecCmd;
extern volatile u32 *psxMdecCtrl;
extern volatile u32 *psxDmaDpcr;
extern u32 psxMdecQTable[];
extern u32 psxMdecIdctTable[];

extern int printf(const char *fmt, ...);

void psxDctResetHw(s32 mode);
void psxDctInHw(u32 *buf, u32 size);
void psxDctOutHw(u32 *buf, s32 size);
s32 psxDctInSyncHw(void);
s32 psxDctOutSyncHw(void);
u32 psxDctStatusHw(void);
s32 psxDctTimeoutHw(const char *msg);

void psxDctResetHw(s32 mode)
{
	switch (mode)
	{
	case 0:
		*psxMdecCtrl = 0x80000000u;
		*psxDma0Chcr = 0;
		*psxDma1Chcr = 0;
		*psxMdecCtrl = 0x60000000u;
		psxDctInHw(psxMdecQTable, 32);
		psxDctInHw(psxMdecIdctTable, 32);
		break;
	case 1:
		*psxMdecCtrl = 0x80000000u;
		*psxDma0Chcr = 0;
		*psxDma1Chcr = 0;
		(void)*psxDma1Chcr;
		*psxMdecCtrl = 0x60000000u;
		break;
	default:
		printf("MDEC_rest:bad option(%d)\n", mode);
		break;
	}
}

void psxDctInHw(u32 *buf, u32 size)
{
	psxDctInSyncHw();
	*psxDmaDpcr |= 0x88u;
	*psxDma0Madr = (u32)(buf + 1);
	*psxDma0Bcr = ((size >> 5) << 16) | 0x20u;
	*psxMdecCmd = *buf;
	*psxDma0Chcr = 0x01000201u;
}

void psxDctOutHw(u32 *buf, s32 size)
{
	psxDctOutSyncHw();
	*psxDmaDpcr |= 0x88u;
	*psxDma1Chcr = 0;
	*psxDma1Madr = (u32)buf;
	*psxDma1Bcr = (((u32)size >> 5) << 16) | 0x20u;
	*psxDma1Chcr = 0x01000200u;
}

s32 psxDctInSyncHw(void)
{
	// NOTE(aalhendi): Match retail libpress's volatile local countdown spilled
	// at 16(sp) on each MDEC input-sync poll iteration.
	volatile s32 timer = 0x00100000;

	while ((*psxMdecCtrl & 0x20000000u) != 0)
	{
		if (--timer == -1)
		{
			psxDctTimeoutHw("MDEC_in_sync");
			return -1;
		}
	}
	return 0;
}

s32 psxDctOutSyncHw(void)
{
	// NOTE(aalhendi): Match retail libpress's volatile local countdown spilled
	// at 16(sp) on each MDEC output-sync poll iteration.
	volatile s32 timer = 0x00100000;

	while ((*psxDma1Chcr & 0x01000000u) != 0)
	{
		if (--timer == -1)
		{
			psxDctTimeoutHw("MDEC_out_sync");
			return -1;
		}
	}
	return 0;
}

u32 psxDctStatusHw(void)
{
	return *psxMdecCtrl;
}

s32 psxDctTimeoutHw(const char *msg)
{
	// NOTE(aalhendi): Materialize the zero return value in $v0 between the
	// DMA1 CHCR clear and the trailing MDEC reset matching retail libpress.
	register s32 ret CTR_PSX_REGISTER("$2");

	printf("%s timeout:\n", msg);
	*psxMdecCtrl = 0x80000000u;
	*psxDma0Chcr = 0;
	*psxDma1Chcr = 0;
	CTR_PSX_MEMORY_BARRIER();
	ret = 0;
	CTR_PSX_KEEP_VALUE(ret);
	(void)*psxDma1Chcr;
	*psxMdecCtrl = 0x60000000u;
	return ret;
}
