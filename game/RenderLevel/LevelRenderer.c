#include "LevelRenderer.h"
#include "LevelFaces.h"
#include "LevelOrder.h"
#include "RenderLevelLod.h"
#include <platform/native_bench.h>
#include <platform/native_perf.h>
#include <platform/native_pgxp.h>
#include <platform/native_renderer.h>
#include <platform/native_log.h>

static void RenderAllLevelGeometry_Init1PLodScratch(struct GameTracker *gGT)
{
	struct MainRenderLevelGeometryScratch *scratch = CTR_SCRATCHPAD_PTR(struct MainRenderLevelGeometryScratch, MAIN_RENDER_LEVEL_GEOMETRY_SCRATCH_OFFSET);
	struct PushBuffer *pushBuffer = &gGT->pushBuffer[0];
	RenderLevelLod_Init1P(scratch, gGT->levelID, gGT->gameMode1, pushBuffer->distanceToScreen_PREV, g_config.increaseDrawDistance);

	RenderLists_PreInit();
}

static void RenderLevel_Animate(const struct LevelView *view)
{
	struct GameTracker *game = view->game;
	struct Level *level = view->level;
	if (level->configFlags & 4)
	{
		if (view->players == 1)
		{
			AnimateQuad(game->timer << 7, level->numSCVert, level->ptrSCVert, game->visMem1->visSCVertList[0]);
		}
		return;
	}

	int **visible = game->visMem1->visOVertList;
	switch (view->players)
	{
	case 1:
		AnimateWater1P(game->timer, level->numWaterVertices, level->ptr_water, level->ptr_tex_waterEnvMap, visible[0]);
		break;
	case 2:
		AnimateWater2P(game->timer, level->numWaterVertices, level->ptr_water, level->ptr_tex_waterEnvMap, visible[0], visible[1]);
		break;
	case 3:
		AnimateWater3P(game->timer, level->numWaterVertices, level->ptr_water, level->ptr_tex_waterEnvMap, visible[0], visible[1], visible[2]);
		break;
	case 4:
		AnimateWater4P(game->timer, level->numWaterVertices, level->ptr_water, level->ptr_tex_waterEnvMap, visible[0], visible[1], visible[2], visible[3]);
		break;
	}
}

static void RenderLevel_PrepareViews(const struct LevelView *view, bool confirmed)
{
	struct GameTracker *game = view->game;
	const bool detailedLists = view->players <= 2 || view->highDetail;
	if (view->highDetail)
	{
		RenderAllLevelGeometry_Init1PLodScratch(game);
	}
	if (detailedLists)
	{
		CTR_ClearRenderLists_1P2P(game, view->players);
	}
	else
	{
		CTR_ClearRenderLists_3P4P(game, view->players);
	}
	if (confirmed)
	{
		RenderLevel_Animate(view);
	}
	if (view->players > 1)
	{
		RenderLists_PreInit();
	}

	game->bspLeafsDrawn = 0;
	if (view->players == 1)
	{
		NativePerf_BeginScope(NATIVE_PERF_BUCKET_LEVEL_VISIBILITY);
	}
	for (int i = 0; i < view->players; i++)
	{
		if (detailedLists)
		{
			game->bspLeafsDrawn += RenderLists_Init1P2P(view->mesh->bspRoot, view->extendedFaces ? NULL : game->visMem1->visLeafList[i], &game->pushBuffer[i],
			                                           (u32)&game->LevRenderLists[i], game->visMem1->bspList[i], view->highDetail ? 1 : view->players);
		}
		else
		{
			game->bspLeafsDrawn += RenderLists_Init3P4P(view->mesh->bspRoot, game->visMem1->visLeafList[i], &game->pushBuffer[i],
			                                           (u32)&game->LevRenderLists[i], game->visMem1->bspList[i]);
		}
	}
	if (view->players == 1)
	{
		NativePerf_EndScope(NATIVE_PERF_BUCKET_LEVEL_VISIBILITY);
	}
}

