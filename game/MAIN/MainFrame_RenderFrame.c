#include <common.h>
#include <platform/native_bench.h>
#include "../UI/UI_FinalLap.h"
#include "../UI/UI_CupStandings.h"
#include "../DotLights.h"
#include "../RenderWeather/WeatherFrame.h"
#include "../RenderWeather/RedBeakerRain.h"
#include "../WindowFade.h"
#include "../CameraView.h"
#include "../RaceFlagFrame.h"
#include <platform/native_pgxp.h>
#include <platform/native_gpu.h>

#if defined(CTR_INTERNAL)
#include <platform/native_perf.h>
#define MAINFRAME_PERF_BEGIN(bucket) NativePerf_BeginScope(bucket)
#define MAINFRAME_PERF_END(bucket)   NativePerf_EndScope(bucket)
#else
#define MAINFRAME_PERF_BEGIN(bucket) ((void)0)
#define MAINFRAME_PERF_END(bucket)   ((void)0)
#endif

#ifdef CTR_INTERNAL
volatile int gCtrDebugSkipLevelGeometry = 0;
#endif

static bool RenderLevel_StartSectors(struct GameTracker *game, struct Level *level, struct mesh_info *mesh);
static void RenderLevel_FinishSectors(void);

static void MainFrame_UpdateUIProjection(struct GameTracker *gGT)
{
	static int lastAspectRatio = -1;
	static int lastRenderer = -1;
	if (lastAspectRatio != g_config.aspectRatio || lastRenderer != g_config.renderer)
	{
		PushBuffer_SetUIProjection(&gGT->pushBuffer_UI);
		if (sdata->ptrPushBufferUI != 0)
		{
			struct PushBuffer *wumpa = (struct PushBuffer *)(u32)sdata->ptrPushBufferUI;
			wumpa->matrix_ViewProj = gGT->pushBuffer_UI.matrix_ViewProj;
		}
		lastAspectRatio = g_config.aspectRatio;
		lastRenderer = g_config.renderer;
	}
}

static bool MainFrame_GridBenchmark(const struct GameTracker *game)
{
	return NativeBench_Grid16() && game->boolDemoMode && game->levelID == NativeBench_LevelID() &&
	       (game->levelID == DINGO_CANYON || NativeBench_SunsetGrid()) && sdata->Loading.stage == LOAD_IDLE;
}

