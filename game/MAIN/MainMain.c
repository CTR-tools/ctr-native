#include <common.h>

char kartHwlPath[0x14] CTR_PSX_MATCH_SECTION(".data.kartHwlPath") = "\\sounds\\kart.hwl;1";

char s_PathTo_Bigfile[0x14] CTR_PSX_MATCH_SECTION(".rdata.s_PathTo_Bigfile") = "\\BIGFILE.BIG;1";
s32 mainGameState CTR_PSX_MATCH_SECTION(".sdata.mainGameState") = 0;
LoadStage g_loadingStage CTR_PSX_MATCH_SECTION(".sdata.g_loadingStage") = LOAD_IDLE;
u32 g_loadingLevIdToLoad CTR_PSX_MATCH_SECTION(".sdata.g_loadingLevIdToLoad") = MAIN_MENU_LEVEL;
u32 g_loadingAddBitsConfig0 CTR_PSX_MATCH_SECTION(".sdata.g_loadingAddBitsConfig0") = 0;
u32 g_loadingRemBitsConfig0 CTR_PSX_MATCH_SECTION(".sdata.g_loadingRemBitsConfig0") = 0;
u32 g_loadingAddBitsConfig8 CTR_PSX_MATCH_SECTION(".sdata.g_loadingAddBitsConfig8") = 0;
u32 g_loadingRemBitsConfig8 CTR_PSX_MATCH_SECTION(".sdata.g_loadingRemBitsConfig8") = 0;
struct BigHeader *ptrBigfile1 CTR_PSX_MATCH_SECTION(".sbss.ptrBigfile1") = NULL;
char **lngStrings CTR_PSX_MATCH_SECTION(".sbss.lngStrings") = NULL;
s16 boolDraw3D_AdvMask CTR_PSX_MATCH_SECTION(".sbss.boolDraw3D_AdvMask") = 0;
s32 boolSoundPaused CTR_PSX_MATCH_SECTION(".sbss.boolSoundPaused") = 0;
MainMenuState mainMenuState CTR_PSX_MATCH_SECTION(".bss.mainMenuState") = MAIN_MENU_TITLE;
// NOTE(aalhendi): MainMain shared the retail MAIN TU, so tracker and gamepad pointers use $gp.
extern struct GameTracker *g_gameTrackerPtr CTR_PSX_MATCH_SECTION(".sdata");
extern struct GamepadSystem *g_gamepadsPtr CTR_PSX_MATCH_SECTION(".sdata");

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
#include <platform/native_perf.h>
#include <platform/native_replay_scheduler.h>
#include <platform/native_savestate.h>
#endif

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
static struct NativePerfFrameInfo MainPerf_FrameInfo(struct GameTracker *gGT)
{
	struct NativePerfFrameInfo info;

	info.frameCounter = frameCounter;
	info.timer = gGT->timer;
	info.levelID = gGT->levelID;
	info.gameMode1 = gGT->gameMode1;
	info.loadingStage = g_loadingStage;
	info.boolDemoMode = gGT->boolDemoMode;
	info.numPlyrCurrGame = gGT->numPlyrCurrGame;
	info.elapsedTimeMS = gGT->elapsedTimeMS;
	info.vsyncTillFlip = vsyncTillFlip;
	info.vSync_between_drawSync = gGT->vSync_between_drawSync;
	info.frameTimer_VsyncCallback = gGT->frameTimer_VsyncCallback;

	return info;
}

static struct NativeReplaySchedulerFrameInfo MainReplayScheduler_FrameInfo(struct GameTracker *gGT)
{
	struct NativeReplaySchedulerFrameInfo info;

	info.frameTimer = gGT->frameTimer_VsyncCallback;
	info.frameCounter = frameCounter;
	info.timer = gGT->timer;
	info.framesInThisLEV = gGT->framesInThisLEV;
	info.elapsedTimeMS = gGT->elapsedTimeMS;
	info.msInThisLEV = gGT->msInThisLEV;
	info.elapsedEventTime = gGT->elapsedEventTime;
	info.mainGameState = mainGameState;
	info.loadingStage = g_loadingStage;
	info.levelID = gGT->levelID;
	info.mixRandomNumber = (u32)randomNumber;
	info.audioRNG = audioRNG;
	info.deadcoed0 = (u32)gGT->deadcoed_struct.state0;
	info.deadcoed1 = (u32)gGT->deadcoed_struct.state1;
	info.advRng0 = advRng.state0;
	info.advRng1 = advRng.state1;

	return info;
}
#endif

