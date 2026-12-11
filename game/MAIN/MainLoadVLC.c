#include <common.h>

void MainLoadVLC_Callback(struct LoadQueueSlot *param_1)
{
	// VLC is now loaded
	sdata->bool_IsLoaded_VlcTable = 1;
	// NOTE(aalhendi): Retail commits the flag before the return delay slot.
	CTR_PSX_MEMORY_BARRIER();

	// NOTE(aalhendi): Native keeps the loaded VLC pointer in host-visible state.
	sdata->ptrVlcTable = param_1->ptrDestination;
}

void MainLoadVLC(void)
{
	struct BigHeader *bigfile;
	struct BigEntry *entry;
	int size;

	// VLC is not loaded
	sdata->bool_IsLoaded_VlcTable = 0;

	bigfile = sdata->ptrBigfileCdPos_2;
	entry = BIG_GETENTRY(bigfile);
	size = (entry[BI_VLCTABLE].size + 0x7ff) & 0xfffff800;
	sdata->ptrVlcTable = MEMPACK_AllocMem(size, NULL);

	// This table is passed as parameter to DecDCTvlc2
	LOAD_AppendQueue(bigfile, LT_SETADDR, BI_VLCTABLE, sdata->ptrVlcTable, MainLoadVLC_Callback);
}