bool MainFrame_BuildScene(struct GameTracker *gGT, struct GamepadSystem *gGamepads, struct Level *lev)
{
	RenderCapture_Begin(gGT);
	struct mesh_info *ptr_mesh_info = 0;
	int decalEntries = 0;
	for (int i = 0; i < (int)len(gGT->drivers); i++)
	{
		if (gGT->drivers[i] != NULL)
		{
			decalEntries += gGT->numPlyrCurrGame - (i < gGT->numPlyrCurrGame);
		}
	}
	// Retail reserves only enough decal slots for its smaller multiplayer grids.
	// Larger fields render their kart models directly instead of overrunning them.
	b32 useMultiplayerDecals = ((gGT->renderFlags & RENDER_FLAG_MULTIPLAYER_DECALS) != 0) &&
	                           (gGT->numPlyrCurrGame > 1) && !sdata->fullDetailSplitScreenLevel &&
	                           (decalEntries <= (int)len(gGT->DecalMP));

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_SETUP);
	DrawUnpluggedMsg(gGT, gGamepads);

	if (ElimBG_Advance(gGT))
	{
		ElimBG_DrawScreenshot(&gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT);
	}

	if (lev != 0)
	{
		ptr_mesh_info = lev->ptr_mesh_info;
	}

	if ((gGT->renderFlags & RENDER_FLAG_VISMEM_REFRESH_MASK) != 0)
	{
		MainFrame_VisMemFullFrame(gGT, gGT->level1);
	}


	if ((gGT->renderFlags & RENDER_FLAG_DRAW_LEVEL) != 0)
	{
		if (gGT->visMem1 != 0)
		{
			if (lev != 0)
			{
				CTR_CycleTex_LEV(lev->ptr_anim_tex, gGT->timer);
			}
		}
	}

	screenElements.scope = (uintptr_t)sdata->ptrActiveMenu;
	RECTMENU_RunTick(gGT);
	screenElements.scope = 0;

	if ((gGT->gameMode1 & MAIN_MENU) != 0)
	{
		MM_Title_DrawBranding();
	}

	MainFrame_UpdateUIProjection(gGT);

	if (MainFrame_GridBenchmark(gGT))
	{
		// The opening straights face opposite directions along Z.
		enum {
			TRAILING_DISTANCE = 800, CAMERA_PITCH = 1740, HALF_TURN = 2048,
			DINGO_CENTER = 770, DINGO_HEIGHT = 3020, SUNSET_CENTER = -2140, SUNSET_HEIGHT = -300,
		};
		const bool sunset = NativeBench_SunsetGrid();
		const int direction = sunset ? -1 : 1;
		struct PushBuffer *view = &gGT->pushBuffer[0];
		int rear = INT16_MIN;
		for (size_t i = 0; i < len(gGT->drivers); i++)
		{
			const struct Driver *driver = gGT->drivers[i];
			if (driver)
			{
				int depth = direction * (driver->posCurr.z >> 8);
				if (depth > rear)
				{
					rear = depth;
				}
			}
		}
		if (rear != INT16_MIN)
		{
			view->pos = (SVec3){sunset ? SUNSET_CENTER : DINGO_CENTER,
			                    sunset ? SUNSET_HEIGHT : DINGO_HEIGHT,
			                    direction * (rear + TRAILING_DISTANCE)};
			view->rot = (SVec3){CAMERA_PITCH, sunset ? HALF_TURN : 0, 0};
			view->distanceToScreen_PREV = 256;
			NativePgxp_ClearPosition(&view->pos);
			NativePgxp_ClearPosition(&view->rot);
		}
	}
	CameraView_PrepareTick(gGT);
	WeatherFrame_UpdateIntensity(gGT);
	DropRain_MakeSound(gGT);
	MenuHighlight();
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_SETUP);

	// Everything from here to the HUD is world geometry and effects (see
	// native_pgxp.h).
	NativePgxp_SetWorldPhase(1);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	const struct WeatherFrame weather = WeatherFrame_Advance(gGT);
	WeatherFrame_Draw(gGT, &weather);
	if (((gGT->renderFlags & RENDER_FLAG_STARS) != 0) && (gGT->stars.numStars != 0))
	{
		RenderStars(&gGT->pushBuffer[0], &gGT->backBuffer->primMem, &gGT->stars, gGT->numPlyrCurrGame);
	}

	if (useMultiplayerDecals)
	{
		DecalMP_01(gGT);
	}
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	NativePgxp_SetWorldPhase(0);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_HUD);
	if ((gGT->gameMode1 & PAUSE_ALL) == 0 || !g_config.livePauseBackground)
	{
		RenderAllHUD(gGT);
		// HUD layout reserves the row before the timer advances.
		const struct FinalLapFrame finalLap = UI_FinalLap_Advance(gGT);
		renderCapture.screen.panelCount += UI_FinalLap_Draw(gGT, &finalLap, renderCapture.panels + renderCapture.screen.panelCount);
	}
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_HUD);

	NativePgxp_SetWorldPhase(1);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	struct BeakerRainFrame beakerRain;
	RedBeaker_AdvanceRain(gGT, &beakerRain);
	RedBeaker_DrawRain(gGT, &beakerRain);

	RenderAllBoxSceneSplitLines(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	bool sectorsStarted = RenderLevel_StartSectors(gGT, lev, ptr_mesh_info);
	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES);
	RenderBucket_QueueAllInstances(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_QUEUE_INSTANCES);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	uintptr_t particleStart = (uintptr_t)gGT->backBuffer->primMem.cursor;
	RenderAllNormalParticles(gGT);
	bool sampleParticles = !renderCapture.hudOnly && renderCapture.valid && (uintptr_t)gGT->backBuffer->primMem.cursor != particleStart;
	for (int i = 0; sampleParticles && i < gGT->numPlyrCurrGame; i++)
	{
		sampleParticles = gGT->pushBuffer[i].cameraID == i;
	}
	if (sampleParticles)
	{
		renderCapture.layers.particles = (struct RenderSpan){particleStart, (uintptr_t)gGT->backBuffer->primMem.cursor};
	}

	RenderDispEnv_World(gGT); // == RenderDispEnv_World ==

	if (useMultiplayerDecals)
	{
		DecalMP_02(gGT);
	}

	RenderAllFlag0x40(gGT); // I need a better name
	RenderAllTitleDPP(gGT, NULL);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES);
	RenderBucket_ExecuteAllInstances(gGT);
	renderCapture.recording = false;
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EXECUTE_INSTANCES);

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);
	RenderAllTires(gGT);

	RenderAllShadows(gGT);

	renderCapture.layers.heat.first = (uintptr_t)gGT->backBuffer->primMem.cursor;
	RenderAllHeatParticles(gGT);
	renderCapture.layers.heat.end = (uintptr_t)gGT->backBuffer->primMem.cursor;

	const struct WindowFadeFrame fades = PushBuffer_AdvanceFades(gGT);
	renderCapture.screen.fades.first = (uintptr_t)gGT->backBuffer->primMem.cursor;
	PushBuffer_DrawFades(gGT, &fades);
	renderCapture.screen.fades.end = (uintptr_t)gGT->backBuffer->primMem.cursor;
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_EFFECTS);

	if (sectorsStarted)
	{
		RenderLevel_FinishSectors();
	}

	if (((gGT->renderFlags & RENDER_FLAG_DRAW_LEVEL) != 0) && (ptr_mesh_info != 0))
	{
#ifdef CTR_INTERNAL
		if (gCtrDebugSkipLevelGeometry == 0)
#endif
		{
			MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY);
			renderCapture.layers.level.first = (uintptr_t)gGT->backBuffer->primMem.cursor;
			RenderAllLevelGeometry(gGT, lev, ptr_mesh_info);
			renderCapture.layers.level.end = (uintptr_t)gGT->backBuffer->primMem.cursor;
			MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_LEVEL_GEOMETRY);
		}

		MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
		RenderDispEnv_World(gGT); // == RenderDispEnv_World ==

		if (((gGT->hudFlags & HUD_FLAG_RACE_HUD) != 0) && (gGT->numPlyrCurrGame > 1) &&
		    ((gGT->gameMode1 & PAUSE_ALL) == 0 || !g_config.livePauseBackground))
		{
			// A HUD element, despite sitting between two world passes.
			NativePgxp_SetWorldPhase(0);
			UI_RenderFrame_Wumpa3D_2P3P4P(gGT);
			NativePgxp_SetWorldPhase(1);
		}

		if (useMultiplayerDecals)
		{
			DecalMP_03(gGT);
		}

		int dotLightsLoadReady = sdata->Loading.stage != LOAD_REQUESTED;

		if (
		    // if not cutscene
		    // if not in adventure arena
		    // if not in main menu
		    ((gGT->gameMode1 & (GAME_CUTSCENE | ADVENTURE_ARENA | MAIN_MENU)) == 0) && dotLightsLoadReady)
		{
			const struct DotLightSequence race = DotLights_AdvanceRace(gGT);
			renderCapture.screen.panelCount += DotLights_Draw(gGT, &race, renderCapture.panels + renderCapture.screen.panelCount);
			struct DotLightSequence restarts[CHAOS_MAX_HUMAN_PLAYERS];
			const int count = Chaos_AdvanceStartLights(gGT, restarts);
			for (int i = 0; i < count; i++)
			{
				renderCapture.screen.panelCount += DotLights_Draw(gGT, &restarts[i], renderCapture.panels + renderCapture.screen.panelCount);
			}
		}

		if ((gGT->renderFlags & RENDER_FLAG_SPLIT_SCREEN_LINES) != 0)
		{
			WindowBoxLines(gGT);

			WindowDivsionLines(gGT);
		}

		MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_POST_LEVEL);
		return true;
	}
	return false;
}