// NOTE(aalhendi): Retail compiles state-0 initialization inline inside main
// (0x8003c614-0x8003c984). Native also exports StateZero() so host harnesses
// can observe boot initialization directly.
static inline void Main_StateZeroBody(void)
{
	u32 vramSize;

	memset(GAME_TRACKER, 0, sizeof(*GAME_TRACKER));

	// Set Video Mode to NTSC
	SetVideoMode(0);
	ResetCallback();

#define MEMPACK_SIZE 0x200000 // 2mb

	MEMPACK_Init(MEMPACK_SIZE);
	LOAD_InitCD();
	RaceFlag_SetFullyOffScreen();

	ResetGraph(0);
	SetGraphDebug(0);

	MainInit_VRAMClear();

	SetDispMask(1);

	SetDefDrawEnv(&GAME_TRACKER->db[0].drawEnv, 0, 0, 0x200, 0xd8);
	SetDefDrawEnv(&GAME_TRACKER->db[1].drawEnv, 0, 0x128, 0x200, 0xd8);
	SetDefDispEnv(&GAME_TRACKER->db[0].dispEnv, 0, 0x128, 0x200, 0xd8);
	SetDefDispEnv(&GAME_TRACKER->db[1].dispEnv, 0, 0, 0x200, 0xd8);

	GAME_TRACKER->db[0].dispEnv.screen.x = 0;
	GAME_TRACKER->db[0].dispEnv.screen.y = 0xc;
	GAME_TRACKER->db[0].dispEnv.screen.w = 0x100;
	GAME_TRACKER->db[0].dispEnv.screen.h = 0xd8;

	GAME_TRACKER->db[1].dispEnv.screen.x = 0;
	GAME_TRACKER->db[1].dispEnv.screen.y = 0xc;
	GAME_TRACKER->db[1].dispEnv.screen.w = 0x100;
	GAME_TRACKER->db[1].dispEnv.screen.h = 0xd8;

	GAME_TRACKER->db[0].drawEnv.isbg = 1;
	GAME_TRACKER->db[0].drawEnv.r0 = 0;
	GAME_TRACKER->db[0].drawEnv.g0 = 0;
	GAME_TRACKER->db[0].drawEnv.b0 = 0;

	GAME_TRACKER->db[1].drawEnv.isbg = 1;
	GAME_TRACKER->db[1].drawEnv.r0 = 0;
	GAME_TRACKER->db[1].drawEnv.g0 = 0;
	GAME_TRACKER->db[1].drawEnv.b0 = 0;

	// default number of lives in battle
	// this is left over from prototypes, useless in retail
	GAME_TRACKER->battleLifeLimit = 5;

	// 30 second counter
	GAME_TRACKER->constVal_9000 = 9000;

	GAME_TRACKER->battleSetup.enabledWeapons |= BATTLE_DEFAULT_WEAPON_FLAGS;

	// set lap count to 3
	GAME_TRACKER->numLaps = 3;
	GAME_TRACKER->numPlyrCurrGame = 1;
	GAME_TRACKER->numPlyrNextGame = 1;
#ifdef CTR_NATIVE
	GAME_TRACKER->battleSetup.teamOfEachPlayer[0] = 0;
	GAME_TRACKER->battleSetup.teamOfEachPlayer[1] = 1;
	GAME_TRACKER->battleSetup.teamOfEachPlayer[2] = 2;
	GAME_TRACKER->battleSetup.teamOfEachPlayer[3] = 3;
#else
	*(u32 *)&GAME_TRACKER->battleSetup.teamOfEachPlayer = 0x3020100;
#endif

	// traffic light countdown timer, set to negative one second
	GAME_TRACKER->trafficLightsTimer = 0xfffffc40;

	Timer_Init();
	EnterCriticalSection();
	MainDrawCb_DrawSyncPtr = (void *)(u32)DrawSyncCallback(&MainDrawCb_DrawSync);
	ExitCriticalSection();

	MEMCARD_InitCard();
	VSync(0);
	GAMEPAD_Init(g_gamepadsPtr);
	VSync(0);
	GAMEPAD_GetNumConnected(g_gamepadsPtr);

	// Get CD Position of BIGFILE
	ptrBigfile1 = LOAD_ReadDirectory(s_PathTo_Bigfile);

	// English=1
	LOAD_LangFile((int)ptrBigfile1, 1);
	GAMEPROG_NewGame_OnBoot();
	GAME_TRACKER->overlayIndex_null_notUsed = 0;

	GAME_TRACKER->levelID = NAUGHTY_DOG_CRATE;
#ifdef CTR_NATIVE
	memcpy(GAME_TRACKER->levelName, s_ndi, 4);
#else
	CTR_PSX_OBSERVE_MEMORY(GAME_TRACKER->levelID);
	*(u32 *)GAME_TRACKER->levelName = *(const u32 *)s_ndi_needToRename;
#endif

	InitGeom();
	SetGeomOffset(0x100, 0x78); // width/2, height/2
	SetGeomScreen(0x140);       // "distance" to screen, alters FOV

	// NOTE(aalhendi): Retail calls 0x8006ae74 here; keep the verified depth
	// scale setup on every target.
	RenderBucket_InitDepthGTE();
	// NOTE(aalhendi): Retail bakes these authored matrix tables in place.
	Vector_BakeMatrixTable();

	GAME_TRACKER->swapchainIndex = 0;
	GAME_TRACKER->backBuffer = &GAME_TRACKER->db[0];

	GAME_TRACKER->overlayIndex_EndOfRace = 0xff;
	GAME_TRACKER->overlayIndex_LOD = OVERLAY_INDEX_NONE;
	GAME_TRACKER->overlayIndex_Threads = OVERLAY_INDEX_NONE;

	PutDispEnv(&GAME_TRACKER->db[1].dispEnv);
	PutDrawEnv(&GAME_TRACKER->db[1].drawEnv);
	DrawSync(0);

	// Load Intro TIM for "SCEA Presents" from VRAM file
	LOAD_VramFile(ptrBigfile1, 0x1fd, NULL, &vramSize, -1);
	MainInit_VRAMDisplay();

	// \SOUNDS\KART.HWL;1
	howl_InitGlobals(kartHwlPath);

	VSyncCallback(MainDrawCb_Vsync);

	Music_SetIntro();
	CseqMusic_StopAll();
	CseqMusic_Start(CSEQ_SONG_LEVEL, 0, NULL, 0, 0);
	Music_Start(0);

	// "Start your engines, for Sony Computer..."
	CDSYS_XAPlay(CDSYS_XA_TYPE_EXTRA, 0x50);

	while (XA_State != 0)
	{
#ifdef CTR_NATIVE
		// NOTE(aalhendi): Retail hardware interrupts keep XA/audio moving while
		// this loop spins. Native owns VBlank in VSync(), so pump it here.
		VSync(0);
#endif
		CDSYS_XAPauseAtEnd();
	}

	DecalGlobal_Clear(GAME_TRACKER);

	// This loads UI textures (shared.vrm)
	// This includes traffic lights, font, and more
	LOAD_VramFile(ptrBigfile1, 0x102, NULL, &vramSize, -1);

	mainGameState = 3;

	// start loading
	g_loadingStage = LOAD_TEN_STAGES_0;
	GAME_TRACKER->gameMode1 |= LOADING;
	GAME_TRACKER->clockEffectEnabled &= 0xfffe;
}

