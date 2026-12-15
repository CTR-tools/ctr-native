#include "MainPools.h"
#include <common.h>
#include <race_field.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/custom-tracks/native_track_library.h>

enum
{
	MAIN_INIT_POOL_COUNT = 8,
	// Races hold twice the retail objects: effects and custom rules can pile them up.
	MAIN_INIT_RACE_OBJECT_SCALE = 2,
	// Gem Stone Valley has the most pads: five cups and two relic-only ones.
	MAIN_INIT_HUB_MAX_PADS = ADV_REWARD_GEM_COUNT + 2,
	// Retail pads ask for one thing; a custom adventure's can ask for several.
	MAIN_INIT_EXTRA_PAD_REQUIREMENTS = MAIN_INIT_HUB_MAX_PADS * (AH_REQUIREMENT_MAX_COUNT - 1),
	// Its doors, at most two in a hub, and its boss garage show theirs too.
	MAIN_INIT_OPENING_REQUIREMENTS = (2 + 1) * AH_REQUIREMENT_MAX_COUNT,
	MAIN_INIT_EXTRA_REQUIREMENT_INSTANCES = (MAIN_INIT_EXTRA_PAD_REQUIREMENTS + MAIN_INIT_OPENING_REQUIREMENTS) * AH_REQUIREMENT_PART_COUNT,
	// It can also show every reward of a portal, where retail shows one in a hub this full, and more
	// pause icons.
	MAIN_INIT_EXTRA_REWARD_INSTANCES = MAIN_INIT_HUB_MAX_PADS * (WPIS_PRIZE_COUNT - 1) + AH_PAUSE_MEMBER_COUNT - AH_PAUSE_RETAIL_MEMBER_COUNT,
	MAIN_INIT_CUSTOM_ADVENTURE_INSTANCES = MAIN_INIT_EXTRA_REWARD_INSTANCES + MAIN_INIT_EXTRA_REQUIREMENT_INSTANCES,
	MAIN_INIT_RENDER_ENTRY_BYTES = 2 * sizeof(void *),
};

struct MainInitPoolSpec
{
	struct JitPool *pool;
	int count;
	int itemSize;
	char *name;
};

static void MainInit_GetPoolSpecs(struct GameTracker *gGT, struct MainInitPoolSpec *specs)
{
	u32 gameMode = gGT->gameMode1;
	int poolScale = 0x800;
	int renderBucketSize = 0x800;
	int objectScale = 1;
	if ((gameMode & ADVENTURE_ARENA) == 0)
	{
		poolScale = (gameMode & MAIN_MENU) != 0 ? 0x400 : MAIN_POOL_MAX_SCALE;
		renderBucketSize = poolScale;
		objectScale = (gameMode & MAIN_MENU) != 0 ? 1 : MAIN_INIT_RACE_OBJECT_SCALE;
		if ((gameMode & MAIN_MENU) != 0 && gGT->levelID == ADVENTURE_GARAGE)
		{
			renderBucketSize = 0x800;
		}
	}

	const int extraRacers = RaceField_ExtraPoolSlots(sdata->loadedRaceFieldSize);
	const int extraRankDigits = sdata->loadedRaceFieldSize >= 10 ? gGT->numPlyrCurrGame : 0;
	// Each extra kart can use an instance for itself and another for its wake.
	int instanceCount = (renderBucketSize >> 5) * objectScale + 2 * extraRacers + extraRankDigits;
	if (AdventureSession_IsCustom())
	{
		instanceCount += MAIN_INIT_CUSTOM_ADVENTURE_INSTANCES;
	}
	if (gGT->level1 != NULL && NativeTrackRegistry_Get(NativeTrackLibrary_Current(), gGT->levelID) != NULL)
	{
		enum { CUSTOM_TRACK_MAX_INSTANCE_POOL = 1024 };
		u32 available = CUSTOM_TRACK_MAX_INSTANCE_POOL - instanceCount;
		instanceCount += (int)(gGT->level1->numInstances < available ? gGT->level1->numInstances : available);
	}
	int numDriver = (gameMode & MAIN_MENU) != 0 ? 4 : poolScale >> 9;
	int numParticle = poolScale >> 5;
	const struct MainInitPoolSpec layout[MAIN_INIT_POOL_COUNT] = {
		{&gGT->JitPools.thread, ((renderBucketSize * 3) >> 7) * objectScale + extraRacers + extraRankDigits, sizeof(struct Thread), rdata.s_ThreadPool},
		{&gGT->JitPools.instance, instanceCount, sizeof(struct Instance) + sizeof(struct InstDrawPerPlayer) * gGT->numPlyrCurrGame, rdata.s_InstancePool},
		{&gGT->JitPools.smallStack, ((poolScale * 0x19) >> 10) * objectScale + extraRankDigits, THREAD_SMALL_STACK_SIZE, rdata.s_SmallStackPool},
		{&gGT->JitPools.mediumStack, (poolScale >> 7) * objectScale, THREAD_MEDIUM_STACK_SIZE, rdata.s_MediumStackPool},
		{&gGT->JitPools.largeStack, numDriver + extraRacers, THREAD_LARGE_STACK_SIZE, rdata.s_LargeStackPool},
		{&gGT->JitPools.particle, numParticle, sizeof(struct Particle), rdata.s_ParticlePool},
		{&gGT->JitPools.oscillator, numParticle, 0x18, rdata.s_OscillatorPool},
		{&gGT->JitPools.rain, poolScale / MAIN_POOL_RAIN_DIVISOR, sizeof(struct RainLocal), rdata.s_RainPool},
	};
	memcpy(specs, layout, sizeof(layout));
}

// One entry per instance and viewport, plus the terminator.
static int MainInit_GetRenderListSize(const struct MainInitPoolSpec *specs, int numPlayers)
{
	for (int i = 0; i < MAIN_INIT_POOL_COUNT; i++)
	{
		if (specs[i].pool == &sdata->gGT->JitPools.instance)
		{
			return (specs[i].count * numPlayers + 1) * MAIN_INIT_RENDER_ENTRY_BYTES;
		}
	}
	return 0;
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

void MainInit_JitPoolsNew(struct GameTracker *gGT)
{
	struct MainInitPoolSpec specs[MAIN_INIT_POOL_COUNT];
	MainInit_GetPoolSpecs(gGT, specs);
	MEMPACK_PushState();
	for (int i = 0; i < MAIN_INIT_POOL_COUNT; i++)
	{
		JitPool_Init(specs[i].pool, specs[i].count, specs[i].itemSize, specs[i].name);
		if (specs[i].pool == &gGT->JitPools.thread)
		{
			Chaos_InitThreadOwners();
		}
		if (specs[i].pool == &gGT->JitPools.particle)
		{
			Chaos_InitParticleOwners();
		}
	}

	gGT->ptrRenderBucketInstance = MEMPACK_AllocMem(MainInit_GetRenderListSize(specs, gGT->numPlyrCurrGame), NULL);
	for (int i = 0; i < 3; i++)
	{
		struct JitPool *pool = (struct JitPool *)((char *)&gGT->JitPools.smallStack + sizeof(struct JitPool) * i);
		int *pointer = (int *)pool->free.first;
		while (pointer != NULL)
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