void MainFrame_FinishScene(struct GameTracker *gGT, struct Level *lev)
{
	// clear swapchain
	if (((gGT->renderFlags & RENDER_FLAG_CLEAR_BACK_BUFFER) != 0) && ((lev->clearColor[0].enable != 0) || (lev->clearColor[1].enable != 0)))
	{
		MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_CLEAR_SCREEN);
		CAM_ClearScreen(gGT);
		MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_CLEAR_SCREEN);
	}

	MAINFRAME_PERF_BEGIN(NATIVE_PERF_BUCKET_MAINFRAME_UI);
	if ((gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) != 0)
	{
		const struct RaceFlagFrame flag = RaceFlag_PrepareFrame();
		const bool complete = RaceFlag_DrawFrame(&flag);
		RaceFlag_FinishFrame(&flag, complete);
	}

	RenderDispEnv_UI(gGT);
	MAINFRAME_PERF_END(NATIVE_PERF_BUCKET_MAINFRAME_UI);
}

void DrawUnpluggedMsg(struct GameTracker *gGT, struct GamepadSystem *gGamepads)
{
	int posY;
	int lngArrStart;
	int skipMainMenuTopLevel;
	RECT window;
	int i;

	skipMainMenuTopLevel = 0;

	if (LOAD_IsOpen_MainMenu())
	{
		// if main menu is open, assume 230 loaded,
		// quit if menu is at highest level (no ptrNext to draw)
		// maybe a member of D230.c?
		if (sdata->ptrActiveMenu == (struct RectMenu *)0x800B4540)
		{
			skipMainMenuTopLevel = ((*(int *)0x800b4548 & 0x10) == 0);
		}
	}

	// dont draw error in cutscene, if no controllers are missing currently,
	// in demo mode, or at the highest main-menu level.
	if ((gGT->gameMode1 & GAME_CUTSCENE) != 0)
	{
		return;
	}

	if (MainFrame_HaveAllPads(gGT->numPlyrNextGame))
	{
		return;
	}

	if (gGT->boolDemoMode != 0)
	{
		return;
	}

	if (skipMainMenuTopLevel != 0)
	{
		return;
	}

	// position of error
	posY = data.errorPosY[sdata->errorMessagePosIndex];

	// "Controller 1" or "Controller 2"
	lngArrStart = 0;

	window.x = 0xffec;
	window.y = posY - 3;
	window.w = 0x228;
	window.h = 0;

	// if more than 2 players, or if multitap used
	if ((gGT->numPlyrNextGame > 2) || (gGamepads->slotBuffer[0].controller.controllerData == (PAD_ID_MULTITAP << 4)))
	{
		// change to "1A", "1B", "1C", "1D",
		lngArrStart = 2;
	}

	for (i = 0; i < gGT->numPlyrNextGame; i++)
	{
		struct ControllerPacket *ptrControllerPacket = gGamepads->gamepad[i].ptrControllerPacket;

		if (ptrControllerPacket != 0)
		{
			if (ptrControllerPacket->plugged == PLUGGED)
			{
				continue;
			}
		}

		// if controller is unplugged

		DecalFont_DrawLine(sdata->lngStrings[data.lngIndex_gamepadUnplugged[lngArrStart + i]], 0x100, posY + window.h, FONT_SMALL, (JUSTIFY_CENTER | ORANGE));

		// add for each line
		window.h += 8;
	}

	DecalFont_DrawLine(sdata->lngStrings[LNG_PLEASE_INSERT_A_CONTROLLER], 0x100, posY + window.h, FONT_SMALL, (JUSTIFY_CENTER | ORANGE));

	// add for each line
	window.h += 8;

	// add 3 pixels above, 3 pixels bellow
	window.h += 6;

	RECTMENU_DrawInnerRect(&window, 1, gGT->backBuffer->otMem.uiOT);
}