#ifdef CTR_NATIVE
void StateZero(void)
{
	Main_StateZeroBody();
}
#endif

#ifdef CTR_NATIVE
u32 CTR_Main(void)
#else
int main(void)
#endif
{
	while (mainGameState != 5)
	{
		LOAD_NextQueuedFile();
		CDSYS_XAPauseAtEnd();

		switch (mainGameState)
		{
		// Initialize Game (happens once)
		case 0:
#ifdef CTR_NATIVE
			StateZero();
#else
			Main_StateZeroBody();
#endif
			break;

		// Reset stage, reset music
		case 2:
			Audio_SetState_Safe(1);
			MEMPACK_PopState();

			// ignore threads, because we PopState,
			// so the threadpool will reset anyway
			LevInstDef_RePack(GAME_TRACKER->level1->ptr_mesh_info, 0);

			mainGameState = 1;
			break;

		// Happens on first frame that loading ends
		case 1:
			ElimBG_Deactivate(GAME_TRACKER);
			MainStats_RestartRaceCountLoss();
			Voiceline_ClearTimeStamp();

			// Disable End-Of-Race menu
			GAME_TRACKER->gameMode1 &= ~END_OF_RACE;

			if ((GAME_TRACKER->levelID != MAIN_MENU_LEVEL) && (RaceFlag_IsFullyOnScreen() != 0))
			{
				RaceFlag_BeginTransition(2);
			}
			else if ((GAME_TRACKER->levelID == MAIN_MENU_LEVEL) && (RaceFlag_IsFullyOffScreen() != 0))
			{
				RaceFlag_SetFullyOnScreen();
			}

			DropRain_Reset(GAME_TRACKER);
			GAMEPROG_GetPtrHighScoreTrack();
			MainInit_FinalizeInit(GAME_TRACKER);
			GAMEPAD_GetNumConnected(g_gamepadsPtr);

			boolSoundPaused = 0;
			VehBirth_EngineAudio_AllPlayers();

			// 9 = intro cutscene, 10 = traffic lights, 11 = racing
			if ((u32)GAME_TRACKER->levelID < NITRO_COURT)
			{
				Audio_SetState_Safe(9);
			}
			else if ((u32)(GAME_TRACKER->levelID - NITRO_COURT) < 7)
			{
				Audio_SetState_Safe(10);
			}

			mainGameState = 3;
			GAME_TRACKER->clockEffectEnabled &= 0xfffe;
			break;

		// Main Gameplay Update
		// Makes up all normal interaction with the game
		case 3:
			// if loading, or gameplay interrupted
			if (g_loadingStage != LOAD_IDLE)
			{
				struct GameTracker *gGT;
				int stage;

				if ((RaceFlag_IsFullyOnScreen() == 1) || (GAME_TRACKER->levelID == NAUGHTY_DOG_CRATE) || (pause_state != 0))
				{
					GAME_TRACKER->gameMode1 |= LOADING;
				}

				gGT = GAME_TRACKER;
				stage = g_loadingStage;

				// elapsed milliseconds per frame, locked 32 here
				// impacts speed of flag wave during "loading...", but does not impact speed of flying text
				gGT->elapsedTimeMS = 32;

				// if restarting race
				if (stage == LOAD_RESTART)
				{
					if (RaceFlag_IsFullyOnScreen() == 1)
					{
						// reinitialize world, does not reinitialize pools
						mainGameState = 2;
						g_loadingStage = LOAD_IDLE;
						GAME_TRACKER->gameMode1 &= ~LOADING;
						break;
					}
				}
				// if waiting for checkered flag to cover screen,
				// right before loading the next requested level
				else if (stage == -4)
				{
					if (RaceFlag_IsFullyOnScreen() == 1)
					{
						struct GameTracker *loadGT = GAME_TRACKER;
						u32 add0 = g_loadingAddBitsConfig0;
						u32 rem0 = g_loadingRemBitsConfig0;
						u32 add8 = g_loadingAddBitsConfig8;
						u32 rem8 = g_loadingRemBitsConfig8;

						g_loadingAddBitsConfig0 = 0;
						g_loadingRemBitsConfig0 = 0;
						g_loadingAddBitsConfig8 = 0;
						g_loadingRemBitsConfig8 = 0;

						loadGT->hudFlags &= HUD_FLAG_CLEAR_INTRO_RACE_TITLE_BARS_MASK;

						loadGT->gameMode1 |= add0;
						loadGT->gameMode2 |= add8;
						loadGT->gameMode1 &= ~rem0;
						loadGT->gameMode2 &= ~rem8;

						MainRaceTrack_StartLoad(g_loadingLevIdToLoad);
					}
					else if (RaceFlag_IsFullyOffScreen() == 1)
					{
						RaceFlag_BeginTransition(1);
					}
				}
				// if loading VLC
				else if (stage == LOAD_VLC)
				{
					if (bool_IsLoaded_VlcTable == 1)
					{
						g_loadingStage = LOAD_IDLE;
						mainGameState = 1;
						gGT->gameMode1 &= ~LOADING;
					}
					break;
				}
				// if something is being loaded
				else
				{
					g_loadingStage = LOAD_TenStages(gGT, stage, ptrBigfile1);

					// If just finished loading stage 9
					if (g_loadingStage == LOAD_FINISHED)
					{
						gGT = GAME_TRACKER;
						if ((gGT->levelID == MAIN_MENU_LEVEL) || (gGT->levelID == SCRAPBOOK))
						{
							MainLoadVLC();
							g_loadingStage = LOAD_VLC;
							break;
						}

						g_loadingStage = LOAD_IDLE;
						mainGameState = 1;
						gGT->gameMode1 &= ~LOADING;
						break;
					}
				}
			}

			// =========== Main Game Loop ======================

			if ((-960 < GAME_TRACKER->trafficLightsTimer) && ((GAME_TRACKER->gameMode1 & (START_OF_RACE | PAUSE_ALL)) == 0))
			{
				GAME_TRACKER->trafficLightsTimer -= GAME_TRACKER->elapsedTimeMS;
				if (GAME_TRACKER->trafficLightsTimer < -960)
				{
					GAME_TRACKER->trafficLightsTimer = 0xfffffc40;
				}
			}

			frameCounter++;

#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
			{
				struct NativeReplaySchedulerFrameInfo replayFrameInfo = MainReplayScheduler_FrameInfo(GAME_TRACKER);

				if (NativeReplayScheduler_BeginFrame(&replayFrameInfo) != 0)
				{
					return 0;
				}
				NativeSaveState_BeginFrame();
			}
			{
				struct NativePerfFrameInfo perfFrameInfo = MainPerf_FrameInfo(GAME_TRACKER);

				NativePerf_BeginFrame(&perfFrameInfo);
			}
#endif
			GAMEPAD_ProcessAnyoneVars(g_gamepadsPtr);

			// Start new frame (ClearOTagR)
			MainFrame_ResetDB(GAME_TRACKER, g_gamepadsPtr);

			if ((GAME_TRACKER->boolDemoMode != 0) && (GAME_TRACKER->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK, g_loadingStage == LOAD_IDLE))
			{
				// 30-second timer within Demo Mode
				GAME_TRACKER->demoCountdownTimer--;

				if (GAME_TRACKER->demoCountdownTimer < 1)
				{
					GAME_TRACKER->boolDemoMode = 0;
					GAME_TRACKER->numPlyrNextGame = 1;
					mainMenuState = MAIN_MENU_TITLE;
					MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
				}
				else if (g_gamepadsPtr->anyoneHeldCurr != 0)
				{
					GAME_TRACKER->boolDemoMode = 0;
					MainRaceTrack_RequestLoad(MAIN_MENU_LEVEL);
				}

				if (GAME_TRACKER->numPlyrCurrGame == 1)
				{
					DecalFont_DrawMultiLine(lngStrings[LNG_DEMO_MODE_PRESS_ANY_BUTTON_TO_EXIT], 0x100, 0x23, 0x200, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
				}
				else
				{
					DecalFont_DrawMultiLine(lngStrings[LNG_DEMO_MODE_PRESS_ANY_BUTTON_TO_EXIT], 0x100, 100, 0x200, FONT_SMALL, JUSTIFY_CENTER | ORANGE);
				}
			}

			if ((GAME_TRACKER->gameMode1 & LOADING) == 0)
			{
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
				NativePerf_BeginScope(NATIVE_PERF_BUCKET_GAME_LOGIC);
#endif
				MainFrame_GameLogic(GAME_TRACKER, g_gamepadsPtr);
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
				NativePerf_EndScope(NATIVE_PERF_BUCKET_GAME_LOGIC);
#endif
			}

			if (GAME_TRACKER->boolDemoMode != 0)
			{
				GAME_TRACKER->hudFlags &= HUD_FLAG_CLEAR_RACE_HUD_MASK;
			}

			// reset vsync calls between drawsync
			GAME_TRACKER->vSync_between_drawSync = 0;

#ifdef CTR_NATIVE
			Platform_BeginFrame();
#endif
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
			NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDER_FRAME);
#endif
			MainFrame_RenderFrame(GAME_TRACKER, g_gamepadsPtr);
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
			NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDER_FRAME);
#endif
#ifdef CTR_NATIVE
			Platform_EndFrame();
#endif

			// if mask is talking in Adventure Hub
			if (boolDraw3D_AdvMask != 0)
			{
				AH_MaskHint_Update();
			}
#if defined(CTR_NATIVE) && defined(CTR_INTERNAL)
			{
				struct NativeReplaySchedulerFrameInfo replayFrameInfo = MainReplayScheduler_FrameInfo(GAME_TRACKER);

				if (NativeReplayScheduler_EndFrame(&replayFrameInfo) != 0)
				{
					return 0;
				}
			}
			{
				struct NativePerfFrameInfo perfFrameInfo = MainPerf_FrameInfo(GAME_TRACKER);

				NativePerf_EndFrame(&perfFrameInfo);
			}
#endif
			break;

#ifndef CTR_NATIVE
		// Left over from demos that timed out and restarted after sitting idle
		case 4:
			MEMPACK_PopState();
			MEMPACK_PopState();
			MEMPACK_PopState();

			CTR_ErrorScreen(0, 0, 0);
			Music_Stop();

			howl_StopAudio(1, 1, 1);
			Bank_DestroyAll();
			howl_Disable();

			GAMEPAD_SetMainMode(g_gamepadsPtr);

			VSync(30);

			mainGameState = 0;
			break;
#endif
		}
	}

#ifndef CTR_NATIVE
	MainKillGame_StopCTR();
#endif
	return 0;
}
