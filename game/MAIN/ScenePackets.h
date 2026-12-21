#pragma once

#include <common.h>
#include <platform/graphics/native_order.h>

struct RenderSpan
{
	uintptr_t first, end;
};

struct SceneLayers
{
	struct RenderSpan level, tires, particles, shadows, skids, heat;
	struct RenderSpan worldStart, worldResume;
	u32 **particleReplacements;
	struct RenderSpan *models;
	size_t spans;
};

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

struct SceneCursor
{
	size_t head, resume;
	u32 *first, *slot;
};

// Private ranges contain only commands. Resume the parent layer once all
// depths of the model have been consumed.
static inline u32 *SceneCursor_Next(struct SceneCursor *cursor, size_t *budget)
{
	while (cursor->head || cursor->slot)
	{
		if (!*budget || cursor->head > sceneOrder.count)
		{
			*budget = 0;
			return NULL;
		}
		--*budget;
		if (!cursor->head)
		{
			if (cursor->slot == cursor->first)
			{
				cursor->slot = NULL;
				cursor->head = cursor->resume;
			}
			else
			{
				cursor->head = *--cursor->slot;
			}
			continue;
		}
		const struct SceneEntry *entry = &sceneOrder.entries[cursor->head - 1];
		cursor->head = entry->previous;
		if (!entry->rangeEnd)
		{
			return entry->command;
		}
		cursor->first = entry->command;
		cursor->slot = entry->rangeEnd;
		cursor->resume = cursor->head;
		cursor->head = *cursor->slot;
	}
	return NULL;
}

static inline u32 *ScenePackets_Next(struct SceneCursor *cursor, u32 *packet, size_t *budget)
{
	return cursor ? SceneCursor_Next(cursor, budget) : nextPrim(packet);
}

static inline bool ScenePackets_Collect(struct ScenePacketList *buf, const struct SceneLayers *layers, u32 *original,
                                        u32 *sampleRoot, size_t words, size_t extraWords, uintptr_t modelEnd)
{
	buf->count = 0;
	bool native = original == sceneOrder.root;
	size_t budget = buf->capacity + 2 * extraWords + (native ? sceneOrder.count : 0);
	while (words)
	{
		size_t i = --words;
		if (!ScenePackets_Append(buf, original + i))
		{
			return false;
		}
		struct SceneCursor liveOrder = {.head = original[i]};
		struct SceneCursor sampleOrder = {.head = sampleRoot ? sampleRoot[i] : 0};
		struct SceneCursor *source = native ? &liveOrder : NULL;
		struct SceneCursor *replacement = native ? &sampleOrder : NULL;
		u32 *live = ScenePackets_Next(source, original + i, &budget);
		u32 *sample = sampleRoot ? ScenePackets_Next(replacement, sampleRoot + i, &budget) : NULL;
		u32 *liveEnd = !native && i ? original + i - 1 : NULL;
		u32 *sampleEnd = sampleRoot && !native && i ? sampleRoot + i - 1 : NULL;
		bool insideWorldPass = false;
		while (live != liveEnd || sample != sampleEnd)
		{
			if (!budget || (!live && live != liveEnd) || (!sample && sample != sampleEnd))
			{
				return false;
			}
			budget--;
			if (live != liveEnd && ((!native && !getlen(live)) || (sampleRoot && ScenePackets_Replaced(layers, (uintptr_t)live))))
			{
				if (layers->particleReplacements && (uintptr_t)live >= layers->particles.first && (uintptr_t)live < layers->particles.end)
				{
					u32 *particle = layers->particleReplacements[((uintptr_t)live - layers->particles.first) / sizeof(u32)];
					if (particle && !ScenePackets_Append(buf, particle))
					{
						return false;
					}
				}
				live = ScenePackets_Next(source, live, &budget);
				continue;
			}
			if (!native && sample != sampleEnd && !getlen(sample))
			{
				sample = ScenePackets_Next(replacement, sample, &budget);
				continue;
			}
			// A kart texture can start with a late view command and contain earlier
			// model packets. Keep the sky before that pass and effects after it.
			bool level = (uintptr_t)sample >= modelEnd;
			uintptr_t boundary = level || !layers->spans ? layers->level.first : layers->models[0].first;
			bool takeSample = live == liveEnd || (sample != sampleEnd && (insideWorldPass ? level : (uintptr_t)live < boundary));
			if (!ScenePackets_Append(buf, takeSample ? sample : live))
			{
				return false;
			}
			if (takeSample)
			{
				sample = ScenePackets_Next(replacement, sample, &budget);
				continue;
			}
			if (sample != sampleEnd && (uintptr_t)live >= layers->worldStart.first && (uintptr_t)live < layers->worldStart.end)
			{
				insideWorldPass = true;
			}
			else if (insideWorldPass && (uintptr_t)live >= layers->worldResume.first && (uintptr_t)live < layers->worldResume.end)
			{
				insideWorldPass = false;
			}
			const struct SceneOffscreen *pass = &buf->offscreen;
			if (live == pass->environment)
			{
				if (native)
				{
					liveOrder.first = pass->sampleStart;
					liveOrder.slot = pass->sampleEnd;
					liveOrder.head = *pass->sampleEnd;
				}
				else
				{
					for (u32 *part = pass->sampleEnd; part != pass->sampleStart; part = nextPrim(part))
					{
						if (!part || !budget || (getlen(part) && !ScenePackets_Append(buf, part)))
						{
							return false;
						}
						budget--;
					}
					live = pass->liveStart;
				}
			}
			live = ScenePackets_Next(source, live, &budget);
		}
	}
	return budget != 0;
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
