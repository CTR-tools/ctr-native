#pragma once

#include <common.h>

struct RenderSpan
{
	uintptr_t first, end;
};

struct SceneLayers
{
	struct RenderSpan level, tires, particles, shadows, skids, heat;
	struct RenderSpan *models;
	size_t spans;
};

#include <platform/graphics/native_order.h>

static bool ScenePackets_Replaced(const struct SceneLayers *layers, uintptr_t address)
{
	if ((address >= layers->particles.first && address < layers->particles.end) ||
	    (address >= layers->skids.first && address < layers->skids.end) ||
	    (address >= layers->heat.first && address < layers->heat.end) ||
	    (address >= layers->shadows.first && address < layers->shadows.end) ||
	    (address >= layers->level.first && address < layers->level.end) ||
	    (address >= layers->tires.first && address < layers->tires.end))
	{
		return true;
	}
	for (size_t i = 0; i < layers->spans; i++)
	{
		if (address < layers->models[i].first)
		{
			break;
		}
		if (address < layers->models[i].end)
		{
			return true;
		}
	}
	return false;
}

static bool ScenePackets_Append(struct ScenePacketList *buf, u32 *packet)
{
	if (buf->count == buf->capacity)
	{
		return false;
	}
	buf->items[buf->count++] = packet;
	return true;
}

static inline bool ScenePackets_Collect(struct ScenePacketList *buf, const struct SceneLayers *layers, u32 *original,
                                        u32 *sampleRoot, size_t words, size_t extraWords, uintptr_t modelEnd)
{
	buf->count = 0;
	bool native = original == sceneOrder.root;
	size_t budget = buf->capacity + 2 * extraWords;
	while (words)
	{
		size_t i = --words;
		if (!ScenePackets_Append(buf, original + i))
		{
			return false;
		}
		size_t head = native ? sceneOrder.heads[i] : 0;
		bool direct = false;
		u32 *live = nextPrim(original + i), *sample = sampleRoot ? nextPrim(sampleRoot + i) : NULL;
		u32 *liveEnd = !native && i ? original + i - 1 : NULL;
		u32 *sampleEnd = sampleRoot && !native && i ? sampleRoot + i - 1 : NULL;
		while (head || live != liveEnd || sample != sampleEnd)
		{
			if (!live && head)
			{
				live = sceneOrder.entries[head - 1].command;
				direct = true;
			}
			if (!budget || (!live && live != liveEnd) || (!sample && sample != sampleEnd))
			{
				return false;
			}
			budget--;
			if (!direct && live != liveEnd && (!getlen(live) || ScenePackets_Replaced(layers, (uintptr_t)live)))
			{
				live = nextPrim(live);
				continue;
			}
			if (sample != sampleEnd && !getlen(sample))
			{
				sample = nextPrim(sample);
				continue;
			}
			uintptr_t boundary = (uintptr_t)sample >= modelEnd ? layers->level.first :
			                     (layers->spans ? layers->models[0].first : layers->level.first);
			bool takeSample = live == liveEnd || (sample != sampleEnd && (uintptr_t)live < boundary);
			u32 **cursor = takeSample ? &sample : &live;
			if (!ScenePackets_Append(buf, *cursor))
			{
				return false;
			}
			const struct SceneOffscreen *pass = &buf->offscreen;
			if (!takeSample && !direct && live == pass->environment)
			{
				for (u32 *part = pass->sampleEnd; part != pass->sampleStart; part = nextPrim(part))
				{
					if (!part || !budget || (getlen(part) && !ScenePackets_Append(buf, part)))
					{
						return false;
					}
					budget--;
				}
				live = nextPrim(pass->liveStart);
				continue;
			}
			if (!takeSample && direct)
			{
				const struct SceneEntry *entry = &sceneOrder.entries[head - 1];
				live = nextPrim(&entry->preceding);
				head = entry->previous;
				direct = false;
			}
			else
			{
				*cursor = nextPrim(*cursor);
			}
		}
	}
	return true;
}

static inline void SceneOrder_Prepare(const struct DB *db)
{
	if (!sceneOrder.root)
	{
		return;
	}
	struct ScenePacketList *list = &sceneOrder.confirmed;
	size_t extra = db->otMem.capacityBytes / sizeof(u32);
	size_t capacity = sceneOrder.words + db->primMem.capacityBytes / sizeof(u32) + extra;
	if (capacity > list->capacity)
	{
		u32 **items = realloc(list->items, capacity * sizeof(*items));
		if (!items)
		{
			abort();
		}
		list->capacity = capacity;
		list->items = items;
	}
	const struct SceneLayers layers = {0};
	if (!ScenePackets_Collect(list, &layers, sceneOrder.root, NULL, sceneOrder.words, extra, 0))
	{
		abort();
	}
}
