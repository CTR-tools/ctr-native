#include <common.h>
#include "../ParticleRender.h"
#include <psx/gtereg.h>
#include <platform/native_gpu.h>
#include <platform/graphics/native_level_faces.h>
#include <platform/native_perf.h>
#include <platform/native_pgxp.h>

// Private arenas use the same capacities and alignment as the active DB.
struct SceneModel
{
	struct Instance instance;
	struct InstDrawPerPlayer views[len(((struct GameTracker *)0)->pushBuffer)];
	struct RenderPose pose;
};
CTR_STATIC_ASSERT(offsetof(struct SceneModel, views) == sizeof(struct Instance));

struct SceneBuffers
{
	struct GameTracker game;
	struct VisMem visibility;
	struct PushBuffer fruit;
	struct Driver shadowDrivers[len(((struct GameTracker *)0)->drivers)];
	u32 scratch[RENDER_BUCKET_SCRATCH_END / sizeof(u32)];
	struct QuadBlock *rendered[len(((struct GameTracker *)0)->pushBuffer)][NATIVE_HIGH_DETAIL_RENDERED_QUADBLOCK_CAPACITY];
	u8 *arena;
	size_t capacity;
	u32 *root;
	struct SceneModel *models;
	struct RenderBucketEntry *entries;
	struct VisMemBspListNode *nodes;
	u8 *clip;
	size_t clipBytes;
	struct ScenePacketList packets;
#if defined(CTR_DIAGNOSTICS)
	size_t draws, changed;
#endif
};

static struct SceneBuffers sceneBuffers;

static bool SceneRedraw_Reserve(const struct GameTracker *source, size_t nodes)
{
	struct SceneBuffers *buf = &sceneBuffers;
	const struct DB *db = source->backBuffer;
	size_t views = source->numPlyrCurrGame;
	size_t roots = views * SCENE_VIEW_WORDS + SCENE_UI_WORDS;
	size_t entries = renderCapture.capacity;
	size_t primBytes = db->primMem.capacityBytes;
	size_t otBytes = db->otMem.capacityBytes;
	buf->clipBytes = MainDB_GetClipSize(source->levelID, views) * sizeof(u32);
	buf->packets.capacity = roots + 2 * (primBytes / sizeof(u32));
	size_t fixed = primBytes + otBytes + roots * sizeof(u32) + renderHistory.count * sizeof(*buf->models) +
	               (entries + 1) * sizeof(*buf->entries) + views * buf->clipBytes + buf->packets.capacity * sizeof(*buf->packets.items);
	if (nodes > (SIZE_MAX - fixed) / views / sizeof(*buf->nodes))
	{
		return false;
	}
	size_t bytes = fixed + nodes * views * sizeof(*buf->nodes);
	if (bytes > buf->capacity)
	{
		if (NATIVE_PGXP_ACTIVE())
		{
			NativePgxp_ReleaseSample();
		}
		u8 *arena = realloc(buf->arena, bytes);
		if (!arena)
		{
			return false;
		}
		buf->arena = arena;
		buf->capacity = bytes;
	}
	struct GameTracker *game = &buf->game;
	*game = *source;
	game->backBuffer = &game->db[game->swapchainIndex];
	struct DB *draw = game->backBuffer;
	MainDB_PrimMemAt(&draw->primMem, buf->arena, primBytes);
	draw->primMem.primitiveCount = 0;
	draw->otMem.start = draw->otMem.cursor = (u32 *)(buf->arena + primBytes);
	draw->otMem.end = draw->otMem.start + otBytes / sizeof(u32);
	buf->root = draw->otMem.end;
	buf->models = (struct SceneModel *)(buf->root + roots);
	buf->entries = (struct RenderBucketEntry *)(buf->models + renderHistory.count);
	buf->clip = (u8 *)(buf->entries + entries + 1);
	buf->nodes = (struct VisMemBspListNode *)(buf->clip + views * buf->clipBytes);
	buf->packets.items = (u32 **)(buf->nodes + views * nodes);
	game->otSwapchainDB[game->swapchainIndex] = buf->root;
	game->pushBuffer_UI.ptrOT = draw->otMem.uiOT = buf->root + 1;
	game->ptrRenderBucketInstance = buf->entries;
	if (!sceneOrder.root && !NativeGpuLinks_RegisterRange(buf->arena, primBytes + otBytes + roots * sizeof(u32), NULL))
	{
		return false;
	}
	if (sceneOrder.root)
	{
		SceneOrder_Clear(buf->root, roots);
	}
	else
	{
		ClearOTagR(buf->root, roots);
	}
	for (size_t i = 0; i < views; i++)
	{
		game->pushBuffer[i].ptrOT = buf->root + SCENE_UI_WORDS + (views - 1 - i) * SCENE_VIEW_WORDS;
	}
	if (sceneOrder.root)
	{
		NativeProjection_SaveView();
		return true;
	}
	return NativePgxp_BeginSample(buf->arena, primBytes);
}

