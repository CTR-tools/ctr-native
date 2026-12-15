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

// Both ordering tables descend through the same depth slots. Keep the original
// slot markers for viewport styles and HUD boundaries. Merge commands in reverse
// allocation order, without touching links or copying address-bound text.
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
	size_t budget = buf->capacity + 2 * extraWords;
	while (words)
	{
		size_t i = --words;
		if (!ScenePackets_Append(buf, original + i))
		{
			return false;
		}
		u32 *live = nextPrim(original + i), *sample = nextPrim(sampleRoot + i);
		u32 *liveEnd = i ? original + i - 1 : NULL;
		u32 *sampleEnd = i ? sampleRoot + i - 1 : NULL;
		while (live != liveEnd || sample != sampleEnd)
		{
			if (!budget || (!live && live != liveEnd) || (!sample && sample != sampleEnd))
			{
				return false;
			}
			budget--;
			if (live != liveEnd && (!getlen(live) || ScenePackets_Replaced(layers, (uintptr_t)live)))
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
			if (!takeSample && live == pass->environment)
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
			*cursor = nextPrim(*cursor);
		}
	}
	return true;
}
