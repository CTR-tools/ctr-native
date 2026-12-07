#include <common.h>

char s_VlcTable[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_VlcTable") = "VlcTable";
void *ptrVlcTable CTR_PSX_MATCH_SECTION(".sdata.ptrVlcTable") = NULL;
s32 bool_IsLoaded_VlcTable CTR_PSX_MATCH_SECTION(".sdata.bool_IsLoaded_VlcTable") = 0;

void MainLoadVLC_Callback(struct LoadQueueSlot *param_1)
{
	// VLC is now loaded
	bool_IsLoaded_VlcTable = 1;
	// NOTE(aalhendi): Retail commits the flag before the return delay slot.
	CTR_PSX_MEMORY_BARRIER();

#ifdef CTR_NATIVE
	// NOTE(aalhendi): Native keeps the loaded VLC pointer in host-visible state.
	ptrVlcTable = param_1->ptrDestination;
#endif
}

void MainLoadVLC(void)
{
	struct BigHeader *bigfile;
	struct BigEntry *entry;
	s32 size;
	void *destination;

	bigfile = ptrBigfileCdPos_2;
	entry = BIG_GETENTRY(bigfile);
	size = entry[BI_VLCTABLE].size;
	CTR_PSX_OBSERVE_VALUE(size);
	// VLC is not loaded
	bool_IsLoaded_VlcTable = 0;
	// NOTE(aalhendi): Retail commits the reset before the signed-rounding branch.
	CTR_PSX_MEMORY_BARRIER();
	size = ((size + 0x7ff) / 0x800) * 0x800;
	// NOTE(aalhendi): Keep the allocation result live through publication and queue setup.
	destination = MEMPACK_AllocMem(size, s_VlcTable);
	ptrVlcTable = destination;

	// This table is passed as parameter to DecDCTvlc2
	LOAD_AppendQueue(ptrBigfileCdPos_2, LT_SETADDR, BI_VLCTABLE, destination, MainLoadVLC_Callback);
}