static struct Instance *SceneRedraw_ModelOwner(struct Instance *inst)
{
	struct RenderHistorySlot *slot = RenderCapture_FindOwner(inst);
	return slot && RenderCapture_HasRange(inst) ? &sceneBuffers.models[slot - renderHistory.slots].instance : NULL;
}

static bool SceneRedraw_Models(struct SceneBuffers *buf, int phase)
{
	struct GameTracker *game = &buf->game;
	struct DB *db = game->backBuffer;
	if (renderCapture.renderer.nativeModels)
	{
		NativeModels_Begin(true);
	}
	struct RenderBucketEntry *entry = buf->entries;
	struct RenderBucketQueueState queue = {.otCurr = db->otMem.start, .otEndMinusOne = db->otMem.end - 1};
	buf->packets.offscreen = (struct SceneOffscreen){0};
	buf->fruit = sdata->pushBuffer_DecalMP;
	buf->fruit.ptrOT = game->pushBuffer_UI.ptrOT;
	buf->fruit.renderBucketOTRangeEnd = NULL;
	RenderBucket_CopyDispatchTables();
	for (size_t i = 0; i < renderCapture.count; i++)
	{
		const struct RenderCandidate *candidate = &renderCapture.items[i];
		if (!RenderCapture_HasRange(candidate->source))
		{
			continue;
		}
		struct SceneModel *model = &buf->models[candidate->modelIndex];
		if (renderHistory.slots[candidate->modelIndex].candidate == i)
		{
			if (!RenderHistory_Sample(game, candidate->source, phase, &model->pose))
			{
				return false;
			}
			model->instance = *candidate->source;
			model->instance.matrix = model->pose.matrix;
			model->instance.scale = model->pose.scale;
			model->instance.flags = model->pose.flags;
			model->instance.animFrame = model->pose.animFrame;
			model->instance.animIndex = model->pose.animIndex;
			model->instance.vertSplit = model->pose.vertSplit;
			memset(model->views, 0, renderHistory.views * sizeof(*model->views));
		}
		struct InstDrawPerPlayer *view = &model->views[candidate->player];
		*view = candidate->view;
		const struct InstDrawPerPlayer *confirmed = &candidate->source->idpp[candidate->player];
		if (RenderHistory_Suppressed(candidate->queued, confirmed))
		{
			view->instFlags &= ~DRAW_SUCCESSFUL;
			continue;
		}
		if (view->pushBuffer == &sdata->pushBuffer_DecalMP)
		{
			// A detached range is only displayed if its draw environment was linked.
			const uintptr_t rangeStart = (uintptr_t)confirmed->otRangeNormal + confirmed->depthOffset[0] * sizeof(u32);
			if (!candidate->queued || !(confirmed->instFlags & PUSHBUFFER_EXISTS) ||
			    rangeStart != (uintptr_t)sdata->pushBuffer_DecalMP.ptrOT)
			{
				continue;
			}
			view->pushBuffer = &buf->fruit;
		}
		else if (view->pushBuffer == &renderCapture.game->pushBuffer_UI)
		{
			view->pushBuffer = &game->pushBuffer_UI;
		}
		else
		{
			view->pushBuffer = &game->pushBuffer[candidate->player];
		}
		queue.sample = &model->pose;
		queue.sampleUI = view->pushBuffer == &game->pushBuffer_UI || view->pushBuffer == &buf->fruit;
		struct RenderBucketEntry *next = RenderBucket_QueueDraw(&model->instance, entry, candidate->player, candidate->mask, 0, &queue);
		if (next == entry)
		{
			view->instFlags &= ~DRAW_SUCCESSFUL;
		}
		else if (view->pushBuffer == &buf->fruit)
		{
			const struct PushBuffer *live = &sdata->pushBuffer_DecalMP;
			if (!buf->fruit.renderBucketOTRangeEnd || !(view->instFlags & PUSHBUFFER_EXISTS))
			{
				return false;
			}
			if (CtrGpu_IsCurrentOTRange(renderCapture.game->backBuffer, live->ptrOT, live->renderBucketOTRangeEnd))
			{
				buf->packets.offscreen = (struct SceneOffscreen){
					.environment = sceneOrder.root ? SceneOrder_Command(live->renderBucketOTRangeEnd) : nextPrim(live->renderBucketOTRangeEnd),
					.liveStart = live->ptrOT,
					.sampleEnd = buf->fruit.renderBucketOTRangeEnd, .sampleStart = buf->fruit.ptrOT,
				};
			}
		}
		entry = next;
	}
	entry->inst = NULL;
	// Both sides must have completed culling and allocated their private ranges.
	for (const struct RenderCandidate *child = renderCapture.shared; child; child = child->nextShared)
	{
		RenderHistory_CopyRange(&buf->models[child->modelIndex].instance,
		                        &buf->models[child->rangeOwner->modelIndex].instance, renderHistory.views);
	}
	if (renderCapture.layers.particles.first)
	{
		if (!ParticleMotion_PrepareReplay(renderCapture.layers.particles.first, renderCapture.layers.particles.end))
		{
			return false;
		}
		renderCapture.layers.particleReplacements = particleMotion.words ? particleMotion.replacements : NULL;
		struct Particle *particles = ParticleMotion_Sample(game->particleList_ordinary, phase);
		for (int i = 0; i < renderHistory.views; i++)
		{
			Particle_RenderView(game, &game->pushBuffer[i], particles, SceneRedraw_ModelOwner);
		}
	}
	if (renderCapture.layers.skids.first)
	{
		RenderGroundSkids(game);
	}
	if (renderCapture.adventureDigits)
	{
		AH_WarpPad_AllWarppadNum(SceneRedraw_ModelOwner);
	}
	if (!renderCapture.hudOnly && !RenderAllTitleDPP(game, SceneRedraw_ModelOwner))
	{
		return false;
	}
	RenderBucket_Execute(game, buf->entries, true, false);
	if (renderCapture.layers.tires.first)
	{
		for (size_t i = 0; i < renderCapture.count; i++)
		{
			struct Driver *driver = renderCapture.items[i].driver;
			if (driver)
			{
				struct SceneModel *model = &buf->models[renderCapture.items[i].modelIndex];
				struct Thread tire = {.inst = &model->instance, .object = driver};
				DrawTires_Solid(&tire, &db->primMem, game->numPlyrCurrGame);
				DrawTires_Reflection(&tire, &db->primMem, game->numPlyrCurrGame);
			}
		}
	}
	return true;
}

