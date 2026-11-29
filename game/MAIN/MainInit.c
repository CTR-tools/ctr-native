#include <common.h>
#include <platform/custom-tracks/native_track_library.h>
#include <platform/graphics/native_draw_distance.h>

// MainInit_Drivers spawns one driver per racer counted here.
#include <race_field.h>

#if defined(CTR_INTERNAL)
#include <platform/native_checkpoint.h>
#endif

static void MainInit_SetRenderedQuadBlockDestinations(int numPlayers)
{
	const int playerCount = (int)len(data.ptrRenderedQuadblockDestination_forEachPlayer);
	const int retailCapacityPerPlayer = (int)len(sdata_static.quadBlocksRendered) / playerCount;

	for (int playerIndex = 0; playerIndex < playerCount; playerIndex++)
	{
		struct QuadBlock **retailDestination = &sdata_static.quadBlocksRendered[playerIndex * retailCapacityPerPlayer];

		data.ptrRenderedQuadblockDestination_forEachPlayer[playerIndex] = retailDestination;
		data.ptrRenderedQuadblockDestination_again[playerIndex] = retailDestination;
	}

	if (!sdata->fullDetailSplitScreenLevel)
	{
		return;
	}

	for (int playerIndex = 0; playerIndex < numPlayers; playerIndex++)
	{
		memset(sdata_static.highDetailQuadBlocksRendered[playerIndex], 0, sizeof(sdata_static.highDetailQuadBlocksRendered[playerIndex]));
		data.ptrRenderedQuadblockDestination_forEachPlayer[playerIndex] = sdata_static.highDetailQuadBlocksRendered[playerIndex];
		data.ptrRenderedQuadblockDestination_again[playerIndex] = sdata_static.highDetailQuadBlocksRendered[playerIndex];
	}
}

static void MainInit_AllocVisLists(int **lists, int numPlayers, int byteCount)
{
	if (byteCount == 0)
	{
		return;
	}

	for (int playerIndex = 0; playerIndex < numPlayers; playerIndex++)
	{
		lists[playerIndex] = MEMPACK_AllocMem(byteCount, NULL);
		memset(lists[playerIndex], 0, byteCount);
#if defined(CTR_INTERNAL)
		NativeCheckpoint_RegisterPointerSlot(&lists[playerIndex]);
#endif
	}
}

static void MainInit_InitFullDetailVisMem(struct VisMem *visMem, struct Level *level, int numPlayers)
{
	struct mesh_info *mesh = level->ptr_mesh_info;

	if (!sdata->fullDetailSplitScreenLevel || (numPlayers < 2) || (mesh == NULL))
	{
		return;
	}

	// A 1P LEV does not reserve multiplayer visibility destinations. Allocate
	// each list from the full-detail object counts before multiplayer updates it.
	MainInit_AllocVisLists(visMem->visLeafList, numPlayers, ((mesh->numBspNodes + 0x1f) >> 5) << 2);
	MainInit_AllocVisLists(visMem->visFaceList, numPlayers, ((mesh->numQuadBlock + 0x1f) >> 5) << 2);
	MainInit_AllocVisLists(visMem->visOVertList, numPlayers, ((level->numWaterVertices + 0x1f) >> 5) << 2);
	MainInit_AllocVisLists(visMem->visSCVertList, numPlayers, ((level->numSCVert + 0x1f) >> 5) << 2);
}

