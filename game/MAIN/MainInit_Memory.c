#include <common.h>

u8 primMem_SizePerLEV_1P[0x1c] CTR_PSX_MATCH_SECTION(".data.primMem_SizePerLEV_1P") = {0x5f, 0x67, 0x67, 0x5f, 0x6e, 0x5f, 0x67, 0x67, 0x67, 0x5f,
                                                                                       0x67, 0x5f, 0x5f, 0x5f, 0x5f, 0x67, 0x5f, 0x5f, 0x5f, 0x5f,
                                                                                       0x5f, 0x5f, 0x5f, 0x5f, 0x5f, 0x00, 0x00, 0x00};
u8 primMem_SizePerLEV_2P[0x1c] CTR_PSX_MATCH_SECTION(".data.primMem_SizePerLEV_2P") = {0xdc, 0x78, 0xa0, 0x88, 0x78, 0x78, 0xaa, 0x7d, 0x78, 0x78,
                                                                                       0x8a, 0x7a, 0x7e, 0x78, 0xdc, 0x91, 0x78, 0x78, 0x78, 0x78,
                                                                                       0x78, 0x78, 0x78, 0x78, 0x78, 0x00, 0x00, 0x00};
u8 primMem_SizePerLEV_4P[0x1c] CTR_PSX_MATCH_SECTION(".data.primMem_SizePerLEV_4P") = {0x96, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96,
                                                                                       0x96, 0x96, 0x91, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96, 0x96,
                                                                                       0x96, 0x96, 0x96, 0x96, 0x96, 0x00, 0x00, 0x00};

