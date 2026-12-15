#include <platform/native_bench.h>
#include "../MAIN/ScenePackets.h"

// Borrowed data is usable only inside this tick, before DrawOTag consumes it.
struct RenderCandidate
{
	struct Instance *source;
	struct InstDrawPerPlayer view;
	int player;
	u32 mask;
};

static struct
{
	struct RenderCandidate *items;
	struct SceneLayers layers;
	size_t capacity, count;
	const struct GameTracker *game;
	u32 epoch;
	bool recording, valid;
} renderCapture;

static void SceneRedraw_Validate(struct GameTracker *game);

static void RenderCapture_Begin(const struct GameTracker *game)
{
	renderCapture.valid = false;
	renderCapture.recording = false;
	renderCapture.count = renderCapture.layers.spans = 0;
	renderCapture.layers.level = (struct RenderSpan){0};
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
	renderCapture.epoch = renderHistoryEpoch;
	renderCapture.recording = renderCapture.valid = renderCapture.capacity != 0;
}

// Some effects inherit another object's OT range after queuing. Their
// resolved packets are authoritative, as are the custom push-buffer passes.
static bool RenderCapture_RebuildModel(const struct Instance *inst, const struct InstDrawPerPlayer *view, int player)
{
	return !(inst->flags & (VISIBLE_DURING_GAMEPLAY | PUSHBUFFER_EXISTS | SCREENSPACE_INSTANCE)) &&
	       view->pushBuffer == &renderCapture.game->pushBuffer[player];
}

static void RenderCapture_Add(struct Instance *inst, const struct InstDrawPerPlayer *idpp, int player, u32 mask)
{
	if (!RenderCapture_RebuildModel(inst, idpp, player))
	{
		return;
	}
	if (renderCapture.count == renderCapture.capacity)
	{
		renderCapture.valid = false;
		return;
	}
	renderCapture.items[renderCapture.count++] = (struct RenderCandidate){inst, *idpp, player, mask};
}

// Only replace world packets. Menus and custom push buffers retain their
// original commands, text bindings and once-per-tick callbacks.
static void RenderCapture_MarkModel(const struct Instance *inst, const struct InstDrawPerPlayer *view, void *start, void *end)
{
	if (start == end)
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