static void MainInit_InitVisMemBspListNodes(struct VisMem *visMem, struct mesh_info *mesh, int numPlayers, b32 useLevelBspList)
{
	if (mesh == NULL || mesh->bspRoot == NULL)
	{
		return;
	}

	for (int playerIndex = 0; playerIndex < numPlayers; playerIndex++)
	{
		struct VisMemBspListNode *bspList = visMem->bspList[playerIndex];

		// The 1P LEV already reserves one node per BSP. Adventure hub packs are
		// tightly sized, so allocating a replacement list here exhausts the pack
		// during a hub swap.
		if (!useLevelBspList || numPlayers > 2)
		{
			// Retail 4P visibility assets can provide a BSP-list array smaller than
			// the level's actual BSP tree. Native rewrites every node anyway, so own
			// an exactly sized array rather than relying on that PS1-era allocation.
			bspList = MEMPACK_AllocMem(mesh->numBspNodes * sizeof(*bspList), NULL);
		}
		visMem->bspList[playerIndex] = bspList;
#if defined(CTR_INTERNAL)
		NativeCheckpoint_RegisterPointerSlot(&visMem->bspList[playerIndex]);
#endif

		for (int bspIndex = 0; bspIndex < mesh->numBspNodes; bspIndex++)
		{
			// NOTE(aalhendi): Native 226 reads the retained BSP pointer; RenderLists only rewrites the link word.
			bspList[bspIndex].next = NULL;
			bspList[bspIndex].bsp = &mesh->bspRoot[bspIndex];
#if defined(CTR_INTERNAL)
			NativeCheckpoint_RegisterPointerSlot(&bspList[bspIndex].next);
			NativeCheckpoint_RegisterPointerSlot(&bspList[bspIndex].bsp);
#endif
		}
	}
}

void MainInit_VisMem(struct GameTracker *gGT)
{
	struct Level *level = gGT->level1;
	struct VisMem *visMem = level->visMem;
	gGT->visMem1 = visMem;

	MainInit_SetRenderedQuadBlockDestinations(gGT->numPlyrCurrGame);

	if (visMem == NULL)
	{
		return;
	}

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		visMem->visLeafSrc[i] = NULL;
		visMem->visFaceSrc[i] = NULL;
		visMem->visOVertSrc[i] = NULL;
		visMem->visSCVertSrc[i] = NULL;
	}

	MainInit_InitFullDetailVisMem(visMem, level, gGT->numPlyrCurrGame);
	MainInit_InitVisMemBspListNodes(visMem, level->ptr_mesh_info, gGT->numPlyrCurrGame, (gGT->gameMode1 & ADVENTURE_ARENA) != 0);
}

void MainInit_RainBuffer(struct GameTracker *gGT)
{
	u8 numPlyr = gGT->numPlyrCurrGame;

	if (numPlyr == 0)
	{
		return;
	}

	for (int i = 0; i < numPlyr; i++)
	{
		struct RainBuffer *dst = &gGT->rainBuffer[i];
		const u32 *srcWords = (const u32 *)(const void *)&gGT->level1->rainBuffer;
		u32 *dstWords = (u32 *)(void *)dst;

		for (int word = 0; word < (int)(sizeof(struct RainBuffer) / sizeof(u32)); word += 4)
		{
			dstWords[word + 0] = srcWords[word + 0];
			dstWords[word + 1] = srcWords[word + 1];
			dstWords[word + 2] = srcWords[word + 2];
			dstWords[word + 3] = srcWords[word + 3];
		}

		if (!sdata->highDetailSplitScreenLevel)
		{
			dst->numParticles_curr /= numPlyr;
			dst->numParticles_max = (s16)((u16)dst->numParticles_max / numPlyr);
		}
	}
}

static int MainInit_GetRetailPrimMemSize(struct GameTracker *gGT)
{
	int levelID;

	// adv garage
	if (gGT->levelID == ADVENTURE_GARAGE)
	{
		return 0x1b800;
	}

	// main menu
	if ((gGT->gameMode1 & MAIN_MENU) != 0)
	{
		return 0x17c00;
	}

	levelID = gGT->levelID;

	switch (gGT->numPlyrCurrGame)
	{
	case 0:
		return 0x25800;

	case 1:
		if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			return 0x1c000;
		}

		if ((u32)(levelID - INTRO_RACE_TODAY) < 9)
		{
			return 0x1e000;
		}

		if (levelID < GEM_STONE_VALLEY)
		{
			return data.primMem_SizePerLEV_1P[levelID] << 10;
		}

		return 0x17c00;

	case 2:
		if (levelID < GEM_STONE_VALLEY)
		{
			int retailSize = data.primMem_SizePerLEV_2P[levelID] << 10;
			int fullDetailSize = (data.primMem_SizePerLEV_1P[levelID] << 10) * 2;

			return sdata->fullDetailSplitScreenLevel && retailSize < fullDetailSize ? fullDetailSize : retailSize;
		}

		return 0x1e000;

	case 3:
	case 4:
		if (levelID < GEM_STONE_VALLEY)
		{
			int retailSize = data.primMem_SizePerLEV_4P[levelID] << 10;
			int fullDetailSize = (data.primMem_SizePerLEV_1P[levelID] << 10) * gGT->numPlyrCurrGame;

			return sdata->fullDetailSplitScreenLevel && retailSize < fullDetailSize ? fullDetailSize : retailSize;
		}

		return 0x25800;

	default:
		return 0;
	}
}