void MenuHighlight()
{
	int fc;
	int trig;

	fc = sdata->frameCounter << 7;
	trig = MATH_Sin(fc);

	trig = (trig << 6) >> 0xc;

	// sine curve of green, plus base color
	ColorCode_SetPacked(&sdata->menuRowHighlight_Normal, ((trig + 0x40) * 0x100) | 0x80);
	ColorCode_SetPacked(&sdata->menuRowHighlight_Green, ((trig + 0xA0) * 0x100) | 0x400040);
}

void RenderAllHUD(struct GameTracker *gGT)
{
	int hudFlags;
	int gameMode1;

	hudFlags = gGT->hudFlags;
	gameMode1 = gGT->gameMode1;

	// if drawing intro-race title bars
	if ((gGT->numPlyrCurrGame == 1) && ((hudFlags & HUD_FLAG_INTRO_RACE_TITLE_BARS) != 0) && ((gameMode1 & START_OF_RACE) != 0))
	{
		UI_RaceStart_IntroText1P();
	}

	// if not drawing intro-race title bars
	else
	{
		// if no hud
		if ((hudFlags & HUD_FLAG_RACE_HUD) == 0)
		{
			// if standings
			if ((hudFlags & HUD_FLAG_CUP_STANDINGS) != 0)
			{
				struct CupStandingsFrame standings;
				if (UI_CupStandings_Prepare(&standings))
				{
					UI_CupStandings_Draw(&standings);
					UI_CupStandings_Finish(&standings);
				}
			}
		}

		// if hud
		else
		{
			UI_Chaos_DrawActivation(gGT);
			// if not adv hub
			if ((gameMode1 & ADVENTURE_ARENA) == 0)
			{
				// if not drawing end of race
				if (
				    // end of race is not reached
				    ((gameMode1 & END_OF_RACE) == 0) ||

				    // cooldown after end of race not expired
				    (gGT->timerEndOfRaceVS != 0))
				{
					// not crystal challenge
					if ((gameMode1 & CRYSTAL_CHALLENGE) == 0)
					{
						UI_RenderFrame_Racing();
					}

					// if crystal challenge
					else
					{
						UI_RenderFrame_CrystChall();
					}
				}

				// drawing end of race
				else
				{
					if ((u32)(sdata->Loading.stage + 5) > 1)
					{
						if ((gameMode1 & CRYSTAL_CHALLENGE) == 0)
						{
							if ((gameMode1 & RELIC_RACE) != 0)
							{
								RR_EndEvent_DrawMenu();
							}
							else if ((gameMode1 & TIME_TRIAL) == 0)
							{
								if ((gameMode1 & ARCADE_MODE) == 0)
								{
									if ((gameMode1 & ADVENTURE_MODE) != 0)
									{
										AA_EndEvent_DrawMenu();
									}
									else if ((gGT->gameMode2 & CUP_ANY_KIND) == 0)
									{
										VB_EndEvent_DrawMenu();
									}
									else
									{
										gGT->hudFlags = (hudFlags & HUD_FLAG_CLEAR_RACE_HUD_MASK) | HUD_FLAG_CUP_STANDINGS;
									}
								}
								else
								{
									AA_EndEvent_DrawMenu();
								}
							}
							else
							{
								TT_EndEvent_DrawMenu();
							}
						}
						else
						{
							CC_EndEvent_DrawMenu();
						}
					}

					return;
				}
			}

			// if adv hub
			else
			{
				// load on last frame of waiting to load 232,
				// leave transition at 1 (see later in func),
				// and load the 232 overlay
				if (gGT->overlayTransition > 1)
				{
					gGT->overlayTransition--;
					if (gGT->overlayTransition == 1)
					{
						LOAD_OvrThreads(2);
					}
				}

				// if 233 is still loaded
				if (!LOAD_IsOpen_AdvHub())
				{
					// if any transition is over
					if (gGT->pushBuffer_UI.fadeFromBlack_currentValue > 0xfff)
					{
						UI_RenderFrame_AdvHub();
					}
				}

				// if 232 overlay is loaded
				else
				{
					// if any transition is over
					if (gGT->pushBuffer_UI.fadeFromBlack_currentValue > 0xfff)
					{
						AH_Map_Main();

						if (sdata->AkuHint_RequestedHint != -1)
						{
							AH_MaskHint_Start(sdata->AkuHint_RequestedHint, sdata->AkuHint_boolInterruptWarppad);

							// erase submitted request
							sdata->AkuHint_RequestedHint = -1;
							sdata->AkuHint_boolInterruptWarppad = 0;
						}
					}

					// if first frame of transition to 232
					if (gGT->overlayTransition != 0)
					{
						gGT->overlayTransition = 0;

						INSTANCE_LevDelayedLInBs(gGT->level1->ptrInstDefs, gGT->level1->numInstances);

						// allow instances again
						gGT->gameMode2 &= ~(NO_LEV_INSTANCE);

						// fade transition
						gGT->pushBuffer_UI.fadeFromBlack_desiredResult = 0x1000;
						gGT->pushBuffer_UI.fade_step = 0x2aa;
					}
				}
			}
		}
	}
}