static void RenderLevel_DrawClassic(const struct LevelView *view)
{
	struct GameTracker *game = view->game;
	struct PrimMem *memory = &game->backBuffer->primMem;
	struct BSP *bsp = (struct BSP *)view->mesh;
	void *lists = &game->LevRenderLists[0];
	struct PushBuffer *camera = &game->pushBuffer[0];
	const struct TextureLayout *water = view->level->ptr_tex_waterEnvMap;
	const int *faces[len(game->visMem1->visFaceList)];
	for (int i = 0; i < view->players; i++)
	{
		faces[i] = view->extendedFaces ? view->extendedFaces : game->visMem1->visFaceList[i];
	}

	if (view->players == 1)
	{
		DrawLevelOvr1P(lists, camera, bsp, memory, faces[0], water);
	}
	else if (view->highDetail)
	{
		DrawLevelOvr1P_DrawMultiViewport(lists, camera, bsp, memory, faces, view->players, water);
	}
	else if (view->players == 2)
	{
		DrawLevelOvr2P(lists, camera, bsp, memory, faces[0], faces[1], water);
	}
	else if (view->players == 3)
	{
		DrawLevelOvr3P(lists, camera, bsp, memory, faces[0], faces[1], faces[2], water);
	}
	else
	{
		DrawLevelOvr4P(lists, camera, bsp, memory, faces[0], faces[1], faces[2], faces[3], water);
	}
}

static const struct LevelRenderer classicLevelRenderer = {.draw = RenderLevel_DrawClassic};

enum { LEVEL_SECTOR_MIN_BLOCKS = 3072 };
static struct NativeWorker *sectorWorker;
static struct LevelSectorJob sectorJob;
#if defined(CTR_DIAGNOSTICS)
static unsigned sectorBatches;
#endif
static bool sectorsReady;

// Keep collision-only faces hidden even when looking beyond the camera PVS.
// Build once per resident mesh without changing visibility for game objects.
static int *RenderLevel_ExtendedFaces(const struct mesh_info *source)
{
	const int bytes = ((source->numQuadBlock + 31) / 32) * sizeof(int);
	int *faces = calloc(1, bytes);
	if (!faces)
	{
		return NULL;
	}
	const int *previous = NULL;
	for (int i = 0; i < source->numQuadBlock; i++)
	{
		const struct PVS *pvs = source->ptrQuadBlockArray[i].pvs;
		if (pvs && pvs->visFaceSrc && pvs->visFaceSrc != previous)
		{
			CTR_OrPackedVisList(faces, pvs->visFaceSrc, bytes);
			previous = pvs->visFaceSrc;
		}
	}
	if (!previous)
	{
		free(faces);
		return NULL;
	}
	return faces;
}

static bool RenderLevel_PrepareMesh(const struct LevelView *view)
{
	struct LevelMesh mesh = {0};
	const struct mesh_info *source = view->mesh;
	if (!LevelMesh_Build(&mesh, view->level, source))
	{
		Platform_Log("[LevelMesh] Unsupported geometry, using Classic\n");
		return false;
	}
	int vertexBytes = source->numVertex * sizeof(*source->ptrVertexArray);
	int indexBytes = source->numQuadBlock * sizeof(*mesh.indices);
	CTR_STATIC_ASSERT(sizeof(struct LevVertex) == 16);
	CTR_STATIC_ASSERT(offsetof(struct LevVertex, color_hi) == 8);
	residentVertices = malloc(vertexBytes);
	bool ready = residentVertices && NativeRenderer_UploadLevelMesh(source->ptrVertexArray, vertexBytes, mesh.indices, indexBytes);
	if (ready)
	{
		memcpy(residentVertices, source->ptrVertexArray, vertexBytes);
#if defined(CTR_DIAGNOSTICS)
		int repeated = 0;
#endif
		for (int i = 0; i < source->numQuadBlock; i++)
		{
			const struct QuadBlock *block = &source->ptrQuadBlockArray[i];
			mesh.surfaces[i].directGrid = DrawLevelOvr1P_CanSubmitGrid(block, i, &mesh.surfaces[i]);
			if (!mesh.animated[i])
			{
				mesh.surfaces[i].repeat = DrawLevelOvr1P_SurfaceRepeat(block);
#if defined(CTR_DIAGNOSTICS)
				repeated += mesh.surfaces[i].repeat != LEVEL_REPEAT_NONE;
#endif
			}
		}
#if defined(CTR_DIAGNOSTICS)
		Platform_Log("[LevelMesh] uploaded vertices=%d blocks=%d animated=%d vertexBytes=%d indexBytes=%d\n",
		             source->numVertex, source->numQuadBlock, mesh.animatedBlocks, vertexBytes, indexBytes);
		Platform_Log("[LevelMesh] repeated layouts=%d\n", repeated);
#endif
		mesh.extendedFaces = RenderLevel_ExtendedFaces(source);
		residentMesh = mesh;
		if (view->players == 1 && NativeBench_ParallelSectors() && source->numQuadBlock > LEVEL_SECTOR_MIN_BLOCKS)
		{
			sectorJob.count = source->numQuadBlock;
			sectorJob.results = malloc(source->numQuadBlock * sizeof(*sectorJob.results));
			if (sectorJob.results)
			{
				sectorWorker = NativeWorker_Create();
			}
		}
	}
	else
	{
		Platform_Log("[LevelMesh] upload failed\n");
		free(residentVertices);
		residentVertices = NULL;
		LevelMesh_Free(&mesh);
	}
	return ready;
}