// The level renderer stops mid-walk when primMem runs out, so a draw distance
// beyond retail's needs more than retail's arena. Same factor as the ordering
// table and the clip records.
static int MainInit_GetPrimMemSize(struct GameTracker *gGT)
{
	enum { CUSTOM_TRACK_PRIM_ARENA_BYTES = 0x180000 };
	int size = MainInit_GetRetailPrimMemSize(gGT) * NATIVE_DRAW_DISTANCE_SCALE;
	// Some custom tracks custom skies and geometry exceed retail budgets.
	if (NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL && size < CUSTOM_TRACK_PRIM_ARENA_BYTES)
	{
		size = CUSTOM_TRACK_PRIM_ARENA_BYTES;
	}
	return size;
}

void MainInit_PrimMem(struct GameTracker *gGT)
{
	int size = MainInit_GetPrimMemSize(gGT);

	if (size == 0)
	{
		return;
	}

	// A level that ran with a different band reported its peaks against the
	// previous arena, so start the new one from zero.
	NativeMemTrack_ResetPeaks();

	MainDB_PrimMem(&gGT->db[0].primMem, size);
	MainDB_PrimMem(&gGT->db[1].primMem, size);

	// Both allocations move on every level load, so the PGXP shadow tables only
	// stay valid if they are re-registered here rather than once at startup.
	MainDB_BindPrimMemRegion(0, gGT->db[0].primMem.start, size);
	MainDB_BindPrimMemRegion(1, gGT->db[1].primMem.start, size);
}

void MainInit_JitPoolsReset(struct GameTracker *gGT)
{
	JitPool_Clear(&gGT->JitPools.thread);
	JitPool_Clear(&gGT->JitPools.instance);
	JitPool_Clear(&gGT->JitPools.smallStack);
	JitPool_Clear(&gGT->JitPools.mediumStack);
	JitPool_Clear(&gGT->JitPools.largeStack);
	JitPool_Clear(&gGT->JitPools.particle);
	JitPool_Clear(&gGT->JitPools.oscillator);
	JitPool_Clear(&gGT->JitPools.rain);
}

void MainInit_OTMem(struct GameTracker *gGT)
{
	int size = MainDB_GetOTMemSize(gGT->gameMode1, gGT->numPlyrCurrGame);

	MainDB_OTMem(&gGT->db[0].otMem, size);
	MainDB_OTMem(&gGT->db[1].otMem, size);

	// 0x1000 per player, plus 0x18 for linking
	size = ((gGT->numPlyrCurrGame) << 0xC) | 0x18;
	gGT->otSwapchainDB[0] = MEMPACK_AllocMem(size, NULL); // "ot1"
	gGT->otSwapchainDB[1] = MEMPACK_AllocMem(size, NULL); // "ot2"
}