static void SceneRedraw_Shadows(struct SceneBuffers *buf, int phase)
{
	struct GameTracker *game = &buf->game;
	unsigned current = renderHistory.tick & 1;
	for (size_t i = 0; i < len(game->drivers); i++)
	{
		struct Driver *source = game->drivers[i];
		if (!source)
		{
			continue;
		}
		struct Driver *driver = &buf->shadowDrivers[i];
		struct Instance *sample = SceneRedraw_ModelOwner(source->instSelf);
		driver->instSelf = sample ? sample : source->instSelf;
		driver->wheelSize = source->wheelSize;
		driver->AxisAngle3_normalVec = source->AxisAngle3_normalVec;
		const struct RenderHistorySlot *slot = RenderHistory_Find(source->instSelf);
		const struct RenderGroundPose *previous = slot && slot->consecutive && slot->tick == renderHistory.tick
		                                              ? &renderHistory.ground[current ^ 1][i] : NULL;
		RenderHistory_SampleGround(driver, previous, &renderHistory.ground[current][i], phase);
		game->drivers[i] = driver;
	}
	VehGroundShadow_Main(game);
	memcpy(game->drivers, renderCapture.game->drivers, sizeof(game->drivers));
}

static void SceneRedraw_Level(struct SceneBuffers *buf, struct mesh_info *mesh)
{
	struct GameTracker *game = &buf->game;
	buf->visibility = *game->visMem1;
	game->visMem1 = &buf->visibility;
	void *clips[len(data.PtrClipBuffer)], *blocks[len(data.PtrClipBuffer)], *again[len(data.PtrClipBuffer)];
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		struct VisMemBspListNode *list = buf->nodes + i * mesh->numBspNodes;
		memcpy(list, buf->visibility.bspList[i], mesh->numBspNodes * sizeof(*list));
		buf->visibility.bspList[i] = list;
		clips[i] = data.PtrClipBuffer[i];
		blocks[i] = data.ptrRenderedQuadblockDestination_forEachPlayer[i];
		again[i] = data.ptrRenderedQuadblockDestination_again[i];
		data.PtrClipBuffer[i] = buf->clip + i * buf->clipBytes;
		data.ptrRenderedQuadblockDestination_forEachPlayer[i] = buf->rendered[i];
		data.ptrRenderedQuadblockDestination_again[i] = buf->rendered[i];
	}
	u8 *clipStart = sDrawLevelOvr1P_ClipRecordStart;
	struct QuadBlock **overflow = sDrawLevelOvr1P_RenderedOverflowBase;
	int inherited = sDrawLevelOvr1P_FullDynamicInheritedOtIndex;
	NativePerf_BeginScope(NATIVE_PERF_BUCKET_SAMPLE_LEVEL_GEOMETRY);
	RenderLevel_DrawViews(game, game->level1, mesh, false);
	NativePerf_EndScope(NATIVE_PERF_BUCKET_SAMPLE_LEVEL_GEOMETRY);
	DrawLevelOvr1P_SetClipRecordStart(clipStart);
	DrawLevelOvr1P_SetRenderedOverflowBase(overflow);
	sDrawLevelOvr1P_FullDynamicInheritedOtIndex = inherited;
	for (int i = 0; i < game->numPlyrCurrGame; i++)
	{
		data.PtrClipBuffer[i] = clips[i];
		data.ptrRenderedQuadblockDestination_forEachPlayer[i] = blocks[i];
		data.ptrRenderedQuadblockDestination_again[i] = again[i];
	}
}

