#pragma once

#include "RenderVertex.h"
#include <stdlib.h>

// Only local positions are shared. Command colors and scratch slots belong to
// the current draw, even when two instances use the same animation frames.
struct RenderPoseKey
{
	const struct ModelFrame *current, *next;
	u32 commands;
	int deltas;
	u16 blend;
};

struct RenderPoseSlot
{
	struct RenderPoseKey key;
	struct RenderBucketPackedVertex *vertices;
	size_t capacity;
	bool ready;
};

struct RenderPoseCache
{
	// Bounded probing keeps collisions from evicting other views immediately.
	struct RenderPoseSlot slots[256];
	size_t decoded, reused;
};

static inline void RenderPoseCache_BeginTick(struct RenderPoseCache *cache)
{
	for (size_t i = 0; i < len(cache->slots); i++)
	{
		cache->slots[i].ready = false;
	}
}

static inline struct RenderPoseSlot *RenderPoseCache_Find(struct RenderPoseCache *cache, struct RenderPoseKey key)
{
	u32 hash = ((uintptr_t)key.current >> 2) ^ (key.commands >> 2);
	enum { PROBES = 4 };
	const size_t first = (hash * 2654435761u) >> 24;
	struct RenderPoseSlot *slot = &cache->slots[first];
	for (size_t i = 0; i < PROBES; i++)
	{
		struct RenderPoseSlot *candidate = &cache->slots[(first + i) % len(cache->slots)];
		if (!candidate->ready)
		{
			slot = candidate;
			break;
		}
		const struct RenderPoseKey *old = &candidate->key;
		if (old->current == key.current && old->next == key.next && old->commands == key.commands &&
		    old->deltas == key.deltas && old->blend == key.blend)
		{
			return candidate;
		}
	}
	slot->key = key;
	slot->ready = false;
	return slot;
}

static inline bool RenderPoseCache_Store(struct RenderPoseSlot *slot, size_t index, struct RenderBucketPackedVertex vertex)
{
	if (index == slot->capacity)
	{
		const size_t count = slot->capacity ? 2 * slot->capacity : 64;
		struct RenderBucketPackedVertex *data = realloc(slot->vertices, count * sizeof(*data));
		if (!data)
		{
			return false;
		}
		slot->vertices = data;
		slot->capacity = count;
	}
	slot->vertices[index] = vertex;
	return true;
}

static inline void RenderPoseCache_Release(struct RenderPoseCache *cache)
{
	for (size_t i = 0; i < len(cache->slots); i++)
	{
		free(cache->slots[i].vertices);
	}
	*cache = (struct RenderPoseCache){0};
}