void MainInit_JitPoolsNew(struct GameTracker *gGT)
{
	u32 gameMode = gGT->gameMode1;
	int poolScale = 0x800;
	if ((gameMode & ADVENTURE_ARENA) == 0)
	{
		poolScale = 0x1000;
		if ((gameMode & MAIN_MENU) != 0)
		{
			poolScale = 0x400;
		}
	}

	int renderBucketSize = 0x800;
	if ((gameMode & ADVENTURE_ARENA) == 0)
	{
		renderBucketSize = 0x1000;
		if ((gameMode & MAIN_MENU) != 0)
		{
			renderBucketSize = 0x400;
			if (gGT->levelID == ADVENTURE_GARAGE)
			{
				renderBucketSize = 0x800;
			}
		}
	}

	MEMPACK_PushState();

	const int extraRacers = RaceField_ExtraPoolSlots(sdata->loadedRaceFieldSize);
	// A two-digit position can use one additional HUD instance per viewport.
	const int extraRankDigits = sdata->loadedRaceFieldSize >= 10 ? gGT->numPlyrCurrGame : 0;
	JitPool_Init(&gGT->JitPools.thread, ((renderBucketSize * 3) >> 7) + extraRacers + extraRankDigits, sizeof(struct Thread), rdata.s_ThreadPool);
	Chaos_InitThreadOwners();
	// Each extra kart can use an instance for itself and another for its wake.
	int instanceCount = (renderBucketSize >> 5) + 2 * extraRacers + extraRankDigits;
	if (gGT->level1 != NULL && NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL)
	{
		/* Retain the retail dynamic budget in addition to placed track objects. */
		enum { CUSTOM_TRACK_MAX_INSTANCE_POOL = 1024 };
		u32 available = CUSTOM_TRACK_MAX_INSTANCE_POOL - instanceCount;
		instanceCount += (int)(gGT->level1->numInstances < available ? gGT->level1->numInstances : available);
	}
	JitPool_Init(&gGT->JitPools.instance, instanceCount, sizeof(struct Instance) + (sizeof(struct InstDrawPerPlayer) * gGT->numPlyrCurrGame),
	             rdata.s_InstancePool);
	JitPool_Init(&gGT->JitPools.smallStack, ((poolScale * 0x19) >> 10) + extraRankDigits, THREAD_SMALL_STACK_SIZE, rdata.s_SmallStackPool);
	JitPool_Init(&gGT->JitPools.mediumStack, poolScale >> 7, THREAD_MEDIUM_STACK_SIZE, rdata.s_MediumStackPool);

	int numDriver = poolScale >> 9;
	if ((gameMode & MAIN_MENU) != 0)
	{
		numDriver = 4;
	}
	JitPool_Init(&gGT->JitPools.largeStack, numDriver + extraRacers, THREAD_LARGE_STACK_SIZE, rdata.s_LargeStackPool);

	int numParticle = poolScale >> 5;
	JitPool_Init(&gGT->JitPools.particle, numParticle, sizeof(struct Particle), rdata.s_ParticlePool);
	Chaos_InitParticleOwners();
	JitPool_Init(&gGT->JitPools.oscillator, numParticle, 0x18, rdata.s_OscillatorPool);
	JitPool_Init(&gGT->JitPools.rain, poolScale >> 9, sizeof(struct RainLocal), rdata.s_RainPool);

	// NOTE(aalhendi): Native reuses static RDATA scratch for existing PC memory headroom.
	gGT->ptrRenderBucketInstance = (void *)((u32)&rdata.s_STATIC_GNORMALZ[0] + 148);

	for (int i = 0; i < 3; i++)
	{
		struct JitPool *pool = (struct JitPool *)((char *)&gGT->JitPools.smallStack + (sizeof(struct JitPool) * i));
		int *pointer = (int *)pool->free.first;
		while (pointer != (int *)0x0)
		{
			*(int **)(pointer + 2) = pointer + 2;
			pointer = (int *)*pointer;
		}
	}

	for (int i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		data.PtrClipBuffer[i] = MEMPACK_AllocMem(MainDB_GetClipSize(gGT->levelID, gGT->numPlyrCurrGame) << 2, NULL);
	}
}