void RenderAllBoxSceneSplitLines(struct GameTracker *gGT)
{
	// Check 233 overlay, cause levelID is set and MainFrame_BuildScene runs before 233 loads.
	if (LOAD_IsOpen_Podiums())
	{
		if (gGT->levelID == NAUGHTY_DOG_CRATE)
		{
			CS_BoxScene_InstanceSplitLines();
		}
	}
}

void RenderBucket_QueueAllInstances(struct GameTracker *gGT)
{
	int lod;
	int *RBI;
	int numPlyrCurrGame = gGT->numPlyrCurrGame;

	if ((gGT->renderFlags & RENDER_FLAG_RENDER_BUCKET) == 0)
	{
		return;
	}

	if (NativeBench_Redraws() || NativePresentation_Enabled())
	{
		RenderHistory_Begin(gGT);
		RenderCapture_Queue();
	}
	lod = numPlyrCurrGame - 1;
	if (sdata->fullDetailSplitScreenLevel)
	{
		lod = 0;
	}
	if ((gGT->gameMode1 & RELIC_RACE) != 0)
	{
		lod |= 4;
	}

	if (renderCapture.renderer.nativeModels)
	{
		NativeModels_Begin(false);
	}
	RBI = RenderBucket_QueueLevInstances(&gGT->cameraDC[0], &gGT->backBuffer->otMem, gGT->ptrRenderBucketInstance, (u8)sdata->LOD[lod], numPlyrCurrGame,
	                                     gGT->gameMode1 & PAUSE_ALL);

	RBI = RenderBucket_QueueNonLevInstances(gGT->JitPools.instance.taken.first, &gGT->backBuffer->otMem, (void *)RBI, (u8)sdata->LOD[lod], numPlyrCurrGame,
	                                        gGT->gameMode1 & PAUSE_ALL);

	// null terminator at end of list
	*RBI = 0;
}