static bool SceneRedraw_Draw(struct GameTracker *source, int phase)
{
	struct SceneBuffers *buf = &sceneBuffers;
	// A pause or camera cut freezes world packets. The UI has independent
	// history and can still animate over the confirmed scene.
	u32 *root = sceneOrder.root ? NULL : source->pushBuffer[0].ptrOT + SCENE_VIEW_WORDS - 1;
	if (!renderCapture.valid || renderHistoryEpoch != renderCapture.epoch ||
	    renderHistory.views != source->numPlyrCurrGame || !renderHistory.consecutive ||
	    (source->gameMode1 & LOADING) || renderCapture.hudOnly != ((source->gameMode1 & PAUSE_ALL) != 0))
	{
		bool animateMenu = renderCapture.screen.elementCount && !(source->gameMode1 & LOADING);
		if (animateMenu)
		{
			NativeGpu_BeginScreenMotion(&renderCapture.screen, phase);
		}
		bool drawn = NativeGpu_DrawSample(root, NULL, 0);
		if (animateMenu)
		{
			NativeGpu_EndScreenMotion();
		}
#if defined(CTR_DIAGNOSTICS)
		buf->draws += drawn;
#endif
		return drawn;
	}
	struct mesh_info *mesh = renderCapture.layers.level.first && source->level1 ? source->level1->ptr_mesh_info : NULL;
	if (mesh && (!source->visMem1 || mesh->numBspNodes < 0 ||
	             !LevelRenderRoute_CanSample(&levelRenderRoute, source->level1, mesh, source->numPlyrCurrGame)))
	{
		return false;
	}
	if (!SceneRedraw_Reserve(source, mesh ? mesh->numBspNodes : 0))
	{
		MainFrame_RegisterGpuLinkRanges(source);
		return false;
	}
	size_t confirmedEntries = sceneOrder.count;
	GTERegisters saved = gteRegs;
	u8 *scratch = gCTRNativeScratchpadBase;
	memcpy(buf->scratch, scratch, sizeof(buf->scratch));
	gCTRNativeScratchpadBase = (u8 *)buf->scratch;
#if defined(CTR_DIAGNOSTICS)
	bool changed = false;
#endif
	for (int i = 0; !renderCapture.hudOnly && i < renderHistory.views; i++)
	{
		struct PushBuffer *pb = &buf->game.pushBuffer[i];
		CameraView_Rebuild(pb, i, &renderHistory.previous[i], &renderHistory.current[i], source, phase);
#if defined(CTR_DIAGNOSTICS)
		changed |= memcmp(&pb->matrix_ViewProj, &source->pushBuffer[i].matrix_ViewProj, sizeof(MATRIX)) != 0;
#endif
	}
	const bool sectorsStarted = mesh && RenderLevel_StartSectors(&buf->game, source->level1, mesh);
	bool ok = SceneRedraw_Models(buf, phase);
	if (ok && renderCapture.layers.shadows.first)
	{
		SceneRedraw_Shadows(buf, phase);
	}
	if (ok && renderCapture.layers.heat.first)
	{
		buf->game.particleList_heatWarp = ParticleMotion_Sample(buf->game.particleList_heatWarp, phase);
		RenderAllHeatParticles(&buf->game);
	}
	uintptr_t modelEnd = (uintptr_t)buf->game.backBuffer->primMem.cursor;
	const bool redrawLevel = ok && mesh;
	NativeLevelFaces_SwapSample(redrawLevel);
	if (sectorsStarted)
	{
		RenderLevel_FinishSectors();
	}
	if (redrawLevel)
	{
		struct mesh_info sampled = WaterMotion_Sample(&renderHistory.water, mesh, phase);
		SceneRedraw_Level(buf, &sampled);
	}
	gCTRNativeScratchpadBase = scratch;
	gteRegs = saved;
	if (ok)
	{
		size_t words = SCENE_UI_WORDS + SCENE_VIEW_WORDS * source->numPlyrCurrGame;
		size_t extra = source->backBuffer->otMem.capacityBytes / sizeof(u32);
		ok = ScenePackets_Collect(&buf->packets, &renderCapture.layers, source->otSwapchainDB[source->swapchainIndex],
		                          buf->root, words, extra, modelEnd);
	}
	if (ok)
	{
		NativeGpu_BeginScreenMotion(&renderCapture.screen, phase);
		ok = NativeGpu_DrawSample(root, buf->packets.items, buf->packets.count);
		NativeGpu_EndScreenMotion();
	}
	sceneOrder.count = confirmedEntries;
	NativeLevelFaces_SwapSample(redrawLevel);
	if (sceneOrder.root)
	{
		NativeProjection_RestoreView();
	}
	else
	{
		NativePgxp_EndSample();
	}
	MainFrame_RegisterGpuLinkRanges(source);
#if defined(CTR_DIAGNOSTICS)
	buf->draws += ok;
	buf->changed += ok && changed;
#endif
	return ok;
}