void MainInit_Drivers(struct GameTracker *gGT)
{
	u8 numPlyrCurrGame = gGT->numPlyrCurrGame;
	int gameMode = gGT->gameMode1;
	int numDrivers = RaceField_RacerCount(gameMode, gGT->cup.cupID, numPlyrCurrGame, g_config.extendedMultiplayer);
	if (sdata->loadedRaceFieldSize >= numPlyrCurrGame && sdata->loadedRaceFieldSize > 0)
	{
		numDrivers = sdata->loadedRaceFieldSize;
		for (int i = numPlyrCurrGame; i < numDrivers; i++)
		{
			if (VehBirth_GetModelByName(GAME_CHARACTER_METADATA[data.characterIDs[i]].name_Debug) == NULL)
			{
				numDrivers = i;
				break;
			}
		}
	}

	memset(gGT->drivers, 0, sizeof(gGT->drivers));
	memset(gGT->driversInRaceOrder, 0, sizeof(gGT->driversInRaceOrder));

	gGT->numBotsNextGame = 0;

	if ((gameMode & (GAME_CUTSCENE | ADVENTURE_ARENA | MAIN_MENU)) == 0)
	{
		BOTS_Adv_AdjustDifficulty(numDrivers);
	}

	GhostReplay_Init1();

	if (LOAD_IsOpen_RacingOrBattle())
	{
		RB_MinePool_Init();
	}

	// Spawn all players,
	// This MUST be in reverse order,
	// because of threadBucket linked list order
	for (int i = numPlyrCurrGame - 1; i >= 0; i--)
	{
		gGT->drivers[i] = VehBirth_Player(i);
	}

	// Spawn the bots admitted by the model batch.
	for (int i = numPlyrCurrGame; i < numDrivers; i++)
	{
		if (BOTS_Driver_Init(i) == NULL && sdata->loadedRaceFieldSize != 0)
		{
			// Keep the admitted prefix contiguous if a bot still cannot spawn.
			RaceField_CompactSpawnOrder(sdata->kartSpawnOrderArray, i);
			break;
		}
	}

	// If number of AIs is not zero
	if (gGT->numBotsNextGame != 0)
	{
		// Init AI engine sounds
		EngineAudio_InitOnce(0x10, HOWL_SFX_CENTER_NO_DISTORTION);
		EngineAudio_InitOnce(0x11, HOWL_SFX_CENTER_NO_DISTORTION);
	}

	// if this is main menu
	if ((gameMode & MAIN_MENU) != 0)
	{
		// fill up 4 players
		for (int i = numPlyrCurrGame; i < 4; i++)
		{
			gGT->drivers[i] = VehBirth_Player(i);
		}
	}

	// if you're in time trial, not main menu, not cutscene.
	// basically, if you're in time trial gameplay
	if ((gameMode & GAME_MODE_TIME_TRIAL_GAMEPLAY_MASK) == TIME_TRIAL)
	{
		GhostReplay_Init2();

		GhostTape_Start();

		struct Model **humanPlyrDriverModel = &gGT->threadBuckets[PLAYER].thread->inst->model;

		// that's characterIDs[1] from the MPK
		// humanGhost = *humanPlyrDriverModel,

		// then replace with intended P1 model
		*humanPlyrDriverModel = data.driverModelExtras[0].model;
	}
}