void RenderAllNormalParticles(struct GameTracker *gGT)
{
	int i;

	if ((gGT->renderFlags & RENDER_FLAG_PARTICLES) == 0)
	{
		return;
	}

	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		Particle_RenderList(&gGT->pushBuffer[i], gGT->particleList_ordinary);
	}
}

void RenderDispEnv_World(struct GameTracker *gGT)
{
	int i;
	struct PushBuffer *pb;
	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		pb = &gGT->pushBuffer[i];
		PushBuffer_SetDrawEnv_Normal(&pb->ptrOT[0x3ff], pb, gGT->backBuffer, 0, 0);
	}
}

// I need a better name
static void RenderGroundSkids(struct GameTracker *game)
{
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		struct PushBuffer *view = &game->pushBuffer[i];
		VehGroundSkids_Main(game, game->threadBuckets[PLAYER].thread, view);
		VehGroundSkids_Main(game, game->threadBuckets[ROBOT].thread, view);
	}
}

void RenderAllFlag0x40(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_EFFECT_BUCKETS) == 0)
	{
		return;
	}

	if (LOAD_IsOpen_RacingOrBattle())
	{
		RB_Player_ToggleInvisible();
		RB_Player_ToggleFlicker();
		RB_Burst_ProcessBucket(gGT->threadBuckets[BURST].thread);
		RB_Blowup_ProcessBucket(gGT->threadBuckets[BLOWUP].thread);

		RB_Spider_DrawWebs(gGT->threadBuckets[SPIDER].thread, &gGT->pushBuffer[0]);
		RB_Follower_ProcessBucket(gGT->threadBuckets[FOLLOWER].thread);
		RB_StartText_ProcessBucket(gGT->threadBuckets[STARTTEXT].thread);
	}

	if (LOAD_IsOpen_AdvHub())
	{
		if ((gGT->gameMode1 & ADVENTURE_ARENA) != 0)
		{
			renderCapture.adventureDigits = renderCapture.recording;
			AH_WarpPad_AllWarppadNum(NULL);
		}
	}

	VehTurbo_ProcessBucket(gGT->threadBuckets[TURBO].thread);

	struct PrimMem *memory = &gGT->backBuffer->primMem;
	uintptr_t first = (uintptr_t)memory->cursor;
	RenderGroundSkids(gGT);
	if (renderCapture.valid && first != (uintptr_t)memory->cursor)
	{
		renderCapture.layers.skids = (struct RenderSpan){first, (uintptr_t)memory->cursor};
	}
}

bool RenderAllTitleDPP(struct GameTracker *gGT, struct Instance *(*sample)(struct Instance *))
{
	if (!(gGT->gameMode1 & MAIN_MENU) || !LOAD_IsOpen_MainMenu())
	{
		return true;
	}
	return MM_Title_SetTrophyDPP(sample);
}

void RenderBucket_ExecuteAllInstances(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_RENDER_BUCKET) == 0)
	{
		return;
	}

	RenderBucket_Execute(gGT, gGT->ptrRenderBucketInstance, false, MainFrame_GridBenchmark(gGT));
}

void RenderAllTires(struct GameTracker *gGT)
{
	if (!(gGT->renderFlags & RENDER_FLAG_TIRES))
	{
		return;
	}
	struct PrimMem *prim = &gGT->backBuffer->primMem;
	struct Thread *groups[] = {
		gGT->threadBuckets[PLAYER].thread,
		gGT->numBotsNextGame ? gGT->threadBuckets[ROBOT].thread : NULL,
		gGT->threadBuckets[GHOST].thread,
		DrawTires_GetStandIns(),
	};
	bool sample = !renderCapture.hudOnly && renderCapture.valid && renderCapture.epoch == renderHistoryEpoch;
	uintptr_t first = (uintptr_t)prim->cursor;
	for (size_t i = 0; i < len(groups); i++)
	{
		if (groups[i])
		{
			sample = sample && RenderCapture_BindTires(groups[i]);
			DrawTires_Solid(groups[i], prim, gGT->numPlyrCurrGame);
			DrawTires_Reflection(groups[i], prim, gGT->numPlyrCurrGame);
		}
	}
	if (sample)
	{
		renderCapture.layers.tires = (struct RenderSpan){first, (uintptr_t)prim->cursor};
	}
}

