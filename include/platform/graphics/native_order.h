#pragma once

#include <common.h>
#include <stdlib.h>
#include <string.h>

// An offscreen model is drawn between a live draw environment and the
// continuation of its OT chain. Only its private geometry is substituted.
struct SceneOffscreen
{
	u32 *environment, *liveStart, *sampleEnd, *sampleStart;
};

struct ScenePacketList
{
	struct SceneOffscreen offscreen;
	u32 **items;
	size_t count, capacity;
};

enum { SCENE_VIEW_WORDS = 0x400, SCENE_UI_WORDS = 6 };

// A slot holds a one-based entry index. A model reserves a consecutive
// range of private depth slots, filled after the range has been queued.
struct SceneEntry
{
	u32 *command;
	u32 *rangeEnd;
	u32 previous;
	// Opaque heads store the negated one-based tail index instead of a depth.
	int depthOrTail;
};

static struct
{
	u32 *root;
	size_t words, count, capacity;
	struct SceneEntry *entries;
	struct ScenePacketList confirmed;
} sceneOrder;

static inline void SceneOrder_Clear(u32 *root, size_t words)
{
	memset(root, 0, words * sizeof(*root));
}

static inline void SceneOrder_Begin(u32 *root, size_t words)
{
	sceneOrder.root = root;
	sceneOrder.words = words;
	sceneOrder.count = sceneOrder.confirmed.count = 0;
	if (root)
	{
		SceneOrder_Clear(root, words);
	}
}

static inline void SceneOrder_Shutdown(void)
{
	free(sceneOrder.entries);
	free(sceneOrder.confirmed.items);
	memset(&sceneOrder, 0, sizeof(sceneOrder));
}

static inline struct SceneEntry *SceneOrder_Allocate(void)
{
	if (sceneOrder.count == sceneOrder.capacity)
	{
		size_t capacity = sceneOrder.capacity ? 2 * sceneOrder.capacity : SCENE_VIEW_WORDS;
		struct SceneEntry *entries = realloc(sceneOrder.entries, capacity * sizeof(*entries));
		if (!entries)
		{
			abort();
		}
		sceneOrder.entries = entries;
		sceneOrder.capacity = capacity;
	}
	return &sceneOrder.entries[sceneOrder.count++];
}

static inline void SceneOrder_Insert(u32 *slot, u32 *command, u32 *rangeEnd)
{
	struct SceneEntry *entry = SceneOrder_Allocate();
	*entry = (struct SceneEntry){command, rangeEnd, *slot, 0};
	*slot = sceneOrder.count;
}

static inline void SceneOrder_PrependOpaque(u32 *slot, u32 *command)
{
	struct SceneEntry *entry = SceneOrder_Allocate();
	const int head = *slot ? sceneOrder.entries[*slot - 1].depthOrTail : 0;
	*entry = (struct SceneEntry){command, NULL, *slot, head < 0 ? head : -(int)sceneOrder.count};
	*slot = sceneOrder.count;
}

// Model faces arrive near to far. Late quads can land inside that chain.
static inline void SceneOrder_InsertByDepth(u32 *slot, u32 *command, int depth)
{
	// Allocate before taking links into the resizable entry array.
	struct SceneEntry *entry = SceneOrder_Allocate();
	if (*slot)
	{
		const int head = sceneOrder.entries[*slot - 1].depthOrTail;
		if (head < 0)
		{
			slot = &sceneOrder.entries[-head - 1].previous;
		}
	}
	while (*slot && sceneOrder.entries[*slot - 1].depthOrTail > depth)
	{
		slot = &sceneOrder.entries[*slot - 1].previous;
	}
	*entry = (struct SceneEntry){command, NULL, *slot, depth};
	*slot = sceneOrder.count;
}

static inline bool SceneOrder_Push(u32 *slot, u32 *command)
{
	if (!sceneOrder.root)
	{
		return false;
	}
	SceneOrder_Insert(slot, command, NULL);
	return true;
}

static inline u32 *SceneOrder_Command(const u32 *slot)
{
	return *slot && *slot <= sceneOrder.count ? sceneOrder.entries[*slot - 1].command : NULL;
}

// Splice temporary command lists into one slot, keeping far-to-near order.
// No pointers into the temporary slots survive into a sampled redraw.
static inline void SceneOrder_PrependSlots(u32 *slot, const u32 *heads, size_t count)
{
	for (size_t i = 0; i < count; i++)
	{
		if (!heads[i])
		{
			continue;
		}
		struct SceneEntry *tail = &sceneOrder.entries[heads[i] - 1];
		while (tail->previous)
		{
			tail = &sceneOrder.entries[tail->previous - 1];
		}
		tail->previous = *slot;
		*slot = heads[i];
	}
}

static inline void SceneOrder_AttachRange(u32 *slot, u32 *first, u32 *last)
{
	if (sceneOrder.root)
	{
		SceneOrder_Insert(slot, first, last);
	}
	else
	{
		*first = *slot;
		*slot = CtrGpu_PrimToOTLink24(last);
	}
}
