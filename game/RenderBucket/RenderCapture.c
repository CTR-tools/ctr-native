#include "ScreenElements.h"
#include <platform/native_bench.h>
#include <platform/native_gpu.h>
#include "../MAIN/ScenePackets.h"

struct ScreenElementCapture screenElements;

// Borrowed data is usable only inside this tick, before DrawOTag consumes it.
struct RenderCandidate
{
	struct Instance *source;
	struct Driver *driver;
	struct InstDrawPerPlayer view;
	size_t modelIndex;
	int player;
	u32 mask;
	bool queued;
};

static struct
{
	struct RenderCandidate *items;
	struct SceneLayers layers;
	struct NativeScreenLayers screen;
	// Final lap, race lights and up to one restart sequence per player.
	struct NativeScreenGroup panels[len(sdata->finalLapTextTimer) + (1 + CHAOS_MAX_HUMAN_PLAYERS) * len(sdata->gGT->pushBuffer)];
	size_t capacity, count;
	const struct GameTracker *game;
	const struct Instance *trophy;
	u32 epoch;
	bool recording, valid, adventureDigits, hudOnly;
} renderCapture;

static bool SceneRedraw_Present(struct GameTracker *game, int phase);
static void SceneRedraw_Validate(struct GameTracker *game);

void RenderCapture_SetScreenGroups(const struct NativeScreenGroup *groups, size_t count)
{
	renderCapture.screen.groups = groups;
	renderCapture.screen.groupCount = count;
}

static void RenderCapture_Begin(const struct GameTracker *game)
{
	renderCapture.hudOnly = (game->gameMode1 & PAUSE_ALL) != 0;
	renderCapture.adventureDigits = false;
	renderCapture.valid = false;
	renderCapture.recording = false;
	renderCapture.screen = (struct NativeScreenLayers){.panels = renderCapture.panels};
	renderCapture.count = 0;
	renderCapture.layers = (struct SceneLayers){.models = renderCapture.layers.models};
	renderCapture.game = game;
}

static void RenderCapture_Queue(void)
{
	if (!renderHistory.slots)
	{
		return;
	}
	size_t capacity = renderHistory.count * renderHistory.views;
	if (capacity > renderCapture.capacity)
	{
		free(renderCapture.items);
		free(renderCapture.layers.models);
		renderCapture.items = calloc(capacity, sizeof(*renderCapture.items));
		renderCapture.layers.models = calloc(capacity, sizeof(*renderCapture.layers.models));
		renderCapture.capacity = renderCapture.items && renderCapture.layers.models ? capacity : 0;
	}
	renderCapture.trophy = (renderCapture.game->gameMode1 & MAIN_MENU) && LOAD_IsOpen_MainMenu() ? MM_Title_Trophy() : NULL;
	renderCapture.epoch = renderHistoryEpoch;
	renderCapture.recording = renderCapture.valid = renderCapture.capacity != 0;
}

// Some effects inherit another object's OT range after queuing. Their
// resolved packets are authoritative, as are the custom push-buffer passes.
static bool RenderCapture_RebuildModel(const struct Instance *inst, const struct InstDrawPerPlayer *view, int player)
{
	if (inst->flags & SCREENSPACE_INSTANCE)
	{
		return player == 0 && (view->pushBuffer == &renderCapture.game->pushBuffer_UI ||
		                       (view->pushBuffer == &sdata->pushBuffer_DecalMP && (inst->flags & PUSHBUFFER_EXISTS)));
	}
	return !renderCapture.hudOnly && (!(inst->flags & VISIBLE_DURING_GAMEPLAY) || inst == renderCapture.trophy) &&
	       !(inst->flags & PUSHBUFFER_EXISTS) &&
	       view->pushBuffer == &renderCapture.game->pushBuffer[player];
}

static struct RenderCandidate *RenderCapture_Add(struct Instance *inst, const struct InstDrawPerPlayer *idpp, int player, u32 mask)
{
	if (!RenderCapture_RebuildModel(inst, idpp, player))
	{
		return NULL;
	}
	if (renderCapture.count == renderCapture.capacity)
	{
		renderCapture.valid = false;
		return NULL;
	}
	struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot)
	{
		renderCapture.valid = false;
		return NULL;
	}
	if (slot->candidate == SIZE_MAX)
	{
		slot->candidate = renderCapture.count;
	}
	struct RenderCandidate *candidate = &renderCapture.items[renderCapture.count++];
	*candidate = (struct RenderCandidate){
		.source = inst, .view = *idpp, .modelIndex = (size_t)(slot - renderHistory.slots), .player = player, .mask = mask,
	};
	return candidate;
}

static struct RenderHistorySlot *RenderCapture_FindOwner(struct Instance *inst)
{
	struct RenderHistorySlot *slot = RenderHistory_Find(inst);
	if (!slot || slot->tick != renderHistory.tick || slot->candidate >= renderCapture.count ||
	    renderCapture.items[slot->candidate].source != inst)
	{
		return NULL;
	}
	return slot;
}

// Bind once per kart. Preserve the original tire pass if a visible
// stand-in has no sampled model in the queue.
static bool RenderCapture_BindTires(struct Thread *group)
{
	for (struct Thread *thread = group; thread; thread = thread->siblingThread)
	{
		struct Instance *inst = thread->inst;
		if (!inst || !thread->object)
		{
			continue;
		}
		struct RenderHistorySlot *slot = RenderCapture_FindOwner(inst);
		if (slot)
		{
			renderCapture.items[slot->candidate].driver = thread->object;
		}
		else
		{
			for (int view = 0; view < renderHistory.views; view++)
			{
				if (inst->idpp[view].instFlags & DRAW_SUCCESSFUL)
				{
					return false;
				}
			}
		}
	}
	return true;
}

// The split-screen fruit has its own offscreen chain. It is substituted
// at its draw environment rather than merged into a world depth bucket.
static void RenderCapture_MarkModel(const struct Instance *inst, const struct InstDrawPerPlayer *view, void *start, void *end)
{
	if (start == end || view->pushBuffer == &sdata->pushBuffer_DecalMP)
	{
		return;
	}
	for (int i = 0; i < renderHistory.views; i++)
	{
		if (RenderCapture_RebuildModel(inst, view, i))
		{
			uintptr_t first = (uintptr_t)start;
			if (renderCapture.layers.spans && renderCapture.layers.models[renderCapture.layers.spans - 1].end == first)
			{
				renderCapture.layers.models[renderCapture.layers.spans - 1].end = (uintptr_t)end;
			}
			else if (renderCapture.layers.spans < renderCapture.capacity)
			{
				renderCapture.layers.models[renderCapture.layers.spans++] = (struct RenderSpan){first, (uintptr_t)end};
			}
			else
			{
				renderCapture.valid = false;
			}
			return;
		}
	}
}