void RenderAllShadows(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_SHADOWS) == 0)
	{
		return;
	}
	struct PrimMem *memory = &gGT->backBuffer->primMem;
	uintptr_t first = (uintptr_t)memory->cursor;
	VehGroundShadow_Main(gGT);
	if (renderCapture.valid && first != (uintptr_t)memory->cursor)
	{
		renderCapture.layers.shadows = (struct RenderSpan){first, (uintptr_t)memory->cursor};
	}
}

void RenderAllHeatParticles(struct GameTracker *gGT)
{
	if ((gGT->renderFlags & RENDER_FLAG_HEAT_EFFECT) == 0)
	{
		return;
	}

	Torch_Main(gGT->particleList_heatWarp, &gGT->pushBuffer[0], &gGT->backBuffer->primMem, gGT->numPlyrCurrGame, gGT->swapchainIndex * 0x128);
}

void WindowBoxLines(struct GameTracker *gGT)
{
	int i;

	// only battle and 3P4P mode allowed
	if ((gGT->gameMode1 & BATTLE_MODE) == 0)
	{
		return;
	}
	if (gGT->numPlyrCurrGame < 3)
	{
		return;
	}

	for (i = 0; i < gGT->numPlyrCurrGame; i++)
	{
		Color color;
		ColorCode_SetPacked(&color, *data.ptrColor[gGT->drivers[i]->BattleHUD.teamID + PLAYER_BLUE]);
		RECTMENU_DrawOuterRect_LowLevel(

		    // dimensions, thickness
		    &gGT->pushBuffer[i].rect, 4, 2,

		    // color data
		    &color,

		    0,

		    // pushBuffer_UI = 0x1388
		    &gGT->pushBuffer_UI.ptrOT[3]);
	}
}

void WindowDivsionLines(struct GameTracker *gGT)
{
	POLY_F4 *p;
	int numPlyrCurrGame;

	numPlyrCurrGame = gGT->numPlyrCurrGame;

	// horizontal bar
	if (numPlyrCurrGame > 1)
	{
		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// Make four (x,y) coordinates
		p->y0 = 0x6a;
		p->y1 = 0x6a;
		p->x0 = 0;
		p->x1 = 0x200;

		p->x2 = 0;
		p->y2 = 0x6e;
		p->x3 = 0x200;
		p->y3 = 0x6e;

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}

	// vertical bar
	if (numPlyrCurrGame > 2)
	{

		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// Make four (x,y) coordinates
		p->x0 = 0xfd;
		p->x2 = 0xfd;
		p->y0 = 0;
		p->x1 = 0x103;

		p->y1 = 0;
		p->y2 = 0xd8;
		p->x3 = 0x103;
		p->y3 = 0xd8;

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		// backBuffer->primMem.cursor
		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}

	// if numPlyrCurrGame is 3
	if (numPlyrCurrGame == '\x03')
	{
		// This is useless, cause it gets cleared
		// to black anyway, even without this block,
		// at least it does it Crash Cove, does it always?

		p = gGT->backBuffer->primMem.cursor;

		// set R, G, B, CODE, all to zero,
		// this makes black color, and invalid CODE
		CtrGpu_WriteColorCode(&p->r0, 0);

		// this sets CODE to the proper value
		setPolyF4(p);

		// xy0
		p->x0 = 0x100;
		p->x2 = 0x100;
		p->y0 = 0x6c;
		p->y1 = 0x6c;
		p->x1 = 0x200;
		p->y2 = 0xd8;
		p->x3 = 0x200;
		p->y3 = 0xd8;

		// Draw a bar from left to right,
		// dividing the screen in half on top and bottom
		AddPrim(&gGT->pushBuffer_UI.ptrOT[3], p);

		// backBuffer->primMem.cursor
		gGT->backBuffer->primMem.cursor = (void *)(p + 1);
	}
}

void RenderDispEnv_UI(struct GameTracker *gGT)
{
	struct PushBuffer *pb = &gGT->pushBuffer_UI;

	PushBuffer_SetDrawEnv_Normal(&pb->ptrOT[4], pb, gGT->backBuffer, 0, 0);
}

int ReadyToFlip(struct GameTracker *gGT)
{
	return
	    // two VSYNCs passed, 30fps lock
	    (sdata->vsyncTillFlip < 1) &&

	    // if DrawOTag finished
	    (gGT->bool_DrawOTag_InProgress == 0);
}