void MainInit_FinalizeInit(struct GameTracker *gGT)
{
	int i;
	int numPlyr;
	struct Driver *d;
	struct Level *lev1;
	struct Instance *inst;

	// === Naughty Dog Bug ===
	// Quitting a race while heldItem is warpball,
	// never resets this flag, and then the game
	// can not give warpball again until you reboot
	gGT->gameMode1 &= ~(WARPBALL_HELD);

	// enable collisions with all temporary walls
	// (adv hub doors, tiger temple teeth, etc)
	sdata->doorAccessFlags = 0;

	// add a bookmark
	MEMPACK_PushState();

	gGT->pushBuffer[0].distanceToScreen_PREV = 0x100;
	gGT->pushBuffer[0].distanceToScreen_CURR = 0x100;

	memset(gGT->threadBuckets, 0, sizeof(gGT->threadBuckets));
	gGT->threadBuckets[STATIC].boolCantPause = 1;
	gGT->threadBuckets[WARPPAD].boolCantPause = 1;
	gGT->threadBuckets[CAMERA].boolCantPause = 1;
	gGT->threadBuckets[HUD].boolCantPause = 1;

	// particles
	gGT->particleList_ordinary = NULL;
	gGT->particleList_heatWarp = NULL;
	gGT->numParticles = 0;

	// deadc0ed, FUN_8006c684
	// RNG stuff
	gGT->deadcoed_struct.state0 = 0x30215400;
	gGT->deadcoed_struct.state1 = 0x493583fe;

	for (i = 0; i < 12; i++)
	{
		gGT->DecalMP[i].inst = NULL;
		*(s16 *)&gGT->DecalMP[i].data[0] = 1000;

		gGT->DecalMP[i].ptrOT1 = 0;
		gGT->DecalMP[i].ptrOT2 = 0;
	}

	MainInit_JitPoolsReset(gGT);
	// Tracker animation and cached distances do not belong to the next race.
	memset(data.trackerTimer, 0, sizeof(data.trackerTimer));
	memset(data.trackerDist, 0, sizeof(data.trackerDist));
	memset(data.trackerType, 0, sizeof(data.trackerType));

	int customLaps;
	if (CustomCupRace_IsCustomCup(&sdata->customCupRace, gGT) &&
	    CustomCupRace_Current(&sdata->customCupRace, NULL, &customLaps))
	{
		gGT->numLaps = customLaps;
	}

	// Developer hack: force every race down to a single lap, with no exception
	// for mode. Applied here because this runs on the first frame after a level
	// loads.
	if (g_config.oneLapRaces)
	{
		gGT->numLaps = 1;
	}

	lev1 = gGT->level1;

	// NOTE(aalhendi): Native menu LEVs may publish no restart table.
	if (lev1->ptr_restart_points != NULL)
	// 0x1d7c
	{
		gGT->trackLength_x_numLaps_x_8 = lev1->ptr_restart_points[0].distToFinish * gGT->numLaps * 8;
	}

	MainInit_Drivers(gGT);

	// assume 1P fov
	numPlyr = 1;

	// if you are not in main menu
	if ((gGT->gameMode1 & MAIN_MENU) == 0)
	{
		numPlyr = gGT->numPlyrCurrGame;
	}

	// Initialize four PushBuffer, 4 main screens
	PushBuffer_Init(&gGT->pushBuffer[0], 0, numPlyr);
	PushBuffer_Init(&gGT->pushBuffer[1], 1, numPlyr);
	PushBuffer_Init(&gGT->pushBuffer[2], 2, numPlyr);
	PushBuffer_Init(&gGT->pushBuffer[3], 3, numPlyr);

	struct PushBuffer *pb;

	pb = &gGT->pushBuffer_UI;
	PushBuffer_Init(pb, 0, 1);

	pb->rot.x = 0x800;
	PushBuffer_SetPsyqGeom(pb);
	PushBuffer_SetMatrixVP(pb);

	if ((gGT->hudFlags & HUD_FLAG_INIT_UI_INSTANCES) != 0)
	{
		UI_INSTANCE_InitAll();
	}

	gGT->unk1cac[4] = 2;

	for (i = 0; i < (int)len(gGT->drivers); i++)
	{
		// get pointer to player structure of each driver
		d = gGT->drivers[i];

		// if pointer is not nullptr
		if (d == NULL)
		{
			continue;
		}

		inst = d->instSelf;
		if (inst != 0)
		{
			inst->scale = (SVec3){0xccc, 0xccc, 0xccc};
		}

		if (i < gGT->numPlyrCurrGame)
		{
			CAM_Init(&gGT->cameraDC[i], i, d, &gGT->pushBuffer[i]);

			// freeze camera of P1, only in main menu
			if (((gGT->gameMode1 & MAIN_MENU) == 0) || (i < 1))
			{
				// remove frozen camera flag
				gGT->cameraDC[i].flags &= ~CAMERA_FLAG_FROZEN;
			}
			else
			{
				gGT->cameraDC[i].flags |= CAMERA_FLAG_FROZEN;
			}
		}
	}

	if (gGT->levelID == MAIN_MENU_LEVEL)
	{
		// 30 seconds
		gGT->demoCountdownTimer = 900;
	}

	// copy InstDef to InstancePool
	INSTANCE_LevInitAll(lev1->ptrInstDefs, lev1->numInstances);

	// Debug_ToggleNormalSpawn == normal spawn
	if (gGT->Debug_ToggleNormalSpawn != 0)
	{
		MainGameStart_Initialize(gGT, 1);

		if (g_config.skipStartCountdown)
		{
			MainGameStart_SkipCountdown(gGT);
		}

		if (gGT->boolDemoMode != 0)
		{
			for (i = 0; i < gGT->numPlyrCurrGame; i++)
			{
				BOTS_Driver_Convert(gGT->drivers[i]);
			}
		}
	}

	// execute all camera thread update functions
	ThTick_RunBucket(gGT->threadBuckets[CAMERA].thread);

// dont write unused variables

	// Used in Coco Park, encoded as Blue
	*(int *)&gGT->db[0].drawEnv.isbg = lev1->clearColorRGBA << 8;
	*(int *)&gGT->db[1].drawEnv.isbg = lev1->clearColorRGBA << 8;

	if ((gGT->numPlyrCurrGame == 1) && (lev1->clearColor[0].enable != 0) && (lev1->clearColor[1].enable != 0))
	{
		// set isbg of both DBs to false
		gGT->db[0].drawEnv.isbg = 0;
		gGT->db[1].drawEnv.isbg = 0;
	}
	else
	{
		// set isbg of both DBs to true
		gGT->db[0].drawEnv.isbg = 1;
		gGT->db[1].drawEnv.isbg = 1;
	}

	if (lev1 != NULL)
	{
		if (lev1->ptr_mesh_info != NULL)
		{
			LevInstDef_UnPack(lev1->ptr_mesh_info);
		}
	}

	MainInit_VisMem(gGT);

	MainInit_RainBuffer(gGT);

	// animates water, 1P mode
	AnimateWater1P(gGT->timer, lev1->numWaterVertices, lev1->ptr_water, lev1->ptr_tex_waterEnvMap, lev1->visOVertSrc);

	gGT->pushBuffer_UI.fadeFromBlack_desiredResult = 0x1000;
	gGT->pushBuffer_UI.fade_step = 0x200;

	numPlyr = gGT->numPlyrCurrGame;

	// stars
	gGT->stars.numStars = sdata->highDetailSplitScreenLevel ? lev1->stars.numStars : (s16)(lev1->stars.numStars / numPlyr);
	gGT->stars.spread = lev1->stars.spread;
	gGT->stars.seed = lev1->stars.seed;
	gGT->stars.distance = lev1->stars.distance;

	// confetti
	gGT->confetti.numParticles_currWord = 0;
	gGT->confetti.numParticles_max = 0;
	gGT->confetti.vanishRate = 0;
	gGT->confetti.velY = -10;

	for (i = 0; i < 4; i++)
	{
		gGT->winnerIndex[i] = 0;
	}
	if ((gGT->gameMode1 & GAME_CUTSCENE) != 0)
	{
		// freecam mode
		gGT->cameraDC[0].cameraMode = CAMERA_MODE_FREECAM;

		// disable all HUD flags
		gGT->hudFlags = 0;

		CS_Cutscene_Start();
	}

	if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
	{
		// 0
		if (gGT->podiumRewardID != NOFUNC)
		{
			CS_Podium_FullScene_Init();
		}
	}

	PickupBots_Init();
}

