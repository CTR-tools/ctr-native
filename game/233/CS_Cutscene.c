#include <common.h>

// for oxide intro and ND box
void CS_Cutscene_Start(void)
{
	struct CsThreadInitData initData;
	// NOTE(aalhendi): Retail reserves 32 unused bytes in this call frame.
	u8 unusedWorkspace[0x20];

	struct GameTracker *gGT;
	(void)unusedWorkspace;

	CS_Thread_Init(0, "introcam", 0, 0, 0);

	gGT = GAME_TRACKER;
	if ((gGT->gameMode2 & CREDITS) != 0)
	{
		cs_isCutsceneOver = 0;

		CS_Credits_Init();

		CS_Instance_InitMatrix();
		return;
	}

	if (gGT->levelID != NAUGHTY_DOG_CRATE)
	{
		return;
	}

	CS_Instance_InitMatrix();

	initData.podiumPos.x = 0;
	initData.podiumPos.y = 0;
	initData.podiumPos.z = 0;
	initData.rot.x = 0;
	initData.rot.y = 0;
	initData.rot.z = 0;
	initData.characterPos.x = 0;
	initData.characterPos.y = 0;
	initData.characterPos.z = 0;

	CS_Thread_Init(NDI_BOX_BOX_01, "BOX_01", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_BOX_02, "BOX_02", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_BOX_02_BOTTOM, "BOX_02_BOTTOM", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_BOX_02_FRONT, "BOX_02_FRONT", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_BOX_02A, "BOX_02A", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_BOX_03, "BOX_03", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_CODE, "CODE", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_GLOW, "GLOW", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_LID, "LID", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_LIDB, "LIDB", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_LIDC, "LIDC", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_LIDD, "LIDD", &initData, 0, 0);
	CS_Thread_Init(NDI_BOX_LID2, "LID2", &initData, 0, 0);
	CS_Thread_Init(NDI_KART0, "KART0", &initData, 0, 0);
	CS_Thread_Init(NDI_KART1, "KART1", &initData, 0, 0);
	CS_Thread_Init(NDI_KART2, "KART2", &initData, 0, 0);
	CS_Thread_Init(NDI_KART3, "KART3", &initData, 0, 0);
	CS_Thread_Init(NDI_KART6, "KART6", &initData, 0, 0);
	CS_Thread_Init(NDI_KART7, "KART7", &initData, 0, 0);
}
