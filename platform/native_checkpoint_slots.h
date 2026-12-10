#ifndef CTR_NATIVE_CHECKPOINT_SLOTS_H
#define CTR_NATIVE_CHECKPOINT_SLOTS_H

#include <stdint.h>
#include <string.h>

#define NATIVE_CHECKPOINT_POINTER_SLOT_CAP 65536u
#define NATIVE_CHECKPOINT_SLOT_HASH_CAP (NATIVE_CHECKPOINT_POINTER_SLOT_CAP * 2u)

struct NativeCheckpointSlots
{
	void *ordered[NATIVE_CHECKPOINT_POINTER_SLOT_CAP];
	void *hash[NATIVE_CHECKPOINT_SLOT_HASH_CAP];
	u32 count;
};

static void NativeCheckpointSlots_Reset(struct NativeCheckpointSlots *slots)
{
	slots->count = 0;
	memset(slots->hash, 0, sizeof(slots->hash));
}

static void NativeCheckpointSlots_Insert(struct NativeCheckpointSlots *slots, void *slot)
{
	if (slot == NULL || slots->count >= NATIVE_CHECKPOINT_POINTER_SLOT_CAP)
	{
		return;
	}

	u32 index = (u32)(((uintptr_t)slot >> 2) * 2654435761u) & (NATIVE_CHECKPOINT_SLOT_HASH_CAP - 1u);
	while (slots->hash[index] != NULL)
	{
		if (slots->hash[index] == slot)
		{
			return;
		}
		index = (index + 1u) & (NATIVE_CHECKPOINT_SLOT_HASH_CAP - 1u);
	}
	slots->hash[index] = slot;
	slots->ordered[slots->count++] = slot;
}

static void NativeCheckpointSlots_Forget(struct NativeCheckpointSlots *slots, const void *start, u32 size)
{
	u32 count = slots->count;
	u32 kept = 0;
	for (u32 i = 0; i < count; i++)
	{
		if ((uintptr_t)slots->ordered[i] - (uintptr_t)start >= size)
		{
			slots->ordered[kept++] = slots->ordered[i];
		}
	}
	memset(slots->hash, 0, sizeof(slots->hash));
	slots->count = 0;
	for (u32 i = 0; i < kept; i++)
	{
		NativeCheckpointSlots_Insert(slots, slots->ordered[i]);
	}
}

#endif