int MainInit_StringToLevID(char *str)
{
	for (int levelID = 0; levelID < 0x41; levelID++)
	{
		char *debugName = data.metaDataLEV[levelID].name_Debug;

		if (strncmp(debugName, str, strlen(debugName)) == 0)
		{
			return levelID;
		}
	}

	return 0;
}

void MainInit_VRAMClear()
{
	DRAWENV drawEnv;

	struct
	{
		int a;
		s16 b1, b2, c, d, e, f;
	} commands;

	SetDefDrawEnv(&drawEnv, 0, 0, 0x400, 0x200);
	drawEnv.dfe = '\x01';
	PutDrawEnv(&drawEnv);

	commands.a = 0x3ffffff;
	commands.b1 = 0;
	commands.b2 = 0x200;
	commands.c = 0;
	commands.d = 0;
	commands.e = 0x3ff;
	commands.f = 0x1ff;
	DrawOTag(&commands);

	commands.d = 0x1ff;
	commands.f = 1;
	DrawOTag(&commands);
}

// Native wraps the VRAM page moves in a platform frame for presentation.
void MainInit_VRAMDisplay()
{
	RECT r;
	DR_MOVE move;

	s16 x[2];
	s16 y[2];

	x[0] = 0;
	x[1] = 0x100;

	y[0] = 0;
	y[1] = 0x128;

	for (int i = 0; i < 2; i++)
	{
		for (int j = 0; j < 2; j++)
		{
			r.x = x[i] + 0x200;
			r.y = 0x10c;
			r.w = 0x100;
			r.h = 0xd8;

			SetDrawMove(&move, &r, x[i], y[j]);

			move.tag |= 0xffffff;

			DrawOTag(&move);
			DrawSync(0);
		}
	}

	Platform_PresentVRAMDisplay();
}
