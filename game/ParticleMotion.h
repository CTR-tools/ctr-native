#pragma once

#include <common.h>
#include <stdlib.h>
#include <string.h>

// Indexed by the particle pool, with explicit invalidation on slot reuse.
// Colors, icon frames and oscillator state remain under tick ownership.
struct ParticleMotionSlot
{
	struct Particle sample;
	u32 *privatePacket[len(((struct GameTracker *)0)->pushBuffer)];
	int previous[PARTICLE_AXIS_COLOR_R], current[PARTICLE_AXIS_COLOR_R];
	u32 tick;
	bool valid;
};

static struct
{
	struct ParticleMotionSlot *slots;
	u32 **replacements;
	size_t capacity, words;
	uintptr_t first;
	bool privatePackets;
	uintptr_t base;
	size_t stride, count;
	u32 tick;
} particleMotion;

static inline void ParticleMotion_Reset(void)
{
	free(particleMotion.replacements);
	free(particleMotion.slots);
	memset(&particleMotion, 0, sizeof(particleMotion));
}

static inline struct ParticleMotionSlot *ParticleMotion_Find(const struct Particle *particle)
{
	if (!particleMotion.slots)
	{
		return NULL;
	}
	uintptr_t offset = (uintptr_t)particle - particleMotion.base;
	size_t index = offset / particleMotion.stride;
	if (index >= particleMotion.count || offset % particleMotion.stride)
	{
		return NULL;
	}
	return &particleMotion.slots[index];
}

// Only driver-local particles in a retained kart's private depth range need
// substitution. Their commands stay in the same position in the merged list.
static inline bool ParticleMotion_PrepareReplay(uintptr_t first, uintptr_t end)
{
	particleMotion.words = 0;
	if (!particleMotion.privatePackets)
	{
		return true;
	}
	size_t words = (end - first) / sizeof(u32);
	if (words > particleMotion.capacity)
	{
		u32 **items = realloc(particleMotion.replacements, words * sizeof(*items));
		if (!items)
		{
			return false;
		}
		particleMotion.replacements = items;
		particleMotion.capacity = words;
	}
	particleMotion.first = first;
	particleMotion.words = words;
	memset(particleMotion.replacements, 0, words * sizeof(*particleMotion.replacements));
	return true;
}

static inline u32 **ParticleMotion_PrivatePacket(const struct Particle *p, int camera, bool sample)
{
	struct ParticleMotionSlot *slot = ParticleMotion_Find(p);
	if (!slot && sample)
	{
		uintptr_t offset = (uintptr_t)p - (uintptr_t)particleMotion.slots;
		if (offset >= particleMotion.count * sizeof(*slot) || offset % sizeof(*slot))
		{
			return NULL;
		}
		slot = &particleMotion.slots[offset / sizeof(*slot)];
	}
	if (!slot || !slot->valid || slot->tick != particleMotion.tick || (unsigned)camera >= len(slot->privatePacket))
	{
		return NULL;
	}
	if (!sample)
	{
		particleMotion.privatePackets = true;
		return &slot->privatePacket[camera];
	}
	uintptr_t offset = (uintptr_t)slot->privatePacket[camera] - particleMotion.first;
	return offset / sizeof(u32) < particleMotion.words ? &particleMotion.replacements[offset / sizeof(u32)] : NULL;
}

static inline void ParticleMotion_Forget(const struct Particle *particle)
{
	struct ParticleMotionSlot *slot = ParticleMotion_Find(particle);
	if (slot)
	{
		slot->valid = false;
	}
}

static inline void ParticleMotion_Record(const struct Particle *particle)
{
	for (; particle; particle = particle->next)
	{
		struct ParticleMotionSlot *slot = ParticleMotion_Find(particle);
		if (!slot)
		{
			continue;
		}
		bool pair = slot->valid && slot->tick + 1 == particleMotion.tick;
		for (int i = 0; i < PARTICLE_AXIS_COLOR_R; i++)
		{
			int value = particle->axis[i].startVal;
			slot->previous[i] = pair ? slot->current[i] : value;
			slot->current[i] = value;
		}
		memset(slot->privatePacket, 0, sizeof(slot->privatePacket));
		slot->valid = true;
		slot->tick = particleMotion.tick;
	}
}

static inline void ParticleMotion_Begin(const struct GameTracker *game)
{
	const struct JitPool *pool = &game->JitPools.particle;
	if (!pool->ptrPoolData || pool->maxItems <= 0 || pool->itemSize < sizeof(struct Particle))
	{
		ParticleMotion_Reset();
		return;
	}
	if ((uintptr_t)pool->ptrPoolData != particleMotion.base || pool->itemSize != particleMotion.stride ||
	    (size_t)pool->maxItems != particleMotion.count)
	{
		ParticleMotion_Reset();
		particleMotion.slots = calloc(pool->maxItems, sizeof(*particleMotion.slots));
		if (!particleMotion.slots)
		{
			return;
		}
		particleMotion.count = pool->maxItems;
		particleMotion.base = (uintptr_t)pool->ptrPoolData;
		particleMotion.stride = pool->itemSize;
	}
	particleMotion.privatePackets = false;
	particleMotion.tick = game->frameTimer_MainFrame_ResetDB;
	ParticleMotion_Record(game->particleList_ordinary);
	ParticleMotion_Record(game->particleList_heatWarp);
}

static inline struct Particle *ParticleMotion_Sample(struct Particle *head, int phase)
{
	struct Particle *result = NULL;
	struct Particle **link = &result;
	for (const struct Particle *p = head; p; p = p->next)
	{
		struct ParticleMotionSlot *slot = ParticleMotion_Find(p);
		if (!slot || !slot->valid || slot->tick != particleMotion.tick)
		{
			return head;
		}
		struct Particle *sample = &slot->sample;
		*sample = *p;
		for (int i = 0; i < PARTICLE_AXIS_COLOR_R; i++)
		{
			// For trails these two axes store the previous line endpoint.
			if ((i == PARTICLE_AXIS_ROT_X_OR_LINE_PREV_X || i == PARTICLE_AXIS_ROT_Y_OR_LINE_PREV_Z) &&
			    !(p->flagsSetColor & PARTICLE_SET_COLOR_FLAG_SPECIAL_LINE))
			{
				continue;
			}
			s64 delta = (s64)slot->current[i] - slot->previous[i];
			sample->axis[i].startVal = slot->previous[i] + delta * phase / FP_ONE;
		}
		*link = sample;
		link = &sample->next;
	}
	*link = NULL;
	return result;
}