static void RenderLevel_Projection(const struct PushBuffer *camera, float rows[3][4], float lens[3])
{
	const struct CameraProjection *projection = CameraView_Projection(camera);
	if (projection)
	{
		CameraProjection_Rows(rows, projection->rotation, projection->translation);
	}
	else
	{
		// Use the view matrix when the camera has no registered projection.
		const MATRIX *matrix = &camera->matrix_ViewProj;
		for (int row = 0; row < 3; row++)
		{
			for (int col = 0; col < 3; col++)
			{
				rows[row][col] = (float)matrix->m[row][col] / FP_ONE;
			}
			rows[row][3] = (float)matrix->t[row];
		}
	}
	lens[0] = camera->rect.w * 0.5f;
	lens[1] = camera->rect.h * 0.5f;
	lens[2] = (u16)camera->distanceToScreen_PREV;
}

// Visibility lists and GTE state are not available during instance submission.
// Read only the resident mesh and a snapshot of the camera for this tick.
static bool RenderLevel_StartSectors(struct GameTracker *game, struct Level *level, struct mesh_info *mesh)
{
	sectorsReady = false;
	if (!sectorWorker || !(game->renderFlags & RENDER_FLAG_DRAW_LEVEL) || !renderCapture.renderer.nativeWorld ||
	    !LevelRenderRoute_CanSample(&levelRenderRoute, level, mesh, game->numPlyrCurrGame))
	{
		return false;
	}
	const struct PushBuffer *camera = &game->pushBuffer[0];
	float rows[3][4], lens[3];
	RenderLevel_Projection(camera, rows, lens);
	LevelSurface_Begin(&sectorJob.view, rows, lens);
	struct MainRenderLevelGeometryScratch lod;
	RenderLevelLod_Init1P(&lod, game->levelID, game->gameMode1, camera->distanceToScreen_PREV,
	                      g_config.increaseDrawDistance);
	sectorJob.threshold = lod.depthScale;
	sectorJob.matrix = camera->matrix_ViewProj;
	sectorJob.vertices = residentVertices;
	sectorJob.mesh = &residentMesh;
	NativeWorker_Start(sectorWorker, LevelSectors_Prepare, &sectorJob);
	return true;
}

static void RenderLevel_FinishSectors(void)
{
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_SECTOR_WAIT);
	NativeWorker_Finish(sectorWorker);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_SECTOR_WAIT);
	sectorsReady = true;
}

static void RenderLevel_DrawMesh(const struct LevelView *view)
{
	subdivision.grid = NULL;
	NativeLevelFaces_Begin(&nativeLevelFaces);
	const struct TextureLayout *water = view->level->ptr_tex_waterEnvMap;
	if (!(view->level->configFlags & 4) && view->level->numWaterVertices > 0 && water &&
	    water->u0 < water->u1 && water->v0 < water->v2 &&
	    water->u0 == water->u2 && water->u1 == water->u3 && water->v0 == water->v1 && water->v2 == water->v3)
	{
		const TexFormat format = GetTPageFormat(water->tpage);
		nativeLevelFaces.water = (struct NativeLevelTexture){
			GetTPageBase(water->tpage), format == TF_16_BIT ? 0 : water->clut, format,
			water->u0, water->v0, water->u3, water->v3,
		};
	}
	nativeLevelFaces.viewCount = view->players;
	for (int i = 0; i < view->players; i++)
	{
		RenderLevel_Projection(&view->game->pushBuffer[i], nativeLevelFaces.viewRows[i], nativeLevelFaces.lens[i]);
		LevelOrder_Begin(i, view->extendedFaces ? view->game->visMem1->visFaceList[i] : NULL, view->mesh->numQuadBlock);
	}
	if (view->players == 1)
	{
		LevelSurface_Begin(&residentMesh.surfaceView, nativeLevelFaces.viewRows[0], nativeLevelFaces.lens[0]);
		if (sectorsReady && LevelSectors_Matches(&sectorJob, &residentMesh.surfaceView, &view->game->pushBuffer[0].matrix_ViewProj,
		                                          DrawLevelOvr1P_RenderScratch()->depthScale))
		{
			preparedSurfaces = sectorJob.results;
#if defined(CTR_DIAGNOSTICS)
			sectorBatches++;
#endif
		}
	}
	drawingMesh = view->mesh;
	LevelPositions_Begin(MainDB_GetClipSize(view->game->levelID, view->players) * sizeof(u32), view->players);
	RenderLevel_DrawClassic(view);
	LevelPositions_End();
	for (int i = 0; i < view->players; i++)
	{
		LevelOrder_End(i, view->game->pushBuffer[i].ptrOT);
	}
	drawingMesh = NULL;
	preparedSurfaces = NULL;
	sectorsReady = false;
}

