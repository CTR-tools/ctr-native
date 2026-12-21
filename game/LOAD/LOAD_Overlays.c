#include <common.h>

void *overlayCallbackFuncs[4] = {LOAD_Callback_Overlay_230, LOAD_Callback_Overlay_231, LOAD_Callback_Overlay_232, LOAD_Callback_Overlay_233};

void LOAD_OvrLOD(u32 numPlyrCurrGame)
{
	struct GameTracker *gGT = GAME_TRACKER;
	// change {1-4} -> {0-3}
	u32 overlayIndex = numPlyrCurrGame - 1;

	// if new LOD overlay needs to load
	if ((u32)gGT->overlayIndex_LOD != overlayIndex)
	{
#ifndef CTR_NATIVE
		// LOD overlay 226-229
		load_inProgress = 1;
		LOAD_AppendQueue(ptrBigfileCdPos_2, LT_SETADDR, BI_OVERLAYSECT2 + overlayIndex, &OVR_Region2, LOAD_Callback_Overlay_Generic);
#endif

		// save ID, and reload next overlay (sector read invalidation)
		GAME_TRACKER->overlayIndex_LOD = overlayIndex;
		GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_NONE;
	}
}

void LOAD_OvrEndRace(u32 overlayIndex)
{
	struct GameTracker *gGT = GAME_TRACKER;

	// if new EndOfRace overlay needs to load
	if ((u32)gGT->overlayIndex_EndOfRace != overlayIndex)
	{
#ifndef CTR_NATIVE
		// EndOfRace overlay 221-225
		load_inProgress = 1;
		LOAD_AppendQueue(ptrBigfileCdPos_2, LT_SETADDR, BI_OVERLAYSECT1 + overlayIndex, &OVR_Region1, LOAD_Callback_Overlay_Generic);
#endif

		GAME_TRACKER->overlayIndex_EndOfRace = overlayIndex;
		GAME_TRACKER->overlayIndex_LOD = OVERLAY_INDEX_NONE;
	}
}

#ifdef CTR_NATIVE
static void LOAD_NativeResetThreadsOverlay(enum OverlayIndex overlayIndex)
{
	switch (overlayIndex)
	{
	case OVERLAY_INDEX_NONE:
		break;
	case OVERLAY_INDEX_MAIN_MENU:
		OVR230_InitData();
		break;
	case OVERLAY_INDEX_RACING_OR_BATTLE:
		OVR231_InitData();
		break;
	case OVERLAY_INDEX_ADV_HUB:
		OVR232_InitData();
		break;
	case OVERLAY_INDEX_PODIUMS:
		OVR233_InitData();
		break;
	}
}
#endif

void LOAD_OvrThreads(u32 overlayIndex)
{
	struct GameTracker *gGT = GAME_TRACKER;

	// if new Threads overlay needs to load
	if ((u32)gGT->overlayIndex_Threads != overlayIndex)
	{
#ifndef CTR_NATIVE
		// Threads overlay 230-233
		void **callbackBase;
		register u32 callbackAddr CTR_PSX_REGISTER("$2");

		load_inProgress = 1;
		gGT->overlayIndex_Threads = OVERLAY_INDEX_NONE;
		// NOTE(aalhendi): Materialize the callback table base separately so
		// GCC emits addu+lw rather than an indexed symbol load.
		callbackBase = overlayCallbackFuncs;
		CTR_PSX_KEEP_VALUE(callbackBase);
		callbackAddr = overlayIndex * sizeof(*callbackBase);
		callbackAddr += (u32)callbackBase;
		LOAD_AppendQueue(ptrBigfileCdPos_2, LT_SETADDR, BI_OVERLAYSECT3 + overlayIndex, &OVR_Region3, *(void (**)(struct LoadQueueSlot *))callbackAddr);
#else
		// NOTE(aalhendi): Native overlays are already linked, so reset the
		// overlay-owned data that retail would refresh by streaming into OVR_Region3.
		gGT->overlayIndex_Threads = OVERLAY_INDEX_NONE;
		LOAD_NativeResetThreadsOverlay((enum OverlayIndex)overlayIndex);
		((void (*)(void))overlayCallbackFuncs[overlayIndex])();
#endif
	}
}

int LOAD_GetAdvPackIndex(void)
{
	int levelID = GAME_TRACKER->levelID;

	if ((levelID == GEM_STONE_VALLEY) || (levelID == GLACIER_PARK))
	{
		return 2;
	}

	return 1;
}
