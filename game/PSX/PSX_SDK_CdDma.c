#include <ctr_compiler.h>
#include <macros.h>

// NOTE(aalhendi): Retail libcd keeps the CD-ROM / DMA3 MMIO pointers, callback
// pointers, and interrupt state across 0x8008c41c..0x8009ec70; these
// declarations name existing resident storage only.
extern volatile u8 *psxCdReg0;
extern volatile u8 *psxCdReg3;
extern volatile u32 *psxCdBiosComDelay;
extern volatile u32 *psxCdBiosDmaDelay;
extern volatile u32 *psxCdBiosDpcr;
extern volatile u32 *psxCdBiosDmaMadr;
extern volatile u32 *psxCdBiosDmaBcr;
extern volatile u32 *psxCdBiosDmaChcr;
extern volatile u8 psxCdBiosSyncState[3];
extern void (*psxCdBiosSyncCb)(u8 status, u8 *result);
extern void (*psxCdBiosReadyCb)(u8 status, u8 *result);
extern void *psxCdBiosDataCb;
extern u8 psxCdBiosSyncResult[8];
extern u8 psxCdBiosReadyResult[8];

extern s32 CD_PollController(void);

int CD_ReadSectorController(void *destination, int wordCount)
{
	*psxCdReg0 = 0;
	*psxCdReg3 = 0x80;
	*psxCdBiosDmaDelay = 0x20943u;
	*psxCdBiosComDelay = 0x1323u;
	*psxCdBiosDpcr |= 0x8000u;
	*psxCdBiosDmaMadr = (u32)destination;
	*psxCdBiosDmaBcr = (u32)wordCount | 0x10000u;
	while ((*psxCdReg0 & 0x40) == 0)
	{
	}
	*psxCdBiosDmaChcr = 0x11000000u;
	while ((*psxCdBiosDmaChcr & 0x01000000u) != 0)
	{
	}
	*psxCdBiosComDelay = 0x1325u;
	return 0;
}

int CD_ReadSectorAsyncController(void *destination, int wordCount)
{
	// NOTE(aalhendi): Retail performs a volatile dummy readback of DMA3_CHCR
	// into a stack slot after kicking the async CD-ROM DMA transfer.
	volatile u32 readback __attribute__((unused));

	*psxCdReg0 = 0;
	*psxCdReg3 = 0x80;
	*psxCdBiosDmaDelay = 0x21020843u;
	*psxCdBiosComDelay = 0x1325u;
	*psxCdBiosDpcr |= 0x8000u;
	*psxCdBiosDmaMadr = (u32)destination;
	*psxCdBiosDmaBcr = (u32)wordCount | 0x10000u;
	while ((*psxCdReg0 & 0x40) == 0)
	{
	}
	*psxCdBiosDmaChcr = 0x11400100u;
	readback = *psxCdBiosDmaChcr;
	return 0;
}

void CD_SetDataCallback(void *callback)
{
	psxCdBiosDataCb = callback;
}

void CD_InterruptHandler(void)
{
	volatile u8 *reg0 = psxCdReg0;
	// NOTE(aalhendi): Hoist the ready/sync state pointers into $s1/$s3 ahead of
	// the poll loop matching retail libcd's register allocation and prologue.
	register volatile u8 *readySt CTR_PSX_REGISTER("$17") = &psxCdBiosSyncState[1];
	register volatile u8 *syncSt CTR_PSX_REGISTER("$19");
	u8 savedBank;
	s32 ev;

	CTR_PSX_KEEP_VALUE(readySt);
	savedBank = *reg0 & 3;
	syncSt = readySt - 1;
	while ((ev = CD_PollController()) != 0)
	{
		if ((ev & 4) != 0 && psxCdBiosReadyCb != NULL)
		{
			psxCdBiosReadyCb(*readySt, psxCdBiosReadyResult);
		}
		if ((ev & 2) != 0 && psxCdBiosSyncCb != NULL)
		{
			psxCdBiosSyncCb(*syncSt, psxCdBiosSyncResult);
		}
	}
	*psxCdReg0 = savedBank;
}