static void RenderLevel_ReleaseMesh(void)
{
#if defined(CTR_DIAGNOSTICS)
	Platform_Log("[LevelMesh] candidates=%u matched=%u indexed=%u sampleIndexed=%u replayIndexed=%u generated=%u\n",
	             nativeLevelFaces.candidates, nativeLevelFaces.matched, nativeLevelFaces.draws, nativeSampleFaces.draws,
	             nativeLevelFaces.replayDraws, nativeLevelFaces.generated);
	Platform_Log("[LevelMesh] static draws=%u culled=%u tileGrids=%u gridDraws=%u\n", residentMesh.surfaceDraws, residentMesh.surfaceCulls, residentMesh.tileGrids, residentMesh.gridDraws);
	Platform_Log("[LevelMesh] oriented=%u animated=%u animatedTextures=%u water=%u\n", residentMesh.orientedGrids,
	             residentMesh.animatedGrids, residentMesh.animatedTextures, residentMesh.waterGrids);
	Platform_Log("[LevelMesh] parallel batches=%u\n", sectorBatches);
	sectorBatches = 0;
#endif
	NativeWorker_Destroy(sectorWorker);
	sectorWorker = NULL;
	free(sectorJob.results);
	sectorJob = (struct LevelSectorJob){0};
	sectorsReady = false;
	LevelPositions_Release();
	NativeLevelFaces_Release(&nativeLevelFaces);
	NativeLevelFaces_Release(&nativeSampleFaces);
	free(residentVertices);
	residentVertices = NULL;
	LevelMesh_Free(&residentMesh);
	NativeRenderer_ReleaseLevelMesh();
}

static const struct LevelRenderer nativeLevelRenderer = {
	.prepare = RenderLevel_PrepareMesh,
	.draw = RenderLevel_DrawMesh,
	.release = RenderLevel_ReleaseMesh,
};

static void RenderLevel_DrawViews(struct GameTracker *game, struct Level *level, struct mesh_info *mesh, bool confirmed)
{
	const int players = game->numPlyrCurrGame;
	if (!level || !mesh || players < 1 || players > (int)len(game->LevRenderLists))
	{
		return;
	}

	struct LevelView view = {game, level, mesh, players, players == 1 || sdata->highDetailSplitScreenLevel, NULL};
	if (confirmed)
	{
		const struct LevelRenderer *requested = renderCapture.renderer.nativeWorld ? &nativeLevelRenderer : NULL;
		LevelRenderRoute_Begin(&levelRenderRoute, &view, requested, &classicLevelRenderer);
	}
	else
	{
		view.highDetail = levelRenderRoute.highDetail;
	}

	if (levelRenderRoute.active == &nativeLevelRenderer)
	{
		// Native packets use the multiview bucket handlers with either asset bundle.
		view.highDetail = true;
		if (g_config.increaseDrawDistance)
		{
			view.extendedFaces = residentMesh.extendedFaces;
		}
	}
	RenderLevel_PrepareViews(&view, confirmed);
	if (players == 1)
	{
		NativePerf_BeginScope(NATIVE_PERF_BUCKET_LEVEL_DRAW_1P);
	}
	levelRenderRoute.active->draw(&view);
	if (players == 1)
	{
		NativePerf_EndScope(NATIVE_PERF_BUCKET_LEVEL_DRAW_1P);
		DrawSky_Full(level->ptr_skybox, &game->pushBuffer[0], &game->backBuffer->primMem);
		if (!(level->configFlags & 1))
		{
			return;
		}
	}

	for (int i = 0; i < players; i++)
	{
		struct PushBuffer *camera = &game->pushBuffer[i];
		CAM_SkyboxGlow(level->glowGradient, camera, &game->backBuffer->primMem, &camera->ptrOT[0x3ff]);
	}
}

void RenderAllLevelGeometry(struct GameTracker *game, struct Level *level, struct mesh_info *mesh)
{
	int animated = 0;
	if (level && !renderCapture.hudOnly && renderCapture.valid && renderHistory.consecutive)
	{
		animated = (level->configFlags & 4) ? level->numSCVert : level->numWaterVertices;
	}
	WaterMotion_Begin(&renderHistory.water, mesh, animated);
	RenderLevel_DrawViews(game, level, mesh, true);
}
