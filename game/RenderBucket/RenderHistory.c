#include "RenderPose.h"
#include "../CameraView.h"

// Owned by the resident rendering unity. Pool and model addresses are identity
// keys only. No borrowed model, instance or frame is dereferenced on playback.
struct RenderHistorySlot
{
	struct RenderPose previous, current;
	uintptr_t model;
	u32 tick;
	size_t candidate;
	bool consecutive;
};

static u32 renderHistoryEpoch;

static struct
{
	struct RenderHistorySlot *slots;
	uintptr_t base;
	size_t stride, count;
	u32 tick;
	struct CameraView previous[len(((struct GameTracker *)0)->pushBuffer)];
	struct CameraView current[len(((struct GameTracker *)0)->pushBuffer)];
	bool cameraCut;
	int views;
	bool consecutive;
} renderHistory;

static void RenderHistory_Reset(void)
{
	renderHistoryEpoch++;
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

// The camera consumes its direction flag before the scene is queued.
// A cut in any view invalidates the shared intermediate image for one tick.
static void RenderHistory_ObserveCamera(const struct CameraDC *camera)
{
	if (camera->flags & CAMERA_FLAG_DIRECTION_CHANGED)
	{
		renderHistory.cameraCut = true;
	}
}

static void RenderHistory_Begin(const struct GameTracker *game)
{
	const struct JitPool *pool = &game->JitPools.instance;
	int views = game->numPlyrCurrGame;
	if (!pool->ptrPoolData || pool->maxItems <= 0 || pool->itemSize < sizeof(struct Instance) ||
	    views <= 0 || views > (int)len(renderHistory.current) || (game->gameMode1 & (PAUSE_ALL | LOADING)))
	{
		RenderHistory_Reset();
		return;
	}
	if ((uintptr_t)pool->ptrPoolData != renderHistory.base || pool->itemSize != renderHistory.stride ||
	    (size_t)pool->maxItems != renderHistory.count || views != renderHistory.views)
	{
		RenderHistory_Reset();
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
	for (int i = 0; i < views; i++)
	{
		renderHistory.previous[i] = renderHistory.current[i];
		renderHistory.current[i] = CameraView_Capture(&game->pushBuffer[i]);
	}
}

static void RenderHistory_Record(const struct Instance *inst, const struct RenderPose *pose)
{
	struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot || (slot->model == (uintptr_t)inst->model && slot->tick == renderHistory.tick))
	{
		return;
	}
	slot->consecutive = renderHistory.consecutive && slot->model == (uintptr_t)inst->model && slot->tick + 1 == renderHistory.tick;
	if (slot->consecutive)
	{
		slot->previous = slot->current;
	}
	slot->candidate = SIZE_MAX;
	slot->current = *pose;
	slot->model = (uintptr_t)inst->model;
	slot->tick = renderHistory.tick;
}

static inline bool RenderHistory_Sample(const struct GameTracker *game, const struct Instance *inst, int phase, struct RenderPose *pose)
{
	const struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot || !slot->model || slot->model != (uintptr_t)inst->model || slot->tick != renderHistory.tick)
	{
		return false;
	}
	*pose = RenderPose_Sample(game, slot->consecutive ? &slot->previous : NULL, &slot->current, phase);
	return true;
}
