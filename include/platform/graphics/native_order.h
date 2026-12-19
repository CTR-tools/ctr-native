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

// Root addresses identify layers. Only private geometry ranges still use
// links. Detach the preceding range when a direct command splits a layer.
struct SceneEntry
{
	u32 *command;
	u32 preceding;
	size_t previous;
};

static struct
{
	u32 *root;
	size_t words, count, capacity;
	size_t heads[SCENE_UI_WORDS + SCENE_VIEW_WORDS * len(((struct GameTracker *)0)->pushBuffer)];
	struct SceneEntry *entries;
	struct ScenePacketList confirmed;
} sceneOrder;

static inline void SceneOrder_Clear(u32 *root, size_t words)
{
	for (size_t i = 0; i < words; i++)
	{
		root[i] = NATIVE_GPU_LINK_TERMINATOR;
	}
}

static inline void SceneOrder_Begin(u32 *root, size_t words)
{
	sceneOrder.root = root;
	sceneOrder.words = words;
	sceneOrder.count = sceneOrder.confirmed.count = 0;
	if (root)
	{
		if (words > len(sceneOrder.heads))
		{
			abort();
		}
		memset(sceneOrder.heads, 0, words * sizeof(size_t));
		SceneOrder_Clear(root, words);
	}
}

static inline void SceneOrder_Shutdown(void)
{
	free(sceneOrder.entries);
	free(sceneOrder.confirmed.items);
	memset(&sceneOrder, 0, sizeof(sceneOrder));
}

static inline bool SceneOrder_Push(u32 *slot, u32 *command)
{
	uintptr_t offset = (uintptr_t)slot - (uintptr_t)sceneOrder.root;
	if (!sceneOrder.root || offset >= sceneOrder.words * sizeof(u32))
	{
		return false;
	}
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
	size_t *head = &sceneOrder.heads[offset / sizeof(u32)];
	sceneOrder.entries[sceneOrder.count++] = (struct SceneEntry){command, *slot, *head};
	*head = sceneOrder.count;
	*slot = NATIVE_GPU_LINK_TERMINATOR;
	return true;
}
