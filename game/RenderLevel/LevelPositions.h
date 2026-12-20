#pragma once

#include <common.h>
#include <platform/native_pgxp.h>

// Subdivision and terminal clipping reuse aligned scratch words. Retain the
// integer triplet to detect an overwrite by a different scratch layout.
struct LevelPosition
{
	float value[3];
	s16 vector[3];
	bool valid;
};

static struct
{
	struct LevelPosition scratch[CTR_SCRATCHPAD_SIZE / sizeof(u32)];
	struct LevelPosition *records;
	size_t capacity, stride;
	const void *base, *scratchBase;
	unsigned view, views;
} levelPositions;

static inline void LevelPositions_Select(const void *start)
{
	levelPositions.base = start;
	for (unsigned i = 0; i < levelPositions.views; i++)
	{
		if (data.PtrClipBuffer[i] == start)
		{
			levelPositions.view = i;
			return;
		}
	}
	levelPositions.base = NULL;
}

static inline void LevelPositions_Begin(size_t bytes, unsigned views)
{
	levelPositions.stride = 0;
	// Native still owns the view if precision storage is unavailable.
	levelPositions.views = views;
	const size_t stride = bytes / sizeof(struct DrawLevelOvr1PClipRecordVertex);
	const size_t count = stride * views;
	if (count > levelPositions.capacity)
	{
		struct LevelPosition *records = realloc(levelPositions.records, count * sizeof(*records));
		if (!records)
		{
			return;
		}
		levelPositions.records = records;
		levelPositions.capacity = count;
	}
	// Every queued corner is written before consumption. Only scratch can
	// carry over an unwritten slot from the preceding draw.
	memset(levelPositions.scratch, 0, sizeof(levelPositions.scratch));
	levelPositions.scratchBase = CTR_SCRATCHPAD_BASE;
	levelPositions.stride = stride;
	LevelPositions_Select(data.PtrClipBuffer[0]);
}

static inline void LevelPositions_End(void)
{
	levelPositions.views = 0;
	levelPositions.stride = 0;
}

static inline void LevelPositions_Release(void)
{
	free(levelPositions.records);
	memset(&levelPositions, 0, sizeof(levelPositions));
}

static inline struct LevelPosition *LevelPositions_Slot(const void *key)
{
	if (!levelPositions.stride)
	{
		return NULL;
	}
	uintptr_t offset = (uintptr_t)key - (uintptr_t)levelPositions.scratchBase;
	if (offset < CTR_SCRATCHPAD_SIZE && offset % sizeof(u32) == 0)
	{
		return &levelPositions.scratch[offset / sizeof(u32)];
	}
	offset = (uintptr_t)key - (uintptr_t)levelPositions.base;
	const size_t index = offset / sizeof(struct DrawLevelOvr1PClipRecordVertex);
	if (!levelPositions.base || index >= levelPositions.stride)
	{
		return NULL;
	}
	return &levelPositions.records[levelPositions.view * levelPositions.stride + index];
}

static inline bool LevelPositions_Get(const void *key, const s16 *vector, float *out)
{
	const struct LevelPosition *slot = LevelPositions_Slot(key);
	if (!slot && !levelPositions.views)
	{
		return NativePgxp_GetPosition(key, vector, out);
	}
	const bool exact = slot && slot->valid && !memcmp(vector, slot->vector, sizeof(slot->vector));
	for (int axis = 0; axis < 3; axis++)
	{
		out[axis] = exact ? slot->value[axis] : vector[axis];
	}
	return exact;
}

static inline void LevelPositions_Set(const void *key, const s16 *vector, const float *value)
{
	struct LevelPosition *slot = LevelPositions_Slot(key);
	if (!slot)
	{
		if (!levelPositions.views)
		{
			NativePgxp_SetPosition(key, vector, value);
		}
		return;
	}
	memcpy(slot->vector, vector, sizeof(slot->vector));
	memcpy(slot->value, value, sizeof(slot->value));
	slot->valid = true;
}

static inline void LevelPositions_Clear(const void *key)
{
	struct LevelPosition *slot = LevelPositions_Slot(key);
	if (slot)
	{
		slot->valid = false;
	}
	else if (!levelPositions.views)
	{
		NativePgxp_ClearPosition(key);
	}
}
