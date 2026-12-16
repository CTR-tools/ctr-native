#include <common.h>
extern LoadStage g_loadingStage CTR_PSX_MATCH_SECTION(".data");

// packID will always be 3-GAME_TRACKER->activeMempackIndex
void LOAD_Hub_ReadFile(struct BigHeader *bigfile, int levID, int packID)
{
	register int levelToLoad = levID;

	// if level is already loaded, quit
	if (GAME_TRACKER->levID_in_each_mempack[packID] == levelToLoad)
	{
		return;
	}

	modelMaskHints3D = 0;

	// Swap to pack of hub you're NOT on,
	// wipe the pack to reload the new hub
	MEMPACK_SwapPacks(packID);
	MEMPACK_ClearLowMem();

	load_inProgress = 1;
	GAME_TRACKER->level2 = 0;
	GAME_TRACKER->levID_in_each_mempack[packID] = levelToLoad;

	LOAD_AppendQueue(bigfile, LT_VRAM, LOAD_GetBigfileIndex(levelToLoad, LOAD_LEVEL_LOD_1P, LVI_VRAM), NULL, NULL);
	LOAD_AppendQueue(bigfile, LT_GETADDR, LOAD_GetBigfileIndex(levelToLoad, LOAD_LEVEL_LOD_1P, LVI_LEV), NULL, LOAD_Callback_LEV);
	LOAD_AppendQueue(bigfile, LT_SETADDR, LOAD_GetBigfileIndex(levelToLoad, LOAD_LEVEL_LOD_1P, LVI_PTR), PatchMem_Ptr, LOAD_HubCallback);
}

void LOAD_Hub_SwapNow(void)
{
	// stall until load is done
	while (GAME_TRACKER->level2 == 0)
	{
		LOAD_NextQueuedFile();
		VSync(0);
	}

	LevInstDef_RePack(GAME_TRACKER->level1->ptr_mesh_info, 1);

	LOAD_HubSwapPtrs(GAME_TRACKER, 1);

	// 0,1,2
	GAME_TRACKER->activeMempackIndex = LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - GAME_TRACKER->activeMempackIndex;

	GAME_TRACKER->prevLEV = GAME_TRACKER->levelID;
	GAME_TRACKER->levelID = GAME_TRACKER->levID_in_each_mempack[GAME_TRACKER->activeMempackIndex];

	Audio_AdvHub_SwapSong(GAME_TRACKER->levelID);

	LibraryOfModels_Clear(GAME_TRACKER);

	if (PLYROBJECTLIST != 0)
	{
		LOAD_GlobalModelPtrs_MPK();
	}

	if (GAME_TRACKER->level1 != 0)
	{
		LibraryOfModels_Store(GAME_TRACKER, GAME_TRACKER->level1->numModels, GAME_TRACKER->level1->ptrModelsPtrArray);

		INSTANCE_LevInitAll(GAME_TRACKER->level1->ptrInstDefs, GAME_TRACKER->level1->numInstances);

		LevInstDef_UnPack(GAME_TRACKER->level1->ptr_mesh_info);

		DecalGlobal_Store(GAME_TRACKER, GAME_TRACKER->level1->levTexLookup);
	}

	MEMPACK_SwapPacks(GAME_TRACKER->activeMempackIndex);
	MainInit_VisMem(GAME_TRACKER);

	GAME_TRACKER->cameraDC[0].ptrQuadBlock = 0;
	GAME_TRACKER->cameraDC[0].visInstSrc = 0;
	GAME_TRACKER->cameraDC[0].visLeafSrc = 0;
	GAME_TRACKER->cameraDC[0].visFaceSrc = 0;
	GAME_TRACKER->cameraDC[0].visOVertSrc = 0;
	GAME_TRACKER->cameraDC[0].visSCVertSrc = 0;

	GAME_TRACKER->visMem1->visLeafSrc[0] = 0;
	GAME_TRACKER->visMem1->visFaceSrc[0] = 0;
	GAME_TRACKER->visMem1->visOVertSrc[0] = 0;
	GAME_TRACKER->visMem1->visSCVertSrc[0] = 0;

	GAME_TRACKER->drivers[0]->underDriver = 0;

	GAME_TRACKER->framesInThisLEV = 0;
	GAME_TRACKER->msInThisLEV = 0;
}

void LOAD_Hub_Main(struct BigHeader *bigfilePtr)
{
	// NOTE(aalhendi): Retail copies this table from rdata to the stack before scanning players.
	int connectedLevID[LOAD_ADV_HUB_COUNT][LOAD_ADV_HUB_CONNECTION_COUNT] = {
	    {N_SANITY_BEACH, THE_LOST_RUINS, -1},
	    {GEM_STONE_VALLEY, GLACIER_PARK, -1},
	    {GEM_STONE_VALLEY, GLACIER_PARK, -1},
	    {N_SANITY_BEACH, THE_LOST_RUINS, CITADEL_CITY},
	    {GLACIER_PARK, -1, -1},
	};
	int i;

	for (i = 0; i < GAME_TRACKER->numPlyrCurrGame; i++)
	{
		s32 stepFlagSet;
		int nextLevelID;
		int needSwapNow;

		if (g_loadingStage != LOAD_IDLE)
		{
			continue;
		}

		stepFlagSet = GAME_TRACKER->drivers[i]->stepFlagSet;
		nextLevelID = (stepFlagSet & COLL_STEP_TRIGGER_HUB_LEVEL_ID_MASK) >> COLL_STEP_TRIGGER_HUB_LEVEL_ID_SHIFT;
		needSwapNow = (stepFlagSet & COLL_STEP_TRIGGER_HUB_SWAP_NOW_MASK) >> COLL_STEP_TRIGGER_HUB_SWAP_NOW_SHIFT;

		if (nextLevelID != LOAD_HUB_TRIGGER_NONE)
		{
			u32 currLevelID = GAME_TRACKER->levelID - GEM_STONE_VALLEY;

			// Only AdvHub levels 0-4 have connections; other modes can reach this path.
			if (currLevelID < LOAD_ADV_HUB_COUNT)
			{
				LOAD_Hub_ReadFile(bigfilePtr, connectedLevID[currLevelID][nextLevelID - LOAD_HUB_TRIGGER_ID_BIAS],
				                  LOAD_HUB_MEMPACK_PAIR_INDEX_SUM - GAME_TRACKER->activeMempackIndex);
			}
		}
		else
		{
			if ((needSwapNow != 0) || (GAME_TRACKER->bool_AdvHub_NeedToSwapLEV != 0))
			{
				GAME_TRACKER->bool_AdvHub_NeedToSwapLEV = 0;
				LOAD_Hub_SwapNow();
			}
		}
	}
}
