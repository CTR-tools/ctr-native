#include <common.h>

struct Level *ptrLevelFile CTR_PSX_MATCH_SECTION(".sdata") = NULL;
char s_FILE[8] CTR_PSX_MATCH_SECTION(".data.s_FILE") = "FILE";
u8 levBigLodIndex[8] CTR_PSX_MATCH_SECTION(".data.levBigLodIndex") = {0, 2, 4, 4, 6, 6, 6, 6};
char s_ndi[4] CTR_PSX_MATCH_SECTION(".data.s_ndi") = "ndi";
CTR_STATIC_ASSERT(sizeof(s_ndi) == 4);
char s_ending[8] CTR_PSX_MATCH_SECTION(".data.s_ending") = "ending";
char s_intro[8] CTR_PSX_MATCH_SECTION(".data.s_intro") = "intro";
char s_screen[8] CTR_PSX_MATCH_SECTION(".data.s_screen") = "screen";
char s_garage[8] CTR_PSX_MATCH_SECTION(".data.s_garage") = "garage";
char s_hub[4] CTR_PSX_MATCH_SECTION(".data.s_hub") = "hub";
char s_credit[8] CTR_PSX_MATCH_SECTION(".data.s_credit") = "credit";
struct Model *modelMaskHints3D CTR_PSX_MATCH_SECTION(".sdata.modelMaskHints3D") = NULL;
// NOTE(aalhendi): Sibling LOAD units address load_inProgress via $gp in retail.
extern s32 load_inProgress CTR_PSX_MATCH_SECTION(".sdata");

// NOTE(aalhendi): Qualify selected callback stores to preserve retail's
// return delay slots without changing the shared state layout.
void LOAD_Callback_Overlay_Generic(struct LoadQueueSlot *lqs)
{
	(void)lqs;
	*(volatile int *)&load_inProgress = 0;
}

void LOAD_Callback_Overlay_230(void)
{
	load_inProgress = 0;
	GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_MAIN_MENU;
}

void LOAD_Callback_Overlay_231(void)
{
	load_inProgress = 0;
	GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_RACING_OR_BATTLE;
}

void LOAD_Callback_Overlay_232(void)
{
	load_inProgress = 0;
	GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_ADV_HUB;
}

void LOAD_Callback_Overlay_233(void)
{
	load_inProgress = 0;
	GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_PODIUMS;
}

void LOAD_Callback_MaskHints3D(struct LoadQueueSlot *lqs)
{
	struct Model *model = (struct Model *)lqs->ptrDestination;

	load_inProgress = 0;
	*(struct Model *volatile *)&modelMaskHints3D = model;
}

void LOAD_Callback_Podiums(struct LoadQueueSlot *lqs)
{
	struct Model *model = (struct Model *)lqs->ptrDestination;

	load_inProgress = 0;
	data.podiumModel_podiumStands = model;
}

void LOAD_Callback_LEV(struct LoadQueueSlot *lqs)
{
	if ((lqs->flags & LT_GETADDR) == 0)
	{
		load_inProgress = 0;
	}

	*(struct Level *volatile *)&ptrLevelFile = (struct Level *)lqs->ptrDestination;
}

void LOAD_Callback_PatchMem(struct LoadQueueSlot *lqs)
{
	// CTR doesn't load one lev DRAM for AdvHub,
	// it loads one ReadFile for LEV in a sub-mempack,
	// it loads one ReadFile for PtrMap with AllocHighMem

	// that's why the patch map is handled here
	struct DramPointerMap *patchMap = lqs->ptrDestination;
	int patchNum;

	load_inProgress = 0;
	// NOTE(aalhendi): Retail reads the patch count after clearing the load gate.
	patchNum = patchMap->numBytes >> DRAM_POINTER_MAP_WORD_SHIFT;

	LOAD_RunPtrMap((char *)ptrLevelFile, DRAM_GETOFFSETS(patchMap), patchNum);

	MEMPACK_SwapPacks(0);
	MEMPACK_ClearHighMem();
	MEMPACK_SwapPacks(GAME_TRACKER->activeMempackIndex);
}

void LOAD_Callback_DriverModels(struct LoadQueueSlot *lqs)
{
	int destination = (int)lqs->ptrDestination;

	load_inProgress = 0;
	*(volatile int *)&ptrMPK = destination;
}

void LOAD_HubCallback(struct LoadQueueSlot *lqs)
{
	struct GameTracker *gGT;

	*(volatile int *)&load_inProgress = 0;
	LOAD_Callback_PatchMem(lqs);

	gGT = GAME_TRACKER;
	gGT->level2 = ptrLevelFile;
	MEMPACK_SwapPacks(gGT->activeMempackIndex);
}
