#include "RenderPose.h"
#include "../CameraView.h"
#include "../RenderLevel/WaterMotion.h"
#include "../RenderLevel/LevelRenderer.h"
#include "../ParticleMotion.h"

// Owned by the resident rendering unity. Pool and model addresses are identity
// keys only. No borrowed model, instance or frame is dereferenced on playback.
struct RenderHistorySlot
{
	struct RenderPose previous, current;
	uintptr_t model;
	u32 tick;
	size_t candidate;
	bool consecutive;
	bool turboFrame;
};

struct RenderGroundPose
{
	uintptr_t instance;
	Vec3 position;
	int ground;
	s16 yaw;
};

static inline struct RenderGroundPose RenderHistory_GroundPose(const struct Driver *driver)
{
	if (!driver)
	{
		return (struct RenderGroundPose){0};
	}
	return (struct RenderGroundPose){(uintptr_t)driver->instSelf, driver->posCurr, driver->quadBlockHeight, driver->rotCurr.y};
}

static inline void RenderHistory_SampleGround(struct Driver *out, const struct RenderGroundPose *from,
                                              const struct RenderGroundPose *to, int phase)
{
	if (!from || from->instance != to->instance)
	{
		from = to;
	}
	out->posCurr.x = RenderPose_Lerp(from->position.x, to->position.x, phase);
	out->posCurr.y = RenderPose_Lerp(from->position.y, to->position.y, phase);
	out->posCurr.z = RenderPose_Lerp(from->position.z, to->position.z, phase);
	out->quadBlockHeight = RenderPose_Lerp(from->ground, to->ground, phase);
	int delta = ANG_MODULO_TWO_PI(to->yaw - from->yaw + ANG_PI) - ANG_PI;
	out->rotCurr.y = ANG_MODULO_TWO_PI(from->yaw + FP_Mult(delta, phase));
}

static u32 renderHistoryEpoch;

static struct
{
	struct RenderHistorySlot *slots;
	uintptr_t base;
	size_t stride, count;
	u32 tick, sceneMode;
	int level;
	struct CameraView previous[len(((struct GameTracker *)0)->pushBuffer)];
	struct CameraView current[len(((struct GameTracker *)0)->pushBuffer)];
	struct RenderGroundPose ground[2][len(((struct GameTracker *)0)->drivers)];
	struct WaterMotion water;
	bool cameraCut;
	int views;
	bool consecutive;
} renderHistory;

static struct LevelRenderRoute levelRenderRoute;

static void RenderHistory_Reset(void)
{
	LevelRenderRoute_Reset(&levelRenderRoute);
	renderHistoryEpoch++;
	WaterMotion_Reset(&renderHistory.water);
	ParticleMotion_Reset();
	free(renderHistory.slots);
	memset(&renderHistory, 0, sizeof(renderHistory));
}

static struct RenderHistorySlot *RenderHistory_Find(const struct Instance *inst)
{
	if (!renderHistory.slots)
	{
		return NULL;
	}
	uintptr_t offset = (uintptr_t)inst - renderHistory.base;
	size_t index = offset / renderHistory.stride;
	if (index >= renderHistory.count || offset % renderHistory.stride)
	{
		return NULL;
	}
	return &renderHistory.slots[index];
}

// Discard both samples at the generation boundary, even for same-model reuse.
static void RenderHistory_Forget(const struct Instance *inst)
{
	struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (slot)
	{
		renderHistoryEpoch++;
		slot->model = 0;
		slot->consecutive = false;
	}
}

void RenderHistory_CameraCut(void)
{
	renderHistory.cameraCut = true;
}

// The camera consumes its direction flag before the scene is queued.
// A cut in any view invalidates the shared intermediate image for one tick.
static void RenderHistory_ObserveCamera(const struct CameraDC *camera)
{
	if (camera->flags & CAMERA_FLAG_DIRECTION_CHANGED)
	{
		RenderHistory_CameraCut();
	}
}