static bool SceneRedraw_Present(struct GameTracker *game, int phase)
{
	if (!Platform_CanDrawSample())
	{
		return false;
	}
	const DRAWENV draw = activeDrawEnv;
	const DISPENV display = activeDispEnv;
	RenderSubmit_SetBoundaries(game);
	NativeGpu_SetFrameEnvironments(&game->backBuffer->drawEnv, &game->db[1 - game->swapchainIndex].dispEnv);
	bool drawn = SceneRedraw_Draw(game, phase);
	NativeGpu_SetFrameEnvironments(&draw, &display);
	return drawn;
}

static void SceneRedraw_Validate(struct GameTracker *game)
{
	const int count = NativeBench_Redraws();
	if (count && !Platform_CanDrawSample())
	{
		renderCapture.valid = false;
		return;
	}
	for (int i = 1; i <= count; i++)
	{
		if (!SceneRedraw_Draw(game, i * FP_ONE / (count + 1)))
		{
			break;
		}
	}
	renderCapture.valid = false;
}

static void SceneRedraw_Shutdown(void)
{
	SceneOrder_Shutdown();
#if defined(CTR_DIAGNOSTICS)
	if (NativeBench_Redraws() || NativePresentation_Enabled())
	{
		printf("[Redraw] passes=%zu movedViews=%zu arenaBytes=%zu historyBytes=%zu\n", sceneBuffers.draws, sceneBuffers.changed,
		       sceneBuffers.capacity, renderHistory.count * sizeof(struct RenderHistorySlot));
	}
#endif
	free(screenElements.items);
	screenElements = (struct ScreenElementCapture){0};
	if (NativeBench_Active())
	{
		printf("[ModelPose] decoded=%zu reused=%zu\n", renderPoseCache.decoded, renderPoseCache.reused);
	}
	RenderPoseCache_Release(&renderPoseCache);
	RenderFaceOrder_Release(&renderFaceOrder);
	NativeModels_Release();
	NativeGpu_ReleaseScreenMotion();
	NativePgxp_Shutdown();
	free(sceneBuffers.arena);
	free(renderCapture.items);
	free(renderCapture.layers.models);
	RenderHistory_Reset();
}