static void RenderVSYNC_Wait(struct GameTracker *gGT)
{
	if (NativePresentation_Enabled() && !(gGT->gameMode1 & LOADING))
	{
		const bool canSample = (renderCapture.valid && renderHistory.consecutive) || renderCapture.screen.elementCount;
		Platform_WaitForFlip(gGT, sdata->vsyncTillFlip, canSample ? SceneRedraw_Present : NULL);
	}
	else
	{
		VSync(0);
	}
}

void RenderVSYNC(struct GameTracker *gGT)
{
	if (renderCapture.hudOnly)
	{
		// During pause the confirmed world, particles and shadows are replayed
		// verbatim. Only UI instances were admitted to the private model list.
		renderCapture.layers = (struct SceneLayers){
			.models = renderCapture.layers.models, .spans = renderCapture.layers.spans,
		};
		renderCapture.adventureDigits = false;
	}
	struct NativeScreenLayers *screen = &renderCapture.screen;
	screen->elements = screenElements.items;
	screen->elementCount = (gGT->gameMode1 & LOADING) ? 0 : screenElements.count;
	screenElements.memory = NULL;
	uint64_t context = ScreenKey(gGT->levelID, gGT->numPlyrCurrGame);
	context = ScreenKey(context, gGT->gameMode1 & (PAUSE_ALL | MAIN_MENU | GAME_CUTSCENE | LOADING | END_OF_RACE));
	screen->context = ScreenKey(context, (uintptr_t)sdata->ptrActiveMenu);
	NativeGpu_PrepareScreenMotion(screen);
	gGT->clockDurationStall = Timer_GetTime_Total();

	// render checkered flag
	if ((gGT->renderFlags & RENDER_FLAG_CHECKERED_FLAG) != 0)
	{
		// Wait until "next" vsync,
		// Main Menu at 45fps will cap to 30fps
		// Levels+RaceFlag at 25fps will cap to 20fps
		RenderVSYNC_Wait(gGT);
	}


	while (1)
	{
		// Host sync needs DrawSync polling in the loop, or else it wont properly
		// sync. Retail instead fell through to a BreakDraw guard that gave up
		// once more than 6 VSYNCs passed without a flip.
		DrawSync(0);

		if (ReadyToFlip(gGT))
		{
			// quit, end of stall
			return;
		}

		// NOTE(aalhendi): Retail waits on GPU/vblank hardware here. Native
		// owns that wait in VSync(), which also emits the VBlank callback.
		RenderVSYNC_Wait(gGT);

	}
}

static void RenderSubmit_SetBoundaries(struct GameTracker *gGT)
{
	NativeGpu_SetUiBoundary(&gGT->pushBuffer_UI.ptrOT[UI_HUD_ORDERING_SLOT_LOWEST], Chaos_UsesTimePalette());
	Chaos_ApplyViewStyles(gGT);
}

void RenderSubmit(struct GameTracker *gGT)
{
	RenderSubmit_SetBoundaries(gGT);
	// 1 VSYNC = 60fps
	// 2 VSYNCs = 30fps

#if defined(CTR_INTERNAL)
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_RENDER_SUBMIT);
#endif

	gGT->clockDurationStall = Timer_GetTime_Elapsed(gGT->clockDurationStall, 0);

	sdata->vsyncTillFlip = 2;

	// Native still renders immediately through PsyCross, so keep the host GPU's
	// active draw/display envs in step with the retail DB selected this frame.
	PutDrawEnv(&gGT->backBuffer->drawEnv);
	gGT->frontBuffer = &gGT->db[1 - gGT->swapchainIndex];
	PutDispEnv(&gGT->frontBuffer->dispEnv);

	gGT->bool_DrawOTag_InProgress = 1;

	void *ot = &gGT->pushBuffer[0].ptrOT[0x3ff];

	bool captureScreen = !(gGT->gameMode1 & LOADING) &&
	                     (renderCapture.screen.elementCount || (renderCapture.valid && renderCapture.epoch == renderHistoryEpoch));
	SceneRedraw_Validate(gGT);
	NativeGpu_BeginScreenMotion(captureScreen ? &renderCapture.screen : NULL, FP_ONE);
	DrawOTag(ot);
	NativeGpu_EndScreenMotion();

	gGT->frameTimer_notPaused = gGT->frameTimer_VsyncCallback;

#if defined(CTR_INTERNAL)
	NativePerf_EndScope(NATIVE_PERF_BUCKET_RENDER_SUBMIT);
#endif
}