static void RenderHistory_Begin(const struct GameTracker *game)
{
	const struct JitPool *pool = &game->JitPools.instance;
	int views = game->numPlyrCurrGame;
	if (!pool->ptrPoolData || pool->maxItems <= 0 || pool->itemSize < sizeof(struct Instance) ||
	    views <= 0 || views > (int)len(renderHistory.current) || (game->gameMode1 & LOADING))
	{
		RenderHistory_Reset();
		return;
	}
	const u32 sceneMode = game->gameMode1 & (MAIN_MENU | GAME_CUTSCENE | ADVENTURE_ARENA | BATTLE_MODE | PAUSE_ALL);
	if (sceneMode != renderHistory.sceneMode || game->levelID != renderHistory.level ||
	    (uintptr_t)pool->ptrPoolData != renderHistory.base || pool->itemSize != renderHistory.stride ||
	    (size_t)pool->maxItems != renderHistory.count || views != renderHistory.views)
	{
		RenderHistory_Reset();
		renderHistory.sceneMode = sceneMode;
		renderHistory.level = game->levelID;
		renderHistory.count = pool->maxItems;
		renderHistory.slots = calloc(renderHistory.count, sizeof(*renderHistory.slots));
		renderHistory.base = (uintptr_t)pool->ptrPoolData;
		renderHistory.stride = pool->itemSize;
	}
	u32 tick = game->frameTimer_MainFrame_ResetDB;
	renderHistory.consecutive = !renderHistory.cameraCut && renderHistory.views == views && tick == renderHistory.tick + 1;
	renderHistory.cameraCut = false;
	renderHistory.tick = tick;
	renderHistory.views = views;
	if (sceneMode & PAUSE_ALL)
	{
		return;
	}
	ParticleMotion_Begin(game);
	for (size_t i = 0; i < len(game->drivers); i++)
	{
		renderHistory.ground[tick & 1][i] = RenderHistory_GroundPose(game->drivers[i]);
	}
	for (int i = 0; i < views; i++)
	{
		renderHistory.previous[i] = renderHistory.current[i];
		renderHistory.current[i] = CameraView_Capture(&game->pushBuffer[i]);
	}
}

static bool RenderHistory_IsTurboFrame(const struct Instance *inst)
{
	return inst->model && inst->model->id >= STATIC_TURBO_EFFECT && inst->model->id <= STATIC_TURBO_EFFECT7;
}

static void RenderHistory_Record(const struct Instance *inst, const struct RenderPose *pose)
{
	struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot || (slot->model == (uintptr_t)inst->model && slot->tick == renderHistory.tick))
	{
		return;
	}
	// Each exhaust cycles through eight models while remaining the same attachment.
	const bool turboFrame = RenderHistory_IsTurboFrame(inst);
	slot->consecutive = renderHistory.consecutive && slot->model && slot->tick + 1 == renderHistory.tick &&
	                    (slot->model == (uintptr_t)inst->model || (slot->turboFrame && turboFrame));
	slot->turboFrame = turboFrame;
	if (slot->consecutive)
	{
		slot->previous = slot->current;
		if (slot->model != (uintptr_t)inst->model)
		{
			// Only the transform crosses a mesh change.
			slot->previous.animIndex = pose->animIndex;
			slot->previous.animFrame = pose->animFrame;
		}
	}
	slot->candidate = SIZE_MAX;
	slot->current = *pose;
	slot->model = (uintptr_t)inst->model;
	slot->tick = renderHistory.tick;
}

// Shared effects inherit depth and visibility from the same view. The
// owner's OT addresses must always come from the destination frame.
static inline void RenderHistory_CopyRange(struct Instance *child, const struct Instance *owner, int views)
{
	const bool turbo = RenderHistory_IsTurboFrame(child);
	for (int i = 0; i < views; i++)
	{
		struct InstDrawPerPlayer *dst = &child->idpp[i];
		const struct InstDrawPerPlayer *src = &owner->idpp[i];
		if (turbo && (src->instFlags & PUSHBUFFER_EXISTS))
		{
			continue;
		}
		dst->instFlags &= src->instFlags | ~DRAW_SUCCESSFUL;
		dst->otRangeNormal = src->otRangeNormal;
		if (turbo)
		{
			dst->otRangeSecondary = src->otRangeSecondary;
		}
		dst->depthOffset[0] = src->depthOffset[0];
		dst->depthOffset[1] = src->depthOffset[1];
	}
}

// Only a model admitted by the original queue can have been explicitly
// suppressed later (invisibility, flicker or a mine's per-player substitute).
static inline bool RenderHistory_Suppressed(bool queued, const struct InstDrawPerPlayer *confirmed)
{
	return queued && !(confirmed->instFlags & DRAW_SUCCESSFUL);
}

static inline bool RenderHistory_Sample(const struct GameTracker *game, const struct Instance *inst, int phase, struct RenderPose *pose)
{
	const struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot || !slot->model || slot->model != (uintptr_t)inst->model || slot->tick != renderHistory.tick)
	{
		return false;
	}
	const struct RenderPose *previous = slot->consecutive ? &slot->previous : NULL;
	*pose = RenderPose_Sample(game, previous, &slot->current, phase);
	if ((slot->current.flags & SCREENSPACE_INSTANCE) && inst->model->id == STATIC_BIG1)
	{
		// Rank depth selects a glyph. Never sweep through intervening digits.
		pose->matrix.t[2] = slot->current.matrix.t[2];
		pose->translationFraction[2] = 0;
	}
	return true;
}
