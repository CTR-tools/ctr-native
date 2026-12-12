#include <common.h>

// packID will always be 3-gGT->activeMempackIndex
void LOAD_Hub_ReadFile(struct BigHeader *bigfile, int levID, int packID)
{
	struct GameTracker *gGT = sdata->gGT;

	// if level is already loaded, quit
	if (gGT->levID_in_each_mempack[packID] == levID)
	{
		return;
	}

	sdata->modelMaskHints3D = 0;

	// Swap to pack of hub you're NOT on,
	// wipe the pack to reload the new hub
	MEMPACK_SwapPacks(packID);
	MEMPACK_ClearLowMem();

	sdata->load_inProgress = 1;
	gGT->level2 = 0;
	gGT->levID_in_each_mempack[packID] = levID;

	LOAD_AppendQueue(bigfile, LT_VRAM, LOAD_GetBigfileIndex(levID, LOAD_LEVEL_LOD_1P, LVI_VRAM), NULL, NULL);
	LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_GetBigfileIndex(levID, LOAD_LEVEL_LOD_1P, LVI_LEV), NULL, LOAD_Callback_LEV);
	LOAD_AppendQueue(bigfile, LT_SETADDR, LOAD_GetBigfileIndex(levID, LOAD_LEVEL_LOD_1P, LVI_PTR), sdata->PatchMem_Ptr, LOAD_HubCallback);
}

void LOAD_Hub_SwapNow()
{
	struct Level *level1;
	struct VisMem *visMem;
	struct CameraDC *cDC;
	struct GameTracker *gGT = sdata->gGT;

	// stall until load is done
	while (gGT->level2 == 0)
	{
		LOAD_NextQueuedFile();
		VSync(0);
	}

	LevInstDef_RePack(gGT->level1->ptr_mesh_info, 1);

	LOAD_HubSwapPtrs(gGT);

	// 0,1,2
	gGT->activeMempackIndex = LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - gGT->activeMempackIndex;

	gGT->prevLEV = gGT->levelID;
	gGT->levelID = gGT->levID_in_each_mempack[gGT->activeMempackIndex];

	Audio_AdvHub_SwapSong(gGT->levelID);

	LibraryOfModels_Clear(gGT);

	if (sdata->PLYROBJECTLIST != 0)
	{
		LOAD_GlobalModelPtrs_MPK();
	}

	level1 = gGT->level1;

	if (level1 != 0)
	{
		LOAD_HangGarageDoor(level1, gGT->levelID);
		LibraryOfModels_Store(gGT, level1->numModels, level1->ptrModelsPtrArray);

		INSTANCE_LevInitAll(level1->ptrInstDefs, level1->numInstances);

		LevInstDef_UnPack(level1->ptr_mesh_info);

		DecalGlobal_Store(gGT, level1->levTexLookup);
	}

	MEMPACK_SwapPacks(gGT->activeMempackIndex);
	MainInit_VisMem(gGT);

	cDC = &gGT->cameraDC[0];
	cDC->ptrQuadBlock = 0;
	cDC->visLeafSrc = 0;
	cDC->visFaceSrc = 0;
	cDC->visInstSrc = 0;
	cDC->visOVertSrc = 0;
	cDC->visSCVertSrc = 0;

	visMem = gGT->visMem1;
	visMem->visLeafSrc[0] = 0;
	visMem->visFaceSrc[0] = 0;
	visMem->visOVertSrc[0] = 0;
	visMem->visSCVertSrc[0] = 0;

	gGT->drivers[0]->underDriver = 0;

	gGT->framesInThisLEV = 0;
	gGT->msInThisLEV = 0;
}

// Mirrors retail rdata 0x80011180, which is not exposed here.
static const int s_advHubConnectedLevID[LOAD_ADV_HUB_COUNT][LOAD_ADV_HUB_CONNECTION_COUNT] = {
    {N_SANITY_BEACH, THE_LOST_RUINS, -1},
    {GEM_STONE_VALLEY, GLACIER_PARK, -1},
    {GEM_STONE_VALLEY, GLACIER_PARK, -1},
    {N_SANITY_BEACH, THE_LOST_RUINS, CITADEL_CITY},
    {GLACIER_PARK, -1, -1},
};
#define LOAD_HUB_CONNECTED_LEV(hub, index) s_advHubConnectedLevID[(hub)][(index)]

void LOAD_Hub_Main(struct BigHeader *bigfilePtr)
{
	struct GameTracker *gGT;

	// quit if already loading
	if (sdata->Loading.stage != LOAD_IDLE)
	{
		return;
	}

	gGT = sdata->gGT;

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		CollStepFlags stepFlagSet = gGT->drivers[i]->stepFlagSet;
		int nextLevelID = (stepFlagSet & COLL_STEP_TRIGGER_HUB_LEVEL_ID_MASK) >> COLL_STEP_TRIGGER_HUB_LEVEL_ID_SHIFT;
		int needSwapNow = (stepFlagSet & COLL_STEP_TRIGGER_HUB_SWAP_NOW_MASK) >> COLL_STEP_TRIGGER_HUB_SWAP_NOW_SHIFT;

		// if new level does not need to load
		if (nextLevelID == LOAD_HUB_TRIGGER_NONE)
		{
			if ((needSwapNow != 0) || (gGT->bool_AdvHub_NeedToSwapLEV != 0))
			{
				gGT->bool_AdvHub_NeedToSwapLEV = 0;
				LOAD_Hub_SwapNow();
			}
		}

		// if new level needs to load
		else
		{
			// only in AdvHub, or else the game
			// crashes in 4P Nitro Court Life Limit
			u32 currLevelID = gGT->levelID - GEM_STONE_VALLEY;

			// ctr hubs are 0-4
			if (currLevelID < LOAD_ADV_HUB_COUNT)
			{
				LOAD_Hub_ReadFile(bigfilePtr, LOAD_HUB_CONNECTED_LEV(currLevelID, nextLevelID - LOAD_HUB_TRIGGER_ID_BIAS),
				                  LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - gGT->activeMempackIndex);
			}
		}
	}
}