char s_TRACKING[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_TRACKING") = "TRACKING";
char s_FOLLOWER[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_FOLLOWER") = "FOLLOWER";
char s_STARTTEXT[0xC] CTR_PSX_MATCH_SECTION(".rdata.s_STARTTEXT") = "STARTTEXT";
char s_BLADE[8] CTR_PSX_MATCH_SECTION(".data.s_BLADE") = "BLADE";
char s_TURBO[8] CTR_PSX_MATCH_SECTION(".data.s_TURBO") = "TURBO";
char s_SPRING[8] CTR_PSX_MATCH_SECTION(".data.s_SPRING") = "SPRING";
char s_GATE[8] CTR_PSX_MATCH_SECTION(".data.s_GATE") = "GATE";
char s_NO_FUNC[8] CTR_PSX_MATCH_SECTION(".data.s_NO_FUNC") = "NO_FUNC";
char s_PLAYER[8] CTR_PSX_MATCH_SECTION(".data.s_PLAYER") = "PLAYER";
char s_PLYR[8] CTR_PSX_MATCH_SECTION(".data.s_PLYR") = "PLYR";
char s_ROBOT[8] CTR_PSX_MATCH_SECTION(".data.s_ROBOT") = "ROBOT";
char s_RBOT[8] CTR_PSX_MATCH_SECTION(".data.s_RBOT") = "RBOT";
char s_STATIC[8] CTR_PSX_MATCH_SECTION(".data.s_STATIC") = "STATIC";
char s_STAT[8] CTR_PSX_MATCH_SECTION(".data.s_STAT") = "STAT";
char s_MINE[8] CTR_PSX_MATCH_SECTION(".data.s_MINE") = "MINE";
char s_WARPPAD[8] CTR_PSX_MATCH_SECTION(".data.s_WARPPAD") = "WARPPAD";
char s_WRPD[8] CTR_PSX_MATCH_SECTION(".data.s_WRPD") = "WRPD";
char s_TRKG[8] CTR_PSX_MATCH_SECTION(".data.s_TRKG") = "TRKG";
char s_BURST[8] CTR_PSX_MATCH_SECTION(".data.s_BURST") = "BURST";
char s_BRST[8] CTR_PSX_MATCH_SECTION(".data.s_BRST") = "BRST";
char s_BLOWUP[8] CTR_PSX_MATCH_SECTION(".data.s_BLOWUP") = "BLOWUP";
char s_BLWP[8] CTR_PSX_MATCH_SECTION(".data.s_BLWP") = "BLWP";
char s_TURBO_again[8] CTR_PSX_MATCH_SECTION(".data.s_TURBO_again") = "TURBO";
char s_TRBO[8] CTR_PSX_MATCH_SECTION(".data.s_TRBO") = "TRBO";
char s_SPIDER[8] CTR_PSX_MATCH_SECTION(".data.s_SPIDER") = "SPIDER";
char s_SPDR[8] CTR_PSX_MATCH_SECTION(".data.s_SPDR") = "SPDR";
char s_FLWR[8] CTR_PSX_MATCH_SECTION(".data.s_FLWR") = "FLWR";
char s_STXT[8] CTR_PSX_MATCH_SECTION(".data.s_STXT") = "STXT";
char s_OTHER[8] CTR_PSX_MATCH_SECTION(".data.s_OTHER") = "OTHER";
char s_OTHR[8] CTR_PSX_MATCH_SECTION(".data.s_OTHR") = "OTHR";
char s_AKUAKU[8] CTR_PSX_MATCH_SECTION(".data.s_AKUAKU") = "AKUAKU";
char s_AKUU[8] CTR_PSX_MATCH_SECTION(".data.s_AKUU") = "AKUU";
char s_CAMERA[8] CTR_PSX_MATCH_SECTION(".data.s_CAMERA") = "CAMERA";
char s_CAMR[8] CTR_PSX_MATCH_SECTION(".data.s_CAMR") = "CAMR";
char s_HUD[4] CTR_PSX_MATCH_SECTION(".data.s_HUD") = "HUD";
char s_THUD[8] CTR_PSX_MATCH_SECTION(".data.s_THUD") = "THUD";
char s_PAUSE[8] CTR_PSX_MATCH_SECTION(".data.s_PAUSE") = "PAUSE";
char s_PAUS[8] CTR_PSX_MATCH_SECTION(".data.s_PAUS") = "PAUS";
// NOTE(aalhendi): Sibling MAIN units address g_gameTrackerPtr via $gp in retail.
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".sdata");

void MainInit_RainBuffer(struct GameTracker *gGT)
{
	{
		int i;
		for (i = 0; i < gGT->numPlyrCurrGame; i++)
		{
			gGT->rainBuffer[i] = gGT->level1->rainBuffer;

			gGT->rainBuffer[i].numParticles_curr /= gGT->numPlyrCurrGame;
			gGT->rainBuffer[i].numParticles_max = (u16)gGT->rainBuffer[i].numParticles_max / gGT->numPlyrCurrGame;
		}
	}
}

void MainInit_PrimMem(struct GameTracker *gGT)
{
	s32 size1P = 95;
	s32 size2P = 120;
	s32 size4P = 150;
	// NOTE(aalhendi): Keep the first database argument live before the size shifts.
	struct PrimMem *firstPrim;

	if (gGT->levelID == ADVENTURE_GARAGE)
	{
		MainDB_PrimMem(&gGT->db[0].primMem, 0x1b800);
		MainDB_PrimMem(&gGT->db[1].primMem, 0x1b800);
		return;
	}

	if ((gGT->gameMode1 & MAIN_MENU) != 0)
	{
		MainDB_PrimMem(&gGT->db[0].primMem, 0x17c00);
		MainDB_PrimMem(&gGT->db[1].primMem, 0x17c00);
		return;
	}

	switch (gGT->numPlyrCurrGame)
	{
	case 0:
		MainDB_PrimMem(&gGT->db[0].primMem, 0x25800);
		MainDB_PrimMem(&gGT->db[1].primMem, 0x25800);
		return;

	case 1:
	{
		struct GameTracker *caseTracker;
		caseTracker = GAME_TRACKER;
		if ((caseTracker->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			MainDB_PrimMem(&gGT->db[0].primMem, 0x1c000);
			MainDB_PrimMem(&gGT->db[1].primMem, 0x1c000);
			return;
		}

		if ((u32)(caseTracker->levelID - INTRO_RACE_TODAY) < 9)
		{
			MainDB_PrimMem(&gGT->db[0].primMem, 0x1e000);
			MainDB_PrimMem(&gGT->db[1].primMem, 0x1e000);
			return;
		}

		if (gGT->levelID < GEM_STONE_VALLEY)
		{
			size1P = GAME_PRIM_MEM_SIZES_1P[gGT->levelID];
		}
		firstPrim = &gGT->db[0].primMem;
		CTR_PSX_DEPEND_VALUE(size1P, firstPrim);
		size4P = size1P << 10;
#ifdef CTR_NATIVE
		// NOTE(aalhendi): Native keeps the zero-sized allocation early return.
		if (size4P == 0)
		{
			return;
		}
#endif
		MainDB_PrimMem(firstPrim, size4P);
		MainDB_PrimMem(&gGT->db[1].primMem, size4P);
		break;
	}

	case 2:
		if (gGT->levelID < GEM_STONE_VALLEY)
		{
			size2P = GAME_PRIM_MEM_SIZES_2P[gGT->levelID];
		}
		firstPrim = &gGT->db[0].primMem;
		CTR_PSX_DEPEND_VALUE(size2P, firstPrim);
		size4P = size2P << 10;
#ifdef CTR_NATIVE
		// NOTE(aalhendi): Native keeps the zero-sized allocation early return.
		if (size4P == 0)
		{
			return;
		}
#endif
		MainDB_PrimMem(firstPrim, size4P);
		MainDB_PrimMem(&gGT->db[1].primMem, size4P);
		break;

	case 3:
	case 4:
		if (gGT->levelID < GEM_STONE_VALLEY)
		{
			size4P = GAME_PRIM_MEM_SIZES_4P[gGT->levelID];
		}
		firstPrim = &gGT->db[0].primMem;
		CTR_PSX_DEPEND_VALUE(size4P, firstPrim);
		size4P <<= 10;
#ifdef CTR_NATIVE
		// NOTE(aalhendi): Native keeps the zero-sized allocation early return.
		if (size4P == 0)
		{
			return;
		}
#endif
		MainDB_PrimMem(firstPrim, size4P);
		MainDB_PrimMem(&gGT->db[1].primMem, size4P);
		break;

	default:
		return;
	}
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
	u32 gameMode = gGT->gameMode1;

	if ((gameMode & MAIN_MENU) != 0)
	{
		MainDB_OTMem(&gGT->db[0].otMem, 0x1800);
		MainDB_OTMem(&gGT->db[1].otMem, 0x1800);
	}
	else if ((gameMode & ADVENTURE_ARENA) != 0)
	{
		MainDB_OTMem(&gGT->db[0].otMem, 0x2c00);
		MainDB_OTMem(&gGT->db[1].otMem, 0x2c00);
	}
	else if ((gameMode & BATTLE_MODE) != 0)
	{
		MainDB_OTMem(&gGT->db[0].otMem, 0x8000);
		MainDB_OTMem(&gGT->db[1].otMem, 0x8000);
	}
	else if (gGT->numPlyrCurrGame >= 3)
	{
		MainDB_OTMem(&gGT->db[0].otMem, 0x3000);
		MainDB_OTMem(&gGT->db[1].otMem, 0x3000);
	}
	else
	{
		MainDB_OTMem(&gGT->db[0].otMem, 0x2000);
		MainDB_OTMem(&gGT->db[1].otMem, 0x2000);
	}

	// 0x1000 per player, plus 0x18 for linking
	gGT->otSwapchainDB[0] = MEMPACK_AllocMem((gGT->numPlyrCurrGame << 12) | 0x18, s_ot0);
	gGT->otSwapchainDB[1] = MEMPACK_AllocMem((gGT->numPlyrCurrGame << 12) | 0x18, s_ot1);
}
