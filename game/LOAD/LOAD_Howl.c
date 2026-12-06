#include <common.h>

s32 howlChainState CTR_PSX_MATCH_SECTION(".sbss.howlChainState") = 0;
CdlFILE *howlChain_cdlFile CTR_PSX_MATCH_SECTION(".sbss.howlChain_cdlFile") = NULL;
void *howlChain_ptrDest CTR_PSX_MATCH_SECTION(".sbss.howlChain_ptrDest") = NULL;
s32 howlChain_firstSector CTR_PSX_MATCH_SECTION(".sbss.howlChain_firstSector") = 0;
s32 howlChain_numSector CTR_PSX_MATCH_SECTION(".sbss.howlChain_numSector") = 0;

int LOAD_HowlHeaderSectors(CdlFILE *cdlFileHWL, void *ptrDestination, int firstSector, int numSector)
{
	CdlLOC loc;
	int sizeOver;
	u8 buf[8];

	CDSYS_SetMode_StreamData();

	// Return error, if reading out-of-bounds after the end of KART HWL
	sizeOver = ((firstSector + numSector) * LOAD_CD_DATA_SECTOR_SIZE - cdlFileHWL->size);
	if (sizeOver >= LOAD_CD_DATA_SECTOR_SIZE)
	{
		return 0;
	}

	CdIntToPos(CdPosToInt(&cdlFileHWL->pos) + firstSector, &loc);

	CdControl(CdlSetloc, (u8 *)&loc, buf);

	if (CdRead(numSector, ptrDestination, CdlModeSpeed) == 0)
	{
		return 0;
	}

	if (CdReadSync(0, 0) != 0)
	{
		// NOTE(aalhendi): Retail branches past the zero return instead of folding the sync result into a boolean.
		CTR_PSX_MEMORY_BARRIER();
		return 0;
	}

	return 1;
}

void LOAD_HowlCallback(u8 result, u8 *unk)
{
	(void)unk;
	// disable callback
	CdReadCallback(0);

	if (result == CdlComplete)
	{
		howlChainState = 0;
		// NOTE(aalhendi): Retail does not move this store into the following jump's delay slot.
		CTR_PSX_MEMORY_BARRIER();
	}
	else
	{
		howlChainState = -1;
	}
}

int LOAD_HowlSectorChainStart(CdlFILE *cdlFileHWL, void *ptrDestination, int firstSector, int numSector)
{
	CdlLOC loc;
	int sizeOver;
	u8 buf[8];

	if (numSector == 0)
	{
		return 1;
	}

	// backup, so chain can use it later
	howlChain_cdlFile = cdlFileHWL;
	howlChain_ptrDest = ptrDestination;
	howlChain_firstSector = firstSector;
	howlChain_numSector = numSector;
	// NOTE(aalhendi): Retail does not move the final parameter store into the mode-setting call's delay slot.
	CTR_PSX_MEMORY_BARRIER();

	CDSYS_SetMode_StreamData();

	// Return error, if reading out-of-bounds after the end of KART HWL
	sizeOver = ((firstSector + numSector) * LOAD_CD_DATA_SECTOR_SIZE - cdlFileHWL->size);
	if (sizeOver >= LOAD_CD_DATA_SECTOR_SIZE)
	{
		return 0;
	}

	CdIntToPos(CdPosToInt(&cdlFileHWL->pos) + firstSector, &loc);

	CdControl(CdlSetloc, (u8 *)&loc, buf);

	howlChainState = 1;

	CdReadCallback(LOAD_HowlCallback);
	return (CdRead(numSector, ptrDestination, CdlModeSpeed) != 0);
}

int LOAD_HowlSectorChainEnd(void)
{
	int state = howlChainState;

	if (state == -1)
	{
		LOAD_HowlSectorChainStart(howlChain_cdlFile, howlChain_ptrDest, howlChain_firstSector, howlChain_numSector);
		return 0;
	}

	return (state == 0);
}
